// Copyright (c) 2026 Francesco Settembrini

#include <windows.h>
#include <commctrl.h>
#include <thread>
#include <atomic>
#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include <QDir>
#include <QStringList>
#include <QFileInfo>
#include <iostream>
#include <vector>
#include <string>

#include <random>
#include <QColor>

#include <Inventor/SbColor.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoMaterialBinding.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoCoordinate3.h>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoFaceSet.h>
#include <Inventor/nodes/SoDrawStyle.h>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoMaterial.h>

#include <iostream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

// OpenInventor includes
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoBaseColor.h>

#include <cmath>
#include <Inventor/SbRotation.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Metadati del DEM per lo shift dell'origine
#include "dem.h"
#include "shapes.h"
#include "TFormInfo.h"
#include "geoxf.h"

#include "utils.h"

using json = nlohmann::json;



#define WALK_LEVEL      15.0f
#define SCOOTER_LEVEL   20.0f
#define BIKE_LEVEL      25.0f
#define CAR_LEVEL       30.0f
#define BUS_LEVEL       35.0f
#define TRANSFER_LEVEL  17.5f

//#define LABEL_FONTNAME  "sharetech"
#define LABEL_FONTNAME  "georgia-bold"


namespace maas {


    void TUtils::ShowWinWait(const wchar_t* msg)
    {
        if (m_hTaskDlg) return;
        m_shouldClose.store(false);

        std::thread([msg]() {
            TASKDIALOGCONFIG cfg = { sizeof(cfg) };
            cfg.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_ALLOW_DIALOG_CANCELLATION;
            cfg.pszWindowTitle = L"MAAS";
            cfg.pszMainInstruction = msg;
            cfg.dwCommonButtons = 0;
            cfg.pfCallback = [](HWND hwnd, UINT uMsg, WPARAM, LPARAM, LONG_PTR) -> HRESULT {
                if (uMsg == TDN_CREATED) {
                    m_hTaskDlg = hwnd;

                    // Nasconde il pulsante "OK" che Windows crea in automatico
                    EnumChildWindows(hwnd, [](HWND hChild, LPARAM) -> BOOL {
                        wchar_t cls[32];
                        if (GetClassNameW(hChild, cls, 32) && wcscmp(cls, L"Button") == 0) {
                            ShowWindow(hChild, SW_HIDE);
                        }
                        return TRUE;
                        }, 0);

                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
                    SendMessage(hwnd, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 30);

                    if (m_shouldClose.load()) {
                        PostMessage(hwnd, TDM_CLICK_BUTTON, IDCANCEL, 0);
                    }
                }
                return S_OK;
                };
            TaskDialogIndirect(&cfg, nullptr, nullptr, nullptr);
            m_hTaskDlg = nullptr;
            }).detach();
    }

    void TUtils::CloseWinWait()
    {
        m_shouldClose.store(true);
        if (m_hTaskDlg) {
            // Messaggio ufficiale di Windows per chiudere un TaskDialog da codice
            PostMessage(m_hTaskDlg, TDM_CLICK_BUTTON, IDCANCEL, 0);
        }
    }

    double TUtils::Random(double Range)
    {
        return Range * std::rand()/double(RAND_MAX);
    }


    // Funzione che restituisce la lista dei percorsi assoluti di tutti i file .svg
    std::vector<std::string> TUtils::GetAllSvgFiles(const std::string& folderPath)
    {
        std::vector<std::string> svgPaths;

        QDir directory(QString::fromStdString(folderPath));

        if (!directory.exists()) {
            std::cerr << "[Errore Qt] La directory non esiste: " << folderPath << std::endl;
            return svgPaths;
        }

        QStringList filters;
        filters << "*.svg";
        directory.setNameFilters(filters);
        directory.setFilter(QDir::Files | QDir::NoDotAndDotDot); // Solo file reali [1, 2]

        QFileInfoList fileList = directory.entryInfoList();

            for (const QFileInfo& fileInfo : fileList)
            {
                svgPaths.push_back(fileInfo.absoluteFilePath().toStdString());
            }

        return svgPaths;
    }

    SbColor TUtils::RandomSbColor()
    {
        //float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        //float g = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        //float b = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

        float r = 0.25f + 0.75f*static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        float g = 0.25f + 0.75f*static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        float b = 0.25f + 0.75f*static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

        return SbColor(r, g, b);
    }

    QColor TUtils::RandomQtColor()
    {
        // Inizializzati come 'static' per preservare lo stato del generatore tra le chiamate
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<int> dis(0, 255); // Interi tra 0 e 255

        int r = dis(gen);
        int g = dis(gen);
        int b = dis(gen);

        return QColor(r, g, b);
    }

    SbVec3f TUtils::RandomSbVec3f(float Range)
    {
        return SbVec3f( Range * rand()/float(RAND_MAX),
            Range * rand()/float(RAND_MAX),
            Range * rand() / float(RAND_MAX) );
    }

