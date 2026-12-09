// Copyright (c) 2026 Francesco Settembrini

// Include di utilità C++ standard e strutture dati
#include <cmath>
#include <algorithm>
#include <cstring>
#include <vector>
#include <string>

// Include Qt Core per il file system, gli stream binari e il parsing JSON
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QtCore/QDataStream>

// Include grafici nativi di Coin3D (OpenInventor)
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoQuadMesh.h>
#include <Inventor/nodes/SoTexture2.h>
#include <Inventor/nodes/SoTextureCoordinate2.h>
#include <Inventor/nodes/SoComplexity.h>
#include <Inventor/nodes/SoShapeHints.h>
#include <Inventor/nodes/SoIndexedFaceSet.h>
#include <Inventor/nodes/SoNormal.h>


// =============================================================================
// CENTRALIZZAZIONE UNICA DEI BINARI STB IN DEM.CPP
// =============================================================================
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "dem.h"
#include "geoxf.h"

#include "TFormInfo.h"

namespace maas {

    // =============================================================================
    // IMPLEMENTAZIONE CLASSE GESTIONE METADATI LOCALI TDEMMETADATA
    // =============================================================================
    TDemMetadata::TDemMetadata()
        : GeneratedAt(QDateTime::currentDateTimeUtc())
        , ProjectionSystem("EPSG:3857 - Web Mercator")
    {
    }

    TDemMetadata TDemMetadata::LoadFromFile(const QString& filePath)
    {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) return TDemMetadata();

        QByteArray Data = file.readAll();
        QJsonDocument Doc = QJsonDocument::fromJson(Data);
        QJsonObject Json = Doc.object();

