// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QtCore/QString>
#include <QtCore/QMap>
#include <QtCore/QDateTime>
#include <vector>

// Forward declaration dei nodi Coin3D (Fuori dal namespace)
class SoSeparator;

namespace maas {

    QString ExtractGlbTexture(const QString& glbFilePath);


    // Struttura dati equivalente a DemMetadata (C#)
    class TDemMetadata
    {
        public:
            QDateTime GeneratedAt;
            QString SourceHgtFile;
            QString TextureFile;
            QString ProjectionSystem;
            double LocalOriginEpsgX{ 0.0 };
            double LocalOriginEpsgY{ 0.0 };
            double MinLongitude{ 0.0 };
            double MaxLongitude{ 0.0 };
            double MinLatitude{ 0.0 };
            double MaxLatitude{ 0.0 };
            int CropColumns{ 0 };
            int CropRows{ 0 };

        public:
            TDemMetadata();
            static TDemMetadata LoadFromFile(const QString& filePath);
            void SaveToFile(const QString& filePath) const;
    };

    //// Struttura di utilità per le trasformazioni geografiche (GeoXf)
    //class TGeoXf
    //{
    //    public:
    //        // Converte coordinate EPSG:3857 assolute nello spazio locale del modello 3D
    //        static void ToModelSpace(double epsgX, double epsgY, double layerZ,
    //            const TDemMetadata& context,
    //            float& outX, float& outY, float& outZ);

    //        static void ToWorldSpace(float modelX, float modelY, float modelZ,
    //            const TDemMetadata* context,
    //            double& outEpsgX, double& outEpsgY, double& outLayerZ);
    //};

    //class TGeoXf
    //{
    //private:
    //    // Due semplici double al posto del puntatore. Default a zero = BYPASS sicuro.
    //    double m_shiftX{ 0.0 };
    //    double m_shiftY{ 0.0 };

    //public:
    //    TGeoXf() = default;

    //    // Imposta l'origine fittizia (il tuo offset cartografico)
    //    void SetFalseOrigin(double x, double y) {
    //        m_shiftX = x;
    //        m_shiftY = y;
    //    }

    //    // Resetta l'origine a zero, attivando il bypass automatico
    //    void Reset() {
    //        m_shiftX = 0.0;
    //        m_shiftY = 0.0;
    //    }

    //    // Da Reali (EPSG:3857) a Locali (Modello 3D)
    //    void ToModelSpace(double epsgX, double epsgY, double layerZ,
    //        float& outX, float& outY, float& outZ) const
    //    {
    //        // Se m_shiftX e Y sono 0.0, l'operazione equivale a un cast e bypassa la traslazione
    //        outX = static_cast<float>(epsgX - m_shiftX);
    //        outY = static_cast<float>(epsgY - m_shiftY);
    //        outZ = static_cast<float>(layerZ);
    //    }

    //    // Da Locali (Modello 3D / Picking) a Reali (EPSG:3857)
    //    void ToWorldSpace(float modelX, float modelY, float modelZ,
    //        double& outEpsgX, double& outEpsgY, double& outLayerZ) const
    //    {
    //        outEpsgX = static_cast<double>(modelX) + m_shiftX;
    //        outEpsgY = static_cast<double>(modelY) + m_shiftY;
    //        outLayerZ = static_cast<double>(modelZ);
    //    }
    //};

    
    // Tassello interno SRTM caricato in RAM (Short normalizzati a 16-bit)
    struct TSrtmCell {
        int LatTile{ 0 };
        int LonTile{ 0 };
        int Resolution{ 3601 };
        std::vector<short> ElevationData;
    };

    // Il modulo DEM core riscritta per Coin3D
    class TDem
    {
    public:
        TDem();
        ~TDem();

        void LoadMetadata(const QString& jsonPath);

        //SoSeparator* LoadFromGlb(const QString& glbPath);

        // Genera la mesh del terreno con texture OSM e restituisce un SoSeparator*
        //SoSeparator* GenerateTerrainAsset(const QString& hgtPath, const QString& texturePath,
        //    double minLon, double minLat, double maxLon, double maxLqat);

        short GetElevationFromCache(double longitude, double latitude);
        const TDemMetadata& GetActiveMetadata() const { return m_activeMetadata; }

        SoSeparator* LoadFromFile(const QString& jsonPath, float Emphasys = 1.0f, TDemMetadata *DemmMeta=nullptr);

    private:
        TDemMetadata m_activeMetadata;
        QMap<QString, TSrtmCell> m_cellCache;
        QString m_dataDir;

    private:
        bool LoadTileIfNeeded(int latTile, int lonTile, const QString& hgtPath);
        QString GetTileNameFromCoords(int latTile, int lonTile) const;
    };

} // namespace maas