    SoSeparator* TUtils::BuildAxes(float length)
    {
        SoSeparator* pRoot = new SoSeparator;
        assert(pRoot);
        pRoot->ref();

        {
            SoSeparator* pAxis = new SoSeparator;
            assert(pAxis);
            pRoot->addChild(pAxis);

            SoCoordinate3* pCoords = new SoCoordinate3();
            pCoords->point.set1Value(0, 0.0f, 0.0f, 0.0f);
            pCoords->point.set1Value(1, length, 0.0f, 0.0f);
            pRoot->addChild(pCoords);

            SoMaterial *pMat = new SoMaterial;
            assert(pMat);
            pRoot->addChild(pMat);
            pMat->diffuseColor = SbColor(1.0,0,0);

            SoLineSet *pLineSet = new SoLineSet;
            assert(pLineSet);
            pRoot->addChild(pLineSet);
        }

        {
            SoSeparator* pAxis = new SoSeparator;
            assert(pAxis);
            pRoot->addChild(pAxis);

            SoCoordinate3* pCoords = new SoCoordinate3();
            pCoords->point.set1Value(0, 0.0f, 0.0f, 0.0f);
            pCoords->point.set1Value(1, 0.0f, length, 0.0f);
            pRoot->addChild(pCoords);

            SoMaterial* pMat = new SoMaterial;
            assert(pMat);
            pRoot->addChild(pMat);
            pMat->diffuseColor = SbColor(0, 1.0, 0);

            SoLineSet* pLineSet = new SoLineSet;
            assert(pLineSet);
            pRoot->addChild(pLineSet);
        }

        {
            SoSeparator* pAxis = new SoSeparator;
            assert(pAxis);
            pRoot->addChild(pAxis);

            SoCoordinate3* pCoords = new SoCoordinate3();
            pCoords->point.set1Value(0, 0.0f, 0.0f, 0.0f);
            pCoords->point.set1Value(1, 0.0f, 0.0f, length);
            pRoot->addChild(pCoords);

            SoMaterial* pMat = new SoMaterial;
            assert(pMat);
            pRoot->addChild(pMat);
            pMat->diffuseColor = SbColor(0, 0, 1.0);

            SoLineSet* pLineSet = new SoLineSet;
            assert(pLineSet);
            pRoot->addChild(pLineSet);
        }

        pRoot->unrefNoDelete();
        return pRoot;
    }

    SoSeparator* TUtils::BuildFace(float size)
    {
        SoSeparator* pFaceSep = new SoSeparator();

        SoDrawStyle* pDrawStyle = new SoDrawStyle();
        pDrawStyle->style = SoDrawStyle::FILLED;
        pFaceSep->addChild(pDrawStyle);

        SoBaseColor* pColor = new SoBaseColor();
        pColor->rgb.setValue(0.7f, 0.7f, 0.7f); // Colore neutro
        pFaceSep->addChild(pColor);

        SoCoordinate3* pCoords = new SoCoordinate3();
        pCoords->point.set1Value(0, 0.0f, 0.0f, 0.0f);     // Basso-Sx (Origine)
        pCoords->point.set1Value(1, size, 0.0f, 0.0f);     // Basso-Dx
        pCoords->point.set1Value(2, size, size, 0.0f);     // Alto-Dx
        pCoords->point.set1Value(3, 0.0f, size, 0.0f);     // Alto-Sx
        pFaceSep->addChild(pCoords);

        SoFaceSet* pFaceSet = new SoFaceSet();
        pFaceSep->addChild(pFaceSet);

        return pFaceSep;
    }

    SoSeparator* TUtils::BuildSphere(SbVec3f center, float radius)
    {
        SoSeparator* pSphereSep = new SoSeparator();

        SoBaseColor* pColor = new SoBaseColor();
        pColor->rgb.setValue(1.0f, 0.0f, 0.0f);
        pSphereSep->addChild(pColor);

        SoDrawStyle* pDrawStyle = new SoDrawStyle();
        pDrawStyle->style = SoDrawStyle::FILLED;
        pSphereSep->addChild(pDrawStyle);

        SoTransform* pTransform = new SoTransform();
        pTransform->translation.setValue(center);
        pSphereSep->addChild(pTransform);

        SoSphere* pSphere = new SoSphere();
        pSphere->radius = radius;
        pSphereSep->addChild(pSphere);

        return pSphereSep;
    }