        TDemMetadata Meta;
        Meta.SourceHgtFile = Json["SourceHgtFile"].toString();
        Meta.TextureFile = Json["TextureFile"].toString();
        Meta.ProjectionSystem = Json["ProjectionSystem"].toString();
        Meta.LocalOriginEpsgX = Json["LocalOriginEpsgX"].toDouble();
        Meta.LocalOriginEpsgY = Json["LocalOriginEpsgY"].toDouble();
        Meta.MinLongitude = Json["MinLongitude"].toDouble();
        Meta.MaxLongitude = Json["MaxLongitude"].toDouble();
        Meta.MinLatitude = Json["MinLatitude"].toDouble();
        Meta.MaxLatitude = Json["MaxLatitude"].toDouble();
        Meta.CropColumns = Json["CropColumns"].toInt();
        Meta.CropRows = Json["CropRows"].toInt();
        return Meta;
    }

    void TDemMetadata::SaveToFile(const QString& filePath) const {
        QJsonObject obj;
        obj["GeneratedAt"] = GeneratedAt.toString(Qt::ISODate);
        obj["SourceHgtFile"] = SourceHgtFile;
        obj["TextureFile"] = TextureFile;
        obj["ProjectionSystem"] = ProjectionSystem;
        obj["LocalOriginEpsgX"] = LocalOriginEpsgX;
        obj["LocalOriginEpsgY"] = LocalOriginEpsgY;
        obj["MinLongitude"] = MinLongitude;
        obj["MaxLongitude"] = MaxLongitude;
        obj["MinLatitude"] = MinLatitude;
        obj["MaxLatitude"] = MaxLatitude;
        obj["CropColumns"] = CropColumns;
        obj["CropRows"] = CropRows;

        QJsonDocument doc(obj);
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(doc.toJson(QJsonDocument::Indented));
        }
    }

    //// =============================================================================
    //// TRASFORMAZIONE IN SPAZIO LOCALE MODELLO (PREVIENE JITTERING GRAFICO IN RELEASE)
    //// =============================================================================
    //void TGeoXf::ToModelSpace(double epsgX, double epsgY, double layerZ,
    //    const TDemMetadata& context,
    //    float& outX, float& outY, float& outZ)
    //{
    //    outX = static_cast<float>(epsgX - context.LocalOriginEpsgX);
    //    //outY = static_cast<float>(layerZ);
    //    outY = static_cast<float>(epsgY - context.LocalOriginEpsgY);
    //    outZ = layerZ;
    //}

    //void ToWorldSpace(float modelX, float modelY, float modelZ,
    //    const TDemMetadata& context,
    //    double& outEpsgX, double& outEpsgY, double& outLayerZ)
    //{
    //    outEpsgX = static_cast<double>(modelX) + context.LocalOriginEpsgX;
    //    outEpsgY = static_cast<double>(modelY) + context.LocalOriginEpsgY;
    //    outLayerZ = static_cast<double>(modelZ);
    //}
    //


    // =============================================================================
    // INITIALIZZAZIONE COMPLETA DEL COSTRUTTORE E LOOKUP CACHE RAM SRTM-1
    // =============================================================================
    TDem::TDem() {}
    TDem::~TDem() { m_cellCache.clear(); }

    void TDem::LoadMetadata(const QString& jsonPath) {
        if (QFile::exists(jsonPath)) {
            m_activeMetadata = TDemMetadata::LoadFromFile(jsonPath);
        }
    }

    QString TDem::GetTileNameFromCoords(int latTile, int lonTile) const {
        char latPart = (latTile >= 0) ? 'N' : 'S';
        char lonPart = (lonTile >= 0) ? 'E' : 'W';
        return QString("%1%2%3%4")
            .arg(latPart)
            .arg(std::abs(latTile), 2, 10, QChar('0'))
            .arg(lonPart)
            .arg(std::abs(lonTile), 3, 10, QChar('0'));
    }

    bool TDem::LoadTileIfNeeded(int latTile, int lonTile, const QString& hgtPath) {
        QString tileName = GetTileNameFromCoords(latTile, lonTile);
        if (m_cellCache.contains(tileName)) return true;

        QFile file(hgtPath);
        if (!file.open(QIODevice::ReadOnly)) return false;

        qint64 fileSize = file.size();
        int res = (fileSize == 25934402) ? 3601 : 1201;

        TSrtmCell cell;
        cell.LatTile = latTile;
        cell.LonTile = lonTile;
        cell.Resolution = res;
        cell.ElevationData.resize(res * res);

        QByteArray buffer = file.readAll();
        const unsigned char* rawData = reinterpret_cast<const unsigned char*>(buffer.constData());

        for (int i = 0; i < res * res; ++i) {
            unsigned int b1 = rawData[i * 2] & 0xFF;
            unsigned int b2 = rawData[i * 2 + 1] & 0xFF;

            short rawValue = static_cast<short>((b1 << 8) | b2);
            cell.ElevationData[i] = (rawValue == -32768 || rawValue < -500) ? static_cast<short>(0) : rawValue;
        }

        m_cellCache.insert(tileName, cell);
        return true;
    }

    short TDem::GetElevationFromCache(double longitude, double latitude) {
        int latTile = static_cast<int>(std::floor(latitude));
        int lonTile = static_cast<int>(std::floor(longitude));
        QString tileName = GetTileNameFromCoords(latTile, lonTile);

        if (!m_cellCache.contains(tileName)) return 0;
        const TSrtmCell& cell = m_cellCache[tileName];

        double dLat = latitude - latTile;
        double dLon = longitude - lonTile;

        int x = std::clamp(static_cast<int>(std::round(dLon * (cell.Resolution - 1))), 0, cell.Resolution - 1);
        int y = std::clamp(static_cast<int>(std::round((1.0 - dLat) * (cell.Resolution - 1))), 0, cell.Resolution - 1);

        return cell.ElevationData[y * cell.Resolution + x];
    }


    //// Funzione matematica per proiettare Lat/Lon in Web Mercator (EPSG:3857)
    //void LonLatToWebMercator(double lon, double lat, double& outX, double& outY) {
    //    const double R_MAJOR = 6378137.0; // Raggio Terra Equatore (WGS84)
    //    const double PI = 3.14159265358979323846;

    //    outX = R_MAJOR * lon * (PI / 180.0);

    //    if (lat > 85.05112878) lat = 85.05112878;
    //    if (lat < -85.05112878) lat = -85.05112878;

    //    outY = R_MAJOR * std::log(std::tan((PI / 4.0) + (lat * (PI / 180.0) / 2.0)));
    //}

    //void WebMercatorToLonLat(double x, double y, double& outLon, double& outLat) {
    //    const double R_MAJOR = 6378137.0;
    //    const double PI = 3.14159265358979323846;

    //    // Inversa della Longitudine (lineare)
    //    outLon = (x / R_MAJOR) * (180.0 / PI);

    //    // Inversa della Latitudine (funzione di Gudermann)
    //    outLat = (y / R_MAJOR);
    //    outLat = 180.0 / PI * (2.0 * std::atan(std::exp(outLat)) - (PI / 2.0));
    //}


    // Carica il DEM leggendo un file di metadati in formato JSON
    SoSeparator* TDem::LoadFromFile(const QString& jsonPath, float Emphasys, TDemMetadata *pDemMeta)
    {
        // =================================================================
        // 1. CARICAMENTO METADATI JSON ED INIZIALIZZAZIONE CACHE SRTM
        // =================================================================
        if (!QFile::exists(jsonPath))
        {
            PRINT("[MaaS Loader] [ERRORE] File JSON dei metadati non trovato!");
            return nullptr;
        }
        m_activeMetadata = TDemMetadata::LoadFromFile(jsonPath);

        if( pDemMeta )
        {
            *pDemMeta = m_activeMetadata;
        }

        int cols = m_activeMetadata.CropColumns; // 450
        int rows = m_activeMetadata.CropRows;    // 395
        QString textureName = m_activeMetadata.TextureFile; // "bari_lowres.png"

        if (cols <= 0 || rows <= 0)
        {
            PRINT("[MaaS Loader] [ERRORE] Dimensioni CropColumns o CropRows non valide nel JSON!");
            return nullptr;
        }

        // Scorporo automatico della directory per ricostruire i percorsi assoluti
        QFileInfo jsonInfo(jsonPath);
        QString absoluteTexturePath = jsonInfo.dir().absoluteFilePath(textureName);

        // Caricamento preventivo del file HGT associato nella cache RAM
        QString hgtFullPath = jsonInfo.dir().absoluteFilePath(m_activeMetadata.SourceHgtFile);
        int latTile = static_cast<int>(std::floor(m_activeMetadata.MinLatitude));
        int lonTile = static_cast<int>(std::floor(m_activeMetadata.MinLongitude));

        if (!LoadTileIfNeeded(latTile, lonTile, hgtFullPath))
        {
            PRINT(QString("[MaaS Loader] [ATTENZIONE] Impossibile caricare il tile HGT: %1").arg(hgtFullPath));
        }

        //PRINT(QString("[MaaS Loader] Generazione mesh canonica GIS -> %1x%2 nodi geometrici").arg(cols).arg(rows));

        SoSeparator* pTerrainSeparator = new SoSeparator;

        // =================================================================
        // 2. CARICAMENTO E DECOMPRESSIONE RASTER TRAMITE STB_IMAGE (RGBA)
        // =================================================================
        if (QFile::exists(absoluteTexturePath)) {
            int w = 0, h = 0, channels = 0;

            // stbi_load carica direttamente da disco forzando 4 canali (RGBA) per supportare le trasparenze
            unsigned char* pPixelData = stbi_load(absoluteTexturePath.toStdString().c_str(), &w, &h, &channels, 4);

            if (pPixelData)
            {
                //PRINT(QString("[MaaS Loader] Texture decodificata con stb_image (%1x%2 px, canali: %3)") .arg(w).arg(h).arg(channels));

                SoTexture2* pTexture = new SoTexture2;

                // Passiamo i pixel grezzi a OpenInventor (4 indica la componente RGBA)
                pTexture->image.setValue(SbVec2s(w, h), 4, pPixelData);

                // Liberiamo immediatamente la RAM di transito, ora i pixel risiedono nel nodo Coin3D / GPU
                stbi_image_free(pPixelData);

                // Parametri di mappatura e comportamento ai bordi
                pTexture->model.setValue(SoTexture2::MODULATE);
                pTexture->wrapS.setValue(SoTexture2::CLAMP); // Evita artefatti di ripetizione lungo X (Est/Ovest)
                pTexture->wrapT.setValue(SoTexture2::CLAMP); // Evita artefatti di ripetizione lungo Y (Nord/Sud)

                pTerrainSeparator->addChild(pTexture);
            }
            else {
                PRINT(QString("[MaaS Loader] [ERRORE] stb_image ha fallito il caricamento: %1")
                    .arg(stbi_failure_reason()));
            }
        }
        else {
            PRINT(QString("[MaaS Loader] [ATTENZIONE] File immagine raster non trovato al path: %1").arg(absoluteTexturePath));
        }

        // =================================================================
        // 3. GENERAZIONE VERTICI SECONDO TERNA CANONICA GIS (X=Est, Y=Nord, Z=Quota)
        // =================================================================
        SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
        SoCoordinate3* pCoords = new SoCoordinate3;

        int totalVertices = cols * rows;
        pTexCoords->point.setNum(totalVertices);
        pCoords->point.setNum(totalVertices);

        double deltaLon = (m_activeMetadata.MaxLongitude - m_activeMetadata.MinLongitude) / (cols - 1);
        double deltaLat = (m_activeMetadata.MaxLatitude - m_activeMetadata.MinLatitude) / (rows - 1);

        int vertexIndex = 0;

        TGeoXf GeoXf;
        GeoXf.SetFalseOrigin(m_activeMetadata.LocalOriginEpsgX, m_activeMetadata.LocalOriginEpsgY);


        const float c_shiftX = 11.0f; // Metri di compensazione asse X
        const float c_shiftY = 2.0f;  // Metri di compensazione asse Y

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {

                // Calcolo UV matematico puro legato alle percentuali geometriche della griglia
                float u = static_cast<float>(c) / (cols - 1);
                //float v = 1.0f - (static_cast<float>(r) / (rows - 1)); // Inversione asse delle righe (Nord -> Sud)
                float v = static_cast<float>(r) / (rows - 1);
                pTexCoords->point.set1Value(vertexIndex, u, v);

                // Calcolo posizione geografica (WGS84) del nodo corrente
                double currentLon = m_activeMetadata.MinLongitude + (c * deltaLon);
                double currentLat = m_activeMetadata.MaxLatitude - (r * deltaLat);

                // 1. Estrazione quota altimetrica reale dalla cache HGT (metodo nativo a riga 157 di dem.cpp)
                short rawElevation = GetElevationFromCache(currentLon, currentLat);

                // 2. APPLICAZIONE ENFATIZZAZIONE DELLA QUOTA PER IL TEST DI ALLINEAMENTO VISIVO
                double elevation = static_cast<double>(rawElevation) * 3.5;

                // 3. Proiezione cartografica cartesiama canonica (X=Est, Y=Nord)
                double epsgX = 0.0, epsgY = 0.0;
                LonLatToWebMercator(currentLon, currentLat, epsgX, epsgY);

                // 4. Trasformazione in Spazio Modello Locale azzerando il jittering float (metodo a riga 95 di dem.cpp)
                float localX = 0.0f, localY = 0.0f, localZ = 0.0f;
                //TGeoXf::ToModelSpace(epsgX, epsgY, elevation, m_activeMetadata, localX, localY, localZ);
                GeoXf.ToModelSpace(epsgX, epsgY, elevation, localX, localY, localZ);

                //float Emphasys = 1.0;
                // Assegnazione ortodossa GIS: X rimane Est, Y rimane Nord, Z rimane Quota (Altezza)
                //pCoords->point.set1Value(vertexIndex, localX, localY, localZ*Emphasys);
                float correctedX = localX - c_shiftX;
                float correctedY = localY - c_shiftY;

                // Assegnazione ortodossa GIS: X rimane Est, Y rimane Nord, Z rimane Quota (Altezza)
                pCoords->point.set1Value(vertexIndex, correctedX, correctedY, localZ * Emphasys);


                vertexIndex++;
            }
        }

        pTerrainSeparator->addChild(pTexCoords);
        pTerrainSeparator->addChild(pCoords);

        // =================================================================
        // 4. COSTRUZIONE FACCE INDICIZZATE (WINDING ORDER PER TERNA DESTRA CANONICA)
        // =================================================================
        SoIndexedFaceSet* pFaceSet = new SoIndexedFaceSet;
        int faceIndex = 0;

        for (int r = 0; r < rows - 1; ++r) {
            for (int c = 0; c < cols - 1; ++c) {
                int idxTopLeft = r * cols + c;
                int idxTopRight = r * cols + (c + 1);
                int idxBottomLeft = (r + 1) * cols + c;
                int idxBottomRight = (r + 1) * cols + (c + 1);

                // Generazione triangoli in senso antiorario (CCW) guardando la terna dall'alto (Z positivo)
                pFaceSet->coordIndex.set1Value(faceIndex++, idxTopLeft);
                pFaceSet->coordIndex.set1Value(faceIndex++, idxBottomLeft);
                pFaceSet->coordIndex.set1Value(faceIndex++, idxTopRight);
                pFaceSet->coordIndex.set1Value(faceIndex++, -1); // Separatore di faccia Coin3D

                pFaceSet->coordIndex.set1Value(faceIndex++, idxTopRight);
                pFaceSet->coordIndex.set1Value(faceIndex++, idxBottomLeft);
                pFaceSet->coordIndex.set1Value(faceIndex++, idxBottomRight);
                pFaceSet->coordIndex.set1Value(faceIndex++, -1);
            }
        }
        pTerrainSeparator->addChild(pFaceSet);

        // =================================================================
        // 5. SUGGERIMENTI DI OTTIMIZZAZIONE DI RENDERING HARDWARE (CCW)
        // =================================================================
        SoShapeHints* pHints = new SoShapeHints;
        pHints->shapeType.setValue(SoShapeHints::UNKNOWN_SHAPE_TYPE);
        pHints->vertexOrdering.setValue(SoShapeHints::COUNTERCLOCKWISE); // Forza il backface culling corretto sulla terna destra
        pTerrainSeparator->addChild(pHints);

        //PRINT("[MaaS Loader] Generazione DEM completata con successo in millisecondi.");
        return pTerrainSeparator;
    }



} // namespace maas