    /**
     * Estrae la rete stradale da una stringa GeoJSON in formato EPSG:3857,
     * applicando lo shift planare rispetto all'origine locale del DEM (Z-UP).
     *
     * @param geoJsonStr Stringa contenente il GeoJSON da parsare.
     * @param demMetadata Riferimento ai metadati del DEM per recuperare l'origine locale.
     * @param zOffset Quota altimetrica verticale fissa (asse Z).
     * @return Puntatore al nodo SoSeparator contenente la geometria della rete stradale.
     */
    void TUtils::DrawNetworks(TLayer* pLayer, const std::string& geoJsonStr,
        double XOffset, double YOffset, float zOffset, float LineThickness)
    {
        assert(pLayer);

        //SoSeparator* pRootNode = new SoSeparator;
        //pRootNode->ref();
        SoSeparator* pRootNode = pLayer->GetRoot();
        assert(pRootNode);

        //float RoadThickness = 6.0;

        try {
            json rootJson = json::parse(geoJsonStr);

            if (!rootJson.contains("features") || !rootJson["features"].is_array())
            {
                //pRootNode->unrefNoDelete();
                //return pRootNode;
                return;
            }

            for (const auto& feature : rootJson["features"])
            {
                if (!feature.contains("geometry") || feature["geometry"].is_null()) { continue;}

                const auto& geometry = feature["geometry"];
                std::string geometryType = geometry.value("type", "");

                if (geometryType == "LineString" && geometry.contains("coordinates"))
                {
                    const auto& coordinates = geometry["coordinates"];
                    if (!coordinates.is_array()) { continue; }

                    std::vector<SbVec3f> singleWayVertices;

                    for (const auto& coordinatePair : coordinates)
                    {
                        if (coordinatePair.is_array() && coordinatePair.size() >= 2) {
                            double globalX = coordinatePair[0].get<double>();
                            double globalY = coordinatePair[1].get<double>();

                            double localX = globalX - XOffset;
                            double localY = globalY - YOffset;

                            float finalX = static_cast<float>(localX);
                            float finalY = static_cast<float>(localY);
                            float finalZ = zOffset;                   

                            singleWayVertices.emplace_back(finalX, finalY, finalZ);
                        }
                    }

                    if (singleWayVertices.size() > 1)
                    {
                        int roadId = feature.value("id", -1);
                        std::string roadNameStd = "Via senza nome";
                        double roadLength = 0.0;

                        if (feature.contains("properties") && !feature["properties"].is_null()) {
                            const auto& props = feature["properties"];
                            roadNameStd = props.value("nome", "Via senza nome");
                            roadLength = props.value("lunghezza", 0.0);
                        }

                        TWayTag* pRoadInfo = new TWayTag(roadId, QString::fromStdString(roadNameStd), roadLength);

                        TPolyline *pPoly = new TPolyline(pRootNode, singleWayVertices);
                        pPoly->SetColor(RandomSbColor());
                        pPoly->SetThickness(LineThickness);
                        pPoly->SetUserData(pRoadInfo);
                        pPoly->Show(true);

                        pLayer->Add(pPoly);
                    }
                }
            }
        }
        catch (const json::parse_error& exception)
        {
            std::cerr << "[MaaS Error] JSON parsing failure in road network extraction: " << exception.what() << std::endl;
        }
        catch (const std::exception& exception)
        {
            std::cerr << "[MaaS Error] Standard exception caught: " << exception.what() << std::endl;
        }

        //pRootNode->unrefNoDelete();
        //return pRootNode;
    }

    void TUtils::DrawBusStops(TLayer* pLayer, const std::string& geoJsonStr,
        double XOffset, double YOffset, float zOffset,
        const QString& iconPath, float mastOffset, float markerSize,
        const SbColor& MastColor, float MastThickness)
    {
        assert(pLayer);

        SoSeparator* pRootNode = pLayer->GetRoot();
        assert(pRootNode);

        try {
            json rootJson = json::parse(geoJsonStr);

            if (!rootJson.contains("features") || !rootJson["features"].is_array())
            {
                //pRootNode->unrefNoDelete();
                //return pRootNode;
                return;
            }

            for (const auto& feature : rootJson["features"])
            {
                if (!feature.contains("geometry") || feature["geometry"].is_null()) { continue; }

                const auto& geometry = feature["geometry"];
                std::string geometryType = geometry.value("type", "");

                if (geometryType == "Point" && geometry.contains("coordinates"))
                {
                    const auto& coords = geometry["coordinates"];
                    if (!coords.is_array() || coords.size() < 2) { continue; }

                    double globalX = coords[0].get<double>();
                    double globalY = coords[1].get<double>();

                    float finalX = static_cast<float>(globalX - XOffset);
                    float finalY = static_cast<float>(globalY - YOffset);
                    float finalZ = zOffset;

                    SbVec3f stopPos(finalX, finalY, finalZ);

                    // Estrazione metadati dal GeoJSON
                    int stopIdInt = feature.value("id", -1);
                    std::string stopIdStr = "";
                    std::string stopNameStd = "Fermata senza nome";

                    if (feature.contains("properties") && !feature["properties"].is_null())
                    {
                        const auto& props = feature["properties"];
                        stopIdInt = props.value("stop_id_int", -1);
                        stopIdStr = props.value("stop_id", "");
                        stopNameStd = props.value("nome", "Fermata senza nome");
                    }

                    // Formattazione nome con l'ID stringato (es. "[1042] Piazza Moro")
                    //QString tagDisplayName = stopIdStr.empty()
                    //    ? QString::fromStdString(stopNameStd)
                    //    : QString("[%1] %2").arg(QString::fromStdString(stopIdStr),
                    // QString::fromStdString(stopNameStd));
                    QString tagDisplayName = stopIdStr.c_str();

                    // Creazione del tag informativo maas::TMarkerTag
                    maas::TMarkerTag* pStopTag = new maas::TMarkerTag(stopIdInt, tagDisplayName);

                    // Creazione del TPinnedMarker sulla scena Coin3D
                    TPinnedMarker* pMarker = new TPinnedMarker(pRootNode, stopPos,
                        (mastOffset + Random(mastOffset))/2.0f, iconPath, markerSize);
                    pMarker->SetLabel(tagDisplayName.toStdString());
                    pMarker->SetUserData(pStopTag);
                    pMarker->Show(true);
                    pMarker->SetColor(MastColor);
                    pMarker->SetThickness(MastThickness);
                    pMarker->GetMarker()->GetLabel()->Show(false);

                    pMarker->GetLabel()->SetFontName(LABEL_FONTNAME);

                    pLayer->Add(pMarker);
                }
            }
        }
        catch (const json::parse_error& exception)
        {
            //std::cerr << "[MaaS Error] JSON parsing failure in bus stops extraction: " << exception.what() << std::endl;
            PRINT(QString::asprintf("[MaaS Error] JSON parsing failure in bus stops extraction: %s", exception.what()));
        }
        catch (const std::exception& exception)
        {
            //std::cerr << "[MaaS Error] Standard exception caught: " << exception.what() << std::endl;
            PRINT(QString::asprintf("[MaaS Error] Standard exception caught: %s", exception.what()));
        }

        //pRootNode->unrefNoDelete();
        //return pRootNode;
    }


    void TUtils::DrawVehicles(TLayer* pLayer, const std::string& geoJsonStr,
        double XOffset, double YOffset, float zOffset,
        const std::array<QString, 2>& glyphPaths, float mastOffset, float markerSize,
        const std::array<SbColor, 2>& mastColors, float mastThickness)
    {
        assert(pLayer);

        SoSeparator* pRootNode = pLayer->GetRoot();
        assert(pLayer);

        if (geoJsonStr.empty())
        {
            return;
        }

        try {
            json rootJson = json::parse(geoJsonStr);

            if (!rootJson.contains("features") || !rootJson["features"].is_array())
            {
                return;
            }

            for (const auto& feature : rootJson["features"])
            {
                if (!feature.contains("geometry") || feature["geometry"].is_null()) { continue; }

                const auto& geometry = feature["geometry"];
                std::string geometryType = geometry.value("type", "");

                if (geometryType == "Point" && geometry.contains("coordinates"))
                {
                    const auto& coords = geometry["coordinates"];
                    if (!coords.is_array() || coords.size() < 2) { continue; }

                    double globalX = coords[0].get<double>();
                    double globalY = coords[1].get<double>();

                    SbVec3f vehiclePos(
                        static_cast<float>(globalX - XOffset),
                        static_cast<float>(globalY - YOffset),
                        zOffset
                    );

                    int vehicleId = feature.value("id", -1);
                    std::string vTypeStd = "unknown";
                    std::string plateStd = "";
                    bool isAvailable = true;
                    double hourlyRate = 0.0;

                    if (feature.contains("properties") && !feature["properties"].is_null()) {
                        const auto& props = feature["properties"];
                        vTypeStd = props.value("vehicle_type", "unknown");
                        plateStd = props.value("license_plate", "");
                        isAvailable = props.value("is_available", true);
                        hourlyRate = props.value("hourly_rate", 0.0);
                    }

                    QString qType = QString::fromStdString(vTypeStd);
                    QString qPlate = QString::fromStdString(plateStd);
                    QString displayName = QString("[%1] %2 (%3 €/h)")
                        .arg(qType, qPlate)
                        .arg(hourlyRate, 0, 'f', 2);

                    // Indice 0 = disponibile (verde), Indice 1 = noleggiato (rosso)
                    int stateIdx = isAvailable ? 0 : 1;

                    auto* pVehicleTag = new maas::TVehicleTag(vehicleId, displayName,
                        qType, qPlate, isAvailable, hourlyRate );

                    TPinnedMarker* pMarker = new TPinnedMarker(pRootNode, vehiclePos,
                        (mastOffset + Random(mastOffset))/2.0f, glyphPaths[stateIdx], markerSize );

                    pMarker->SetLabel(displayName.toStdString());
                    pMarker->SetUserData(pVehicleTag);
                    pMarker->SetColor(mastColors[stateIdx]);
                    pMarker->SetThickness(mastThickness);
                    pMarker->Show(true);

                    pMarker->ShowLabel(true);
                    pMarker->GetLabel()->SetFontName(LABEL_FONTNAME);

                    pLayer->Add(pMarker);
                }
            }
        }
        catch (const json::parse_error& exception)
        {
            PRINT(QString("[MaaS Error] JSON parsing failure in vehicles extraction: %1").arg(exception.what()));
        }
        catch (const std::exception& exception)
        {
            PRINT(QString("[MaaS Error] Standard exception caught in DrawVehicles: %1").arg(exception.what()));
        }
    }

    void TUtils::DrawVehiclesAPI(TLayer* pLayer, const std::string& geoJsonStr,
        double XOffset, double YOffset, float zOffset,
        const std::array<QString, 2>& glyphPaths, float mastOffset, float markerSize,
        const std::array<SbColor, 2>& mastColors, float mastThickness)
    {
        assert(pLayer);

        SoSeparator* pRootNode = pLayer->GetRoot();
        assert(pRootNode);

        if (geoJsonStr.empty())
        {
            return;
        }

        try {
            json rootJson = json::parse(geoJsonStr);

            if (!rootJson.contains("features") || !rootJson["features"].is_array())
            {
                return;
            }

            // Il microservizio REST non invia "vehicle_type": lo ricaviamo dal nome del layer ("car", "bike", "scooter")
            std::string vTypeStd = pLayer->GetName().toStdString(); // Se GetName() restituisce std::string, usa direttamente pLayer->GetName()
            QString qType = QString::fromStdString(vTypeStd);

            constexpr double R = 6378137.0;
            constexpr double PI = 3.14159265358979323846;

            for (const auto& feature : rootJson["features"])
            {
                if (!feature.contains("geometry") || feature["geometry"].is_null()) { continue; }

                const auto& geometry = feature["geometry"];
                if (geometry.value("type", "") != "Point" || !geometry.contains("coordinates")) { continue; }

                const auto& coords = geometry["coordinates"];
                if (!coords.is_array() || coords.size() < 2) { continue; }

                // 1. Le REST API Django restituiscono sempre WGS84 (Lon, Lat in gradi) -> Proiezione diretta in EPSG:3857
                double lon = coords[0].get<double>();
                double lat = coords[1].get<double>();

                double globalX = R * (lon * PI / 180.0);
                double globalY = R * std::log(std::tan(PI / 4.0 + (lat * PI / 180.0) / 2.0));

                SbVec3f vehiclePos(
                    static_cast<float>(globalX - XOffset),
                    static_cast<float>(globalY - YOffset),
                    zOffset
                );

                // 2. Estrazione proprietà specifiche dello schema REST API Django
                int vehicleId = feature.value("id", -1);
                std::string plateStd = "";
                bool isAvailable = true;
                double hourlyRate = 0.0;

                if (feature.contains("properties") && !feature["properties"].is_null()) {
                    const auto& props = feature["properties"];

                    plateStd = props.value("license_plate", "");
                    isAvailable = props.value("is_available", true);

                    // Django serializza i DecimalField come stringhe (es. "15.00")
                    std::string rateStr = props.value("hourly_rate", "0.00");
                    try {
                        hourlyRate = std::stod(rateStr);
                    }
                    catch (...) {
                        hourlyRate = 0.0;
                    }
                }

                QString qPlate = QString::fromStdString(plateStd);
                //QString displayName = QString("[%1] %2 (%3 €/h)")
                //    .arg(qType, qPlate)
                //    .arg(hourlyRate, 0, 'f', 2);
                QString displayName = QString("%1").arg(qPlate);

                // Indice 0 = disponibile (verde), Indice 1 = noleggiato (rosso)
                int stateIdx = isAvailable ? 0 : 1;

                auto* pVehicleTag = new maas::TVehicleTag(vehicleId, displayName,
                    qType, qPlate, isAvailable, hourlyRate);

                TPinnedMarker* pMarker = new TPinnedMarker(pRootNode, vehiclePos,
                    (mastOffset + Random(mastOffset)) / 2.0f,
                    //mastOffset,
                    glyphPaths[stateIdx], markerSize);

                pMarker->SetLabel(displayName.toStdString());
                pMarker->SetUserData(pVehicleTag);
                pMarker->SetColor(mastColors[stateIdx]);
                pMarker->SetThickness(mastThickness);
                pMarker->Show(true);
                //pMarker->ShowLabel(true);
                pMarker->GetLabel()->SetFontName(LABEL_FONTNAME);

                pLayer->Add(pMarker);
            }
        }
        catch (const json::parse_error& exception)
        {
            PRINT(QString("[MaaS Error] JSON parsing failure in DrawVehiclesAPI: %1").arg(exception.what()));
        }
        catch (const std::exception& exception)
        {
            PRINT(QString("[MaaS Error] Standard exception caught in DrawVehiclesAPI: %1").arg(exception.what()));
        }
    }


    //void TUtils::DrawVehicles(TLayer* pLayer, const std::string& geoJsonStr,
    //    double XOffset, double YOffset, float zOffset,
    //    const std::array<QString, 2>& glyphPaths, float mastOffset, float markerSize,
    //    const std::array<SbColor, 2>& mastColors, float mastThickness)
    //{
    //    assert(pLayer);

    //    SoSeparator* pRootNode = pLayer->GetRoot();
    //    assert(pRootNode);

    //    if (geoJsonStr.empty())
    //    {
    //        return;
    //    }

    //    try {
    //        json rootJson = json::parse(geoJsonStr);

    //        if (!rootJson.contains("features") || !rootJson["features"].is_array())
    //        {
    //            return;
    //        }

    //        // Recupera il nome del layer come fallback per vehicle_type (es. "car", "bike", "scooter")
    //        std::string defaultVehicleType = pLayer->GetName().toStdString(); // Se GetName() restituisce std::string, rimuovi .toStdString()

    //        for (const auto& feature : rootJson["features"])
    //        {
    //            if (!feature.contains("geometry") || feature["geometry"].is_null()) { continue; }

    //            const auto& geometry = feature["geometry"];
    //            std::string geometryType = geometry.value("type", "");

    //            if (geometryType == "Point" && geometry.contains("coordinates"))
    //            {
    //                const auto& coords = geometry["coordinates"];
    //                if (!coords.is_array() || coords.size() < 2) { continue; }

    //                double globalX = coords[0].get<double>();
    //                double globalY = coords[1].get<double>();

    //                // Conversione automatica da WGS84 (EPSG:4326, REST API) a Web Mercator (EPSG:3857, DB Locale)
    //                if (std::abs(globalX) <= 180.0 && std::abs(globalY) <= 90.0) {
    //                    constexpr double R = 6378137.0;
    //                    constexpr double PI = 3.14159265358979323846;
    //                    double lonRad = globalX * PI / 180.0;
    //                    double latRad = globalY * PI / 180.0;
    //                    globalX = R * lonRad;
    //                    globalY = R * std::log(std::tan(PI / 4.0 + latRad / 2.0));
    //                }

    //                SbVec3f vehiclePos(
    //                    static_cast<float>(globalX - XOffset),
    //                    static_cast<float>(globalY - YOffset),
    //                    zOffset
    //                );

    //                int vehicleId = feature.value("id", -1);
    //                std::string vTypeStd = defaultVehicleType;
    //                std::string plateStd = "";
    //                bool isAvailable = true;
    //                double hourlyRate = 0.0;

    //                if (feature.contains("properties") && !feature["properties"].is_null()) {
    //                    const auto& props = feature["properties"];

    //                    // 1. Tipo veicolo: usa quello del JSON (DB locale) o il nome del layer (REST API)
    //                    vTypeStd = props.value("vehicle_type", defaultVehicleType);

    //                    // 2. Targa e disponibilità
    //                    plateStd = props.value("license_plate", "");
    //                    isAvailable = props.value("is_available", true);

    //                    // 3. Tariffa oraria: gestisce sia numero (DB locale) che stringa "15.00" (REST API)
    //                    if (props.contains("hourly_rate") && !props["hourly_rate"].is_null()) {
    //                        if (props["hourly_rate"].is_number()) {
    //                            hourlyRate = props["hourly_rate"].get<double>();
    //                        }
    //                        else if (props["hourly_rate"].is_string()) {
    //                            try {
    //                                hourlyRate = std::stod(props["hourly_rate"].get<std::string>());
    //                            }
    //                            catch (...) {
    //                                hourlyRate = 0.0;
    //                            }
    //                        }
    //                    }
    //                }

    //                QString qType = QString::fromStdString(vTypeStd);
    //                QString qPlate = QString::fromStdString(plateStd);
    //                QString displayName = QString("[%1] %2 (%3 €/h)")
    //                    .arg(qType, qPlate)
    //                    .arg(hourlyRate, 0, 'f', 2);

    //                // Indice 0 = disponibile (verde), Indice 1 = noleggiato (rosso)
    //                int stateIdx = isAvailable ? 0 : 1;

    //                auto* pVehicleTag = new maas::TVehicleTag(vehicleId, displayName,
    //                    qType, qPlate, isAvailable, hourlyRate);

    //                TPinnedMarker* pPinned = new TPinnedMarker(pRootNode, vehiclePos,
    //                    (mastOffset + Random(mastOffset)) / 2.0f, glyphPaths[stateIdx], markerSize);

    //                pPinned->SetLabel(displayName.toStdString());
    //                pPinned->SetUserData(pVehicleTag);
    //                pPinned->SetColor(mastColors[stateIdx]);
    //                pPinned->SetThickness(mastThickness);
    //                pPinned->Show(true);

    //                pLayer->Add(pPinned);
    //            }
    //        }
    //    }
    //    catch (const json::parse_error& exception)
    //    {
    //        PRINT(QString("[MaaS Error] JSON parsing failure in vehicles extraction: %1").arg(exception.what()));
    //    }
    //    catch (const std::exception& exception)
    //    {
    //        PRINT(QString("[MaaS Error] Standard exception caught in DrawVehicles: %1").arg(exception.what()));
    //    }
    //}


void TUtils::DrawRoutes(TLayer* pLayer, const std::string& jsonStr,
    double XOffset, double YOffset, float zOffset,
    const SbColor& RouteColor, float RouteThickness)
{
    assert(pLayer);

    SoSeparator* pRootNode = pLayer->GetRoot();
    assert(pRootNode);

    try
    {
        json rootJson = json::parse(jsonStr);

        if (rootJson.contains("error"))
        {
            PRINT(QString::asprintf("[MaaS Error] Routing error: %s",
                rootJson["error"].get<std::string>().c_str()));
            return;
        }

        if (!rootJson.contains("coordinates") || !rootJson["coordinates"].is_array())
        {
            return;
        }

        std::vector<SbVec3f> vertices;
        vertices.reserve(rootJson["coordinates"].size());

        for (const auto& pt : rootJson["coordinates"])
        {
            if (!pt.contains("lon") || !pt.contains("lat")) { continue; }

            double lon = pt["lon"].get<double>();
            double lat = pt["lat"].get<double>();

            // Conversione WGS84 (EPSG:4326) -> Web Mercator (EPSG:3857) in metri
            double globalX = 0.0;
            double globalY = 0.0;
            LonLatToWebMercator(lon, lat, globalX, globalY);

            // Traslazione alla Falsa Origine
            float finalX = static_cast<float>(globalX - XOffset);
            float finalY = static_cast<float>(globalY - YOffset);
            float finalZ = zOffset;

            vertices.emplace_back(finalX, finalY, finalZ);
        }

        if (vertices.size() < 2)
        {
            PRINT("[MaaS Warning] Troppi pochi vertici per disegnare la route.");
            return;
        }

        TPolyline *pPline = new TPolyline(pRootNode, vertices);
        pPline->Show(true);
        pPline->SetColor(RouteColor);
        pPline->SetThickness(RouteThickness);
        pLayer->Add(pPline);
    }
    catch (const json::parse_error& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] JSON parsing failure in route extraction: %s", exception.what()));
    }
    catch (const std::exception& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] Standard exception caught in DrawRoutes: %s", exception.what()));
    }
}

void TUtils::DrawRoutes(TLayer* pLayer, const std::string& jsonStr,
    TVecTTSInfo& outTTSInfo,
    double XOffset, double YOffset, float zOffset,
    const SbColor& RouteColor, float RouteThickness)
{
    assert(pLayer);
    outTTSInfo.clear();

    SoSeparator* pRootNode = pLayer->GetRoot();
    assert(pRootNode);

    try
    {
        json rootJson = json::parse(jsonStr);

        if (rootJson.contains("error"))
        {
            PRINT(QString::asprintf("[MaaS Error] Routing error: %s",
                rootJson["error"].get<std::string>().c_str()));
            return;
        }

        if (!rootJson.contains("steps") || !rootJson["steps"].is_array())
        {
            PRINT("[MaaS Warning] Nessun array 'steps' trovato nel JSON della route.");
            return;
        }

        for (const auto& step : rootJson["steps"])
        {
            if (!step.contains("geometry") || !step["geometry"].is_object()) { continue; }

            const auto& geom = step["geometry"];
            if (!geom.contains("coordinates") || !geom["coordinates"].is_array()) { continue; }

            const auto& coords = geom["coordinates"];
            std::vector<SbVec3f> vertices;
            vertices.reserve(coords.size());

            for (const auto& pt : coords)
            {
                // Nel GeoJSON LineString standard ogni punto è un array [lon, lat]
                if (!pt.is_array() || pt.size() < 2) { continue; }

                double lon = pt[0].get<double>();
                double lat = pt[1].get<double>();

                // Conversione WGS84 (EPSG:4326) -> Web Mercator (EPSG:3857) in metri
                double globalX = 0.0;
                double globalY = 0.0;
                LonLatToWebMercator(lon, lat, globalX, globalY);

                // Traslazione alla Falsa Origine
                float finalX = static_cast<float>(globalX - XOffset);
                float finalY = static_cast<float>(globalY - YOffset);
                float finalZ = zOffset;

                vertices.emplace_back(finalX, finalY, finalZ);
            }

            if (vertices.size() < 2)
            {
                continue;
            }

            // Crea la singola polilinea Coin3D per questo tratto stradale
            TPolyline* pPline = new TPolyline(pRootNode, vertices);
            pPline->Show(true);
            pPline->SetColor(RouteColor);
            pPline->SetThickness(RouteThickness);
            pLayer->Add(pPline);

            // Popola la struttura di associazione 1-a-1 (Testo <-> TShape*)
            QString strInstruction = step.contains("instruction")
                ? QString::fromStdString(step["instruction"].get<std::string>())
                : QString("Tratto stradale");

            TTTSInfo info;
            info.strText = strInstruction;
            info.pShape = pPline; // TPolyline* eredita da TShape*
            outTTSInfo.push_back(info);
        }
    }
    catch (const json::parse_error& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] JSON parsing failure in route extraction: %s", exception.what()));
    }
    catch (const std::exception& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] Standard exception caught in DrawRoutes: %s", exception.what()));
    }
}


void TUtils::DrawIntermodalRoute(
    TLayer* pLayer,
    const std::string& jsonStr,
    TVecTTSInfo& outTTSInfo,
    double XOffset,
    double YOffset,
    float baseZOffset,
    float baseThickness)
{
    assert(pLayer);
    outTTSInfo.clear();

    SoSeparator* pRootNode = pLayer->GetRoot();
    assert(pRootNode);

    const float WalkLevel = baseZOffset + WALK_LEVEL;
    const float ScooterLevel = baseZOffset + SCOOTER_LEVEL;
    const float BikeLevel = baseZOffset + BIKE_LEVEL;
    const float CarLevel = baseZOffset + CAR_LEVEL;
    const float BusLevel = baseZOffset + BUS_LEVEL;
    const float TransferLevel = baseZOffset + TRANSFER_LEVEL;

    //auto getModeStyle = [&](const std::string& mode, float& outZ, SbColor& outColor, float& outThick) {
    //    if (mode == "WALK") {
    //        outZ = WalkLevel;
    //        outColor = SbColor(0.18f, 0.80f, 0.44f); // Verde smeraldo
    //        outThick = baseThickness;
    //    }
    //    else if (mode == "SCOOTER") {
    //        outZ = ScooterLevel;
    //        outColor = SbColor(0.00f, 0.82f, 0.83f); // Ciano elettrico
    //        outThick = baseThickness + 1.0f;
    //    }
    //    else if (mode == "BIKE") {
    //        outZ = BikeLevel;
    //        outColor = SbColor(0.90f, 0.49f, 0.13f); // Arancione
    //        outThick = baseThickness + 1.0f;
    //    }
    //    else if (mode == "CAR") {
    //        outZ = CarLevel;
    //        outColor = SbColor(0.20f, 0.60f, 0.86f); // Blu reale
    //        outThick = baseThickness + 2.0f;
    //    }
    //    else if (mode == "BUS") {
    //        outZ = BusLevel;
    //        outColor = SbColor(0.95f, 0.77f, 0.06f); // Giallo AMTAB
    //        outThick = baseThickness + 3.0f;
    //    }
    //    else {
    //        // Archi virtuali TRANSFER_* (colore magenta/viola)
    //        outZ = TransferLevel;
    //        outColor = SbColor(0.75f, 0.20f, 0.90f);
    //        outThick = baseThickness + 1.5f;
    //    }
    //    };

    auto getModeStyle = [&](const std::string& mode, float& outZ, SbColor& outColor, float& outThick) {
        if (mode == "WALK") {
            outZ = WalkLevel;
            outColor = SbColor(0.00f, 0.85f, 0.00f); // Verde Segnale puro
            outThick = baseThickness;
        }
        else if (mode == "SCOOTER") {
            outZ = ScooterLevel;
            outColor = SbColor(0.00f, 0.85f, 1.00f); // Ciano Laser
            outThick = baseThickness + 1.0f;
        }
        else if (mode == "BIKE") {
            outZ = BikeLevel;
            outColor = SbColor(1.00f, 0.35f, 0.00f); // Arancio Racing
            outThick = baseThickness + 1.0f;
        }
        else if (mode == "CAR") {
            outZ = CarLevel;
            outColor = SbColor(0.15f, 0.45f, 1.00f); // Blu Cobalto Elettrico
            outThick = baseThickness + 2.0f;
        }
        else if (mode == "BUS") {
            outZ = BusLevel;
            outColor = SbColor(1.00f, 0.80f, 0.00f); // Giallo Ambra puro
            outThick = baseThickness + 3.0f;
        }
        else {
            // Archi virtuali TRANSFER_*
            outZ = TransferLevel;
            outColor = SbColor(0.95f, 0.00f, 0.50f); // Magenta / Crimson Pop
            outThick = baseThickness + 1.5f;
        }
        };

    try
    {
        json rootJson = json::parse(jsonStr);
        if (rootJson.contains("error"))
        {
            PRINT(QString::asprintf("[MaaS Error] Intermodal routing error: %s",
                rootJson["error"].get<std::string>().c_str()));
            return;
        }

        if (!rootJson.contains("steps") || !rootJson["steps"].is_array())
        {
            PRINT("[MaaS Warning] Nessun array 'steps' trovato nel JSON intermodale.");
            return;
        }

        const auto& steps = rootJson["steps"];
        for (size_t idx = 0; idx < steps.size(); ++idx)
        {
            const auto& step = steps[idx];
            if (!step.contains("geometry") || !step["geometry"].is_object()) { continue; }
            const auto& geom = step["geometry"];
            if (!geom.contains("coordinates") || !geom["coordinates"].is_array()) { continue; }

            const auto& coords = geom["coordinates"];
            if (coords.size() < 2) { continue; }

            std::string mode = step.value("mode", "WALK");
            float zStart = WalkLevel;
            float zEnd = WalkLevel;
            SbColor segColor(0.18f, 0.80f, 0.44f);
            float segThick = baseThickness;

            getModeStyle(mode, zStart, segColor, segThick);
            zEnd = zStart;

            // Rampa 3D inclinata per gli archi virtuali TRANSFER_* tra livello precedente e successivo
            if (mode.rfind("TRANSFER_", 0) == 0)
            {
                std::string prevMode = (idx > 0) ? steps[idx - 1].value("mode", "WALK") : "WALK";
                std::string nextMode = (idx + 1 < steps.size()) ? steps[idx + 1].value("mode", "WALK") : "WALK";

                SbColor dummyCol;
                float dummyThick;
                getModeStyle(prevMode, zStart, dummyCol, dummyThick);
                getModeStyle(nextMode, zEnd, dummyCol, dummyThick);
            }

            std::vector<SbVec3f> vertices;
            vertices.reserve(coords.size());
            const size_t nPts = coords.size();

            for (size_t pIdx = 0; pIdx < nPts; ++pIdx)
            {
                const auto& pt = coords[pIdx];
                if (!pt.is_array() || pt.size() < 2) { continue; }

                double lon = pt[0].get<double>();
                double lat = pt[1].get<double>();

                double globalX = 0.0;
                double globalY = 0.0;
                LonLatToWebMercator(lon, lat, globalX, globalY);

                float finalX = static_cast<float>(globalX - XOffset);
                float finalY = static_cast<float>(globalY - YOffset);

                float t = (nPts > 1) ? static_cast<float>(pIdx) / static_cast<float>(nPts - 1) : 0.0f;
                float finalZ = zStart + t * (zEnd - zStart);

                vertices.emplace_back(finalX, finalY, finalZ);
            }

            if (vertices.size() < 2) { continue; }

            TPolyline* pPline = new TPolyline(pRootNode, vertices);
            pPline->Show(true);
            pPline->SetColor(segColor);
            pPline->SetThickness(segThick);
            pLayer->Add(pPline);

            QString strInstruction = step.contains("instruction")
                ? QString::fromStdString(step["instruction"].get<std::string>())
                : QString("Tratto intermodale");

            TTTSInfo info;
            info.strText = strInstruction;
            info.pShape = pPline;
            outTTSInfo.push_back(info);
        }
    }
    catch (const json::parse_error& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] JSON parsing failure in DrawIntermodalRoute: %s", exception.what()));
    }
    catch (const std::exception& exception)
    {
        PRINT(QString::asprintf("[MaaS Error] Standard exception caught in DrawIntermodalRoute: %s", exception.what()));
    }
}

    void TUtils::RandomSbVec3f(const SbBox3f& Bounds, int nCount, TVecSbVec3f& Vecs)
    {
        Vecs.clear();

        if (nCount <= 0 || Bounds.isEmpty())
            return;

        Vecs.reserve(nCount);

        srand(static_cast<unsigned int>(::GetCurrentTime()));

        const SbVec3f& minPt = Bounds.getMin();
        SbVec3f size = Bounds.getSize();
        //Bounds.getSize(&size[0], &size[1], &size[2]);

        for (int i = 0; i < nCount; ++i)
        {
            float rx = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            float ry = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            float rz = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);

            Vecs.push_back(SbVec3f(
                minPt[0] + rx * size[0],
                minPt[1] + ry * size[1],
                minPt[2] + rz * size[2]
            ));
        }
    }

    void TUtils::RandomSbRots(int nCount, TVecSbRots& Rots)
    {
        Rots.clear();

        if (nCount <= 0)
            return;

        Rots.reserve(nCount);
        
        srand(static_cast<unsigned int>(::GetCurrentTime()));

        for (int i = 0; i < nCount; ++i)
        {
            float u1 = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            float u2 = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
            float u3 = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);

            float sq1 = std::sqrt(1.0f - u1);
            float sq2 = std::sqrt(u1);
            float theta1 = 2.0f * static_cast<float>(M_PI) * u2;
            float theta2 = 2.0f * static_cast<float>(M_PI) * u3;

            // Costruttore SbRotation(q0, q1, q2, q3) dove q3 è la parte scalare (w)
            Rots.push_back(SbRotation(
                sq1 * std::sin(theta1),
                sq1 * std::cos(theta1),
                sq2 * std::sin(theta2),
                sq2 * std::cos(theta2)
            ));
        }
    }


} // namespace maas 

