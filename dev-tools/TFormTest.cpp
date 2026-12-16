// Copyright (c) 2026 Francesco Settembrini

#include <windows.h>

#include <random>

#include <sstream>
#include <string>

#include <iostream>
#include <vector>
#include <string>
#include <cstring>

#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QWidget>
#include <QMessageBox>
#include <QDebug>
#include <QCoreApplication>
#include <QDir>
#include <QString>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoVertexProperty.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoText2.h>
#include <Inventor/VRMLnodes/SoVRMLBillboard.h>
#include <Inventor/nodes/SoLightModel.h>
#include <Inventor/nodes/SoEnvironment.h>
#include <Inventor/nodes/SoDirectionalLight.h>
#include <Inventor/nodes/SoDrawStyle.h>

#include <nlohmann/json.hpp>

#include "T3DViewer.h"
#include "TFormInfo.h"

#include "dem.h"
#include "shapes.h"
#include "commdefs.h"
#include "utils.h"

#include "TFormTest.h"
#include "ui_TFormTest.h"

#include "stb_image_write.h"


using json = nlohmann::json;

namespace maas {

    TFormTest *g_pFormTest = nullptr;

    TFormTest::TFormTest(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
    {
        ui = new Ui::TFormTest;
        ui->setupUi(this);

        srand(::GetCurrentTime());

        assert(g_p3DViewer);
        g_p3DViewer->EnableCameraZUp(true);

        TCameraInfo CamInfo;
        g_p3DViewer->GetCameraInfo(CamInfo);
        CamInfo.strName = "view--01";
        CamInfo.Position = SbVec3f(12.232, 24.459, 24.005);
        CamInfo.Orientation = SbRotation(0.086, 0.398, 0.892, 0.195);
        g_p3DViewer->SetCameraInfo(CamInfo);


        connect(ui->pushButton_DrawCones, &QPushButton::clicked, this, &TFormTest::onDrawCones);
        connect(ui->pushButton_DrawSpheres, &QPushButton::clicked, this, &TFormTest::onDrawSpheres);
        connect(ui->pushButton_ClearAll, &QPushButton::clicked, this, &TFormTest::onClearAll);

        connect(ui->pushButton_DrawLabels, &QPushButton::clicked, this, &TFormTest::onDrawLabels);
        connect(ui->pushButton_DrawMarkers, &QPushButton::clicked, this, &TFormTest::onDrawMarkers);
        connect(ui->pushButton_DrawPinnedMarkers, &QPushButton::clicked, this, &TFormTest::onDrawPinnedMarkers);

        connect(ui->pushButton_DrawJson, &QPushButton::clicked, this, &TFormTest::onDrawJson);
        connect(ui->pushButton_DrawGeoJson, &QPushButton::clicked, this, &TFormTest::onDrawGeoJson);

        connect(ui->pushButton_LoadDem, &QPushButton::clicked, this, &TFormTest::onLoadDem);
        connect(ui->pushButton_DrawShapes, &QPushButton::clicked, this, &TFormTest::onDrawShapes);

        connect(ui->pushButton_GetCameraInfo, &QPushButton::clicked, this, &TFormTest::onGetCameraInfo);

        //GeoJsonCoin3D();
        onDrawMarkers();
        //onDrawLabels();
    }

    TFormTest::~TFormTest()
    {
        delete ui;
    }

    void TFormTest::onGetCameraInfo()
    {
        GetCameraInfo();
    }

    void TFormTest::GetCameraInfo()
    {
        assert(g_p3DViewer);

        PRINT("CAMERA INFO:");

        TCameraInfo Info;
        g_p3DViewer->GetCameraInfo(Info);

                                            // posizione
        QString strTemp = QString::asprintf("Camera Position: [X,Y,Z]\n%6.3f,%6.3f,%6.3f",
            Info.Position[0], Info.Position[1], Info.Position[2]);
        PRINT(strTemp);

                                            // orientamento (quaternioni)
        const float* q  = Info.Orientation.getValue();
        assert(q);
        strTemp = QString::asprintf("Camera Orientation: [qx,qy,qz,qw]\n%6.3f,%6.3f,%6.3f,%6.3f",
            q[0], q[1], q[2], q[3]);
        PRINT(strTemp); 
                                            // distanza focale
        strTemp = QString::asprintf("Camera Focal Distance:\n%6.3f", Info.FocalDistance);
        PRINT(strTemp);
                                            // altezza o FOV
        strTemp = QString::asprintf("Camera Height or FOV:\n%6.3f", Info.HeightAngleOrHeight);
        PRINT(strTemp);

        strTemp = QString::asprintf("Camera Type:\n%s", Info.bIsPerspective ? "perspective" : "ortho");
        PRINT(strTemp);
        PRINT("");
    }

    void TFormTest::onDrawCones()
    {
        PRINT("Draw Cones", QColor("#008080"));

        ClearAll();
        DrawAxes(10.0f);
        DrawCones();
    }

    void TFormTest::onDrawSpheres()
    {
        PRINT("Draw Spheres", QColor("#4B0082"));

        ClearAll();
        DrawAxes(10.0f);
        DrawSpheres();
    }

    void TFormTest::onClearAll()
    {
        ClearAll();
    }

    void TFormTest::ClearAll()
    {
        assert(g_p3DViewer);
        g_p3DViewer->ClearAll();
    }

    void TFormTest::DrawCones()
    {
        assert(g_p3DViewer);
        assert(g_pFormInfo);


        int nCount = 10;
        float Range = 10.0f;
        float ConeSize = 1.0f;
        SoSeparator* pGroup = new SoSeparator;

        TUtils::TVecSbVec3f Pts;
        TUtils::TVecSbRots Rots;
        SbBox3f Bounds(SbVec3f(0,0,0), SbVec3f(Range, Range, Range));

        TUtils::RandomSbVec3f(Bounds, nCount, Pts);
        TUtils::RandomSbRots(nCount, Rots);

        for (int i = 0; i < nCount; i++)
        {
            SoSeparator* pItem = new SoSeparator;
            SoTransform* pXf = new SoTransform;
            SoMaterial* pMat = new SoMaterial;
            SoCone* pCone= new SoCone;

            // Posizioni tra -5.0 e +5.0 (lato cubo = 10)
            //pTrans->translation.setValue(-5.0f + (rand() / (RAND_MAX / 10.0f)),
            //    -5.0f + (rand() / (RAND_MAX / 10.0f)),
            //    -5.0f + (rand() / (RAND_MAX / 10.0f)));
            pXf->rotation = Rots[i];
            pXf->translation = Pts[i];
            //pXf->scaleFactor = SbVec3f(0.25, 0.25, 0.25) + TUtils::RandomSbVec3f(ConeSize);
            pXf->scaleFactor = SbVec3f(0.25, 0.25, 0.25) + SbVec3f(1.0,1.0,1.0)*TUtils::Random(ConeSize);

            // Colori RGB casuali
            //pMat->diffuseColor.setValue(rand() / (float)RAND_MAX,
            //    rand() / (float)RAND_MAX,
            //    rand() / (float)RAND_MAX);
            pMat->diffuseColor = TUtils::RandomSbColor();

            //float Size = 1.0 * (rand() / (float(RAND_MAX)));
            //pCone->height = 0.5 + Size;
            //pCone->bottomRadius = 0.5 + Size; 

            pItem->addChild(pXf);
            pItem->addChild(pMat);
            pItem->addChild(pCone);
            pGroup->addChild(pItem);
        }

        //TLayer *pLayer = new TLayer("spheres", g_p3DViewer->GetRoot());
        TLayer* pLayer = g_p3DViewer->AddLayer("spheres");
        assert(pLayer);

        pLayer->GetRoot()->addChild(pGroup);
        //pLayer->GetRoot()->addChild(new SoSphere);
        //pLayer->Show(true);
        g_p3DViewer->ViewAll();
    }

    void TFormTest::DrawTheSpheres()
    {
        assert(g_p3DViewer);
        assert(g_pFormInfo);


        int count = 100; // Parametro per il numero di elementi
        SoSeparator* pGroup = new SoSeparator;

        for (int i = 0; i < count; ++i)
        {
            SoSeparator* pItem = new SoSeparator;
            SoTransform* pTrans = new SoTransform;
            SoMaterial* pMat = new SoMaterial;
            SoSphere* pSphere = new SoSphere;

            // Posizioni tra -5.0 e +5.0 (lato cubo = 10)
            pTrans->translation.setValue(-5.0f + (rand() / (RAND_MAX / 10.0f)),
                -5.0f + (rand() / (RAND_MAX / 10.0f)),
                -5.0f + (rand() / (RAND_MAX / 10.0f)));

            // Colori RGB casuali
            pMat->diffuseColor.setValue(rand() / (float)RAND_MAX,
                rand() / (float)RAND_MAX,
                rand() / (float)RAND_MAX);

            pSphere->radius = 0.5f;

            pItem->addChild(pTrans);
            pItem->addChild(pMat);
            pItem->addChild(pSphere);
            pGroup->addChild(pItem);
        }

        //TLayer *pLayer = new TLayer("spheres", g_p3DViewer->GetRoot());
        TLayer* pLayer = g_p3DViewer->AddLayer("spheres");
        assert(pLayer);

        pLayer->GetRoot()->addChild(pGroup);
        //pLayer->GetRoot()->addChild(new SoSphere);
        //pLayer->Show(true);
        g_p3DViewer->ViewAll();
    }



    void TFormTest::onDrawJson()
    {
        PRINT("Standard JSON Sample", Qt::blue);

        // Esempio di JSON standard (immagina sia una risposta API o un file di config)
        std::string json_string = R"({
            "status": "success",
            "devices": [
                {
                    "id": 101,
                    "model": "Sensor-Alpha",
                    "active": true,
                    "readings": [22.5, 23.1, 22.8],
                    "info": { "location": "Server Room", "rack": 4 }
                },
                {
                    "id": 102,
                    "model": "Sensor-Beta",
                    "active": false,
                    "readings": [],
                    "info": { "location": "Warehouse", "rack": 12 }
                }
            ]
        })";

        std::stringstream ss;
        CLEAR();
        
        try {
            // Parsing della stringa con nlohmann/json
            json data = json::parse(json_string);

            // Controllo macro-stato
            if (data.contains("status") && data["status"] == "success") {

                // Ciclo sicuro sull'array di oggetti "devices"
                for (const auto& device : data["devices"]) {

                    // Estrazione sicura di tipi base (int, string, bool)
                    int id = device["id"];
                    std::string model = device["model"];
                    bool is_active = device["active"];

                    // Reset dello stream ed estrazione dati principali
                    ss.str(""); ss.clear();
                    ss << "Dispositivo [" << id << "]: " << model
                        << " | Stato: " << (is_active ? "ATTIVO" : "INATTIVO") << "\n";
                    PRINT(ss, is_active ? Qt::darkGreen : Qt::darkRed);

                    // Lettura di un sotto-oggetto annidato ("info")
                    std::string loc = device["info"]["location"];
                    int rack = device["info"]["rack"];

                    ss.str(""); ss.clear();
                    ss << " -> Posizione: " << loc << " (Rack: " << rack << ")\n";
                    PRINT(ss);

                    // Lettura di un array nativo convertito in std::vector
                    std::vector<double> readings = device["readings"];

                    if (!readings.empty()) {
                        ss.str(""); ss.clear();
                        ss << " -> Ultime letture: ";
                        for (double val : readings) {
                            ss << val << " ";
                        }
                        ss << "\n\n";
                        PRINT(ss);
                    }
                    else {
                        ss.str(""); ss.clear();
                        ss << " -> Nessuna lettura disponibile\n\n";
                        PRINT(ss, Qt::gray);
                    }
                }
            }
        }
        catch (const json::parse_error& e)
        {
            ss.str(""); ss.clear();
            ss << "Errore di parsing JSON: " << e.what() << "\n";
            PRINT(ss, Qt::red);
        }
        catch (const json::type_error& e)
        {
            ss.str(""); ss.clear();
            ss << "Errore di tipo JSON (chiave errata o cast fallito): " << e.what() << "\n";
        
            PRINT(ss, Qt::red);
        }

    }

    void TFormTest::onDrawGeoJson()
    {
        //GeoJson();
        GeoJsonCoin3D();
    }

    void TFormTest::DrawAxes(float Length)
    {
        assert(g_p3DViewer);

        TLayer *pLayer = g_p3DViewer->AddLayer("axes");
        assert(pLayer);

        SoSeparator* pRoot = pLayer->GetRoot();
        assert(pRoot);

        TAxes *pAxes = new TAxes(pRoot, Length);
        assert(pAxes);
        pAxes->SetPos(SbVec3f(0,0,0));
        pAxes->SetThickness(8);
        pAxes->Show(true);
    }

    void TFormTest::onLoadDem()
    {
        DrawAxes(10000.0);

        g_p3DViewer->SetFogFalloffDistance(3500.0);

        //SbColor Color(0.5333, 0.6588, 0.6980); // OSM Pale Teal
        //SbColor Color(1.0, 1.0, 1.0);
        SbColor Color(0.68f, 0.78f, 0.88f);
        //g_p3DViewer->SetBackgroundColor( SbColor(1.0, 1.0,1.0));
        g_p3DViewer->SetBackgroundColor(Color);

        //LoadDemFromGLB();
        LoadDemFromSRTM();
    }

    void TFormTest::LoadDemFromSRTM()
    {
        PRINT("[MaaS] Avvio caricamento diretto da SRTM ...");

        TLayer* pLayer = g_p3DViewer->AddLayer("dem");
        assert(pLayer);

        SoSeparator* pLayerRoot = new SoSeparator;

        // 1. Diciamo a Coin3D di calcolare esplicitamente le luci e i chiaroscuri (Modello Phong)
        SoLightModel* pLightModel = new SoLightModel;
        //pLightModel->model.setValue(SoLightModel::PHONG);
        pLightModel->model.setValue(SoLightModel::BASE_COLOR);
        pLayerRoot->addChild(pLightModel);
        pLightModel->setOverride(true);

        //// 2. Luce Ambientale Globale: Spara luce uniforme a 360° per evitare lo schermo nero nelle inclinazioni
        //SoEnvironment* pEnv = new SoEnvironment;
        //pEnv->ambientIntensity.setValue(1.0f);         // Alza a 0.7f o 0.8f se vuoi lo sfondo ancora più luminoso
        //pEnv->ambientColor.setValue(1.0f, 1.0f, 1.0f); // Bianco puro
        //pLayerRoot->addChild(pEnv);
        //pEnv->setOverride(true);


        //// 3. Luce Direzionale: Mantiene la tridimensionalità delle colline
        //SoDirectionalLight* pDirLight = new SoDirectionalLight;
        ////pDirLight->direction.setValue(0.0f, -1.0f, -0.2f); // Dall'alto verso il basso
        //pDirLight->direction.setValue(0.0f, 1.0f, -1.0f); // Dall'alto verso il basso
        //pDirLight->intensity.setValue(0.5f);
        //pDirLight->setOverride(true);
        //pLayerRoot->addChild(pDirLight);

        // =============================================================================
        // CARICAMENTO TERRENO AUTOSUFFICIENTE NATIVO
        // =============================================================================
        TDem* pDem = new TDem();

        //QString glbPath = "D:\\TESI\\DATASETS\\SRTM\\Bari.glb";
        //SoSeparator* pTerrainNode = pDem->GenerateTerrainFromGlb(glbPath);

        const QString strPath = "D:\\TESI\\DATASETS\\SRTM\\Bari.json";

        float ZEmphasys = 0.1f;
        TDemMetadata DemMeta;
        SoSeparator* pTerrainNode = pDem->LoadFromFile(strPath, ZEmphasys, &DemMeta);

        if (pTerrainNode) {
            pLayerRoot->addChild(pTerrainNode);
            pLayer->GetRoot()->addChild(pLayerRoot);
            //g_p3DViewer->ViewAll();
            PRINT("[MaaS] Successo! Terreno illuminato uniformemente via SoEnvironment.");
        }
        else {
            PRINT("[MaaS] [ERRORE] Il motore GenerateTerrainFromGlb ha restituito nullptr!");
            pLayerRoot->unref();
        }
    }

    void TFormTest::LoadDemFromGLB()
    {
        PRINT("[MaaS] Avvio caricamento diretto .glb con setup luci nativo...");

        TLayer* pLayer = g_p3DViewer->AddLayer("dem");
        assert(pLayer);

        SoSeparator* pLayerRoot = new SoSeparator;

        // 1. Diciamo a Coin3D di calcolare esplicitamente le luci e i chiaroscuri (Modello Phong)
        SoLightModel* pLightModel = new SoLightModel;
        //pLightModel->model.setValue(SoLightModel::PHONG);
        pLightModel->model.setValue(SoLightModel::BASE_COLOR);
        pLayerRoot->addChild(pLightModel);

        // 2. Luce Ambientale Globale: Spara luce uniforme a 360° per evitare lo schermo nero nelle inclinazioni
        SoEnvironment* pEnv = new SoEnvironment;
        pEnv->ambientIntensity.setValue(1.0f);         // Alza a 0.7f o 0.8f se vuoi lo sfondo ancora più luminoso
        pEnv->ambientColor.setValue(1.0f, 1.0f, 1.0f); // Bianco puro
        pLayerRoot->addChild(pEnv);
        pEnv->setOverride(true);


        // 3. Luce Direzionale: Mantiene la tridimensionalità delle colline
        SoDirectionalLight* pDirLight = new SoDirectionalLight;
        //pDirLight->direction.setValue(0.0f, -1.0f, -0.2f); // Dall'alto verso il basso
        pDirLight->direction.setValue(0.0f, 1.0f, -1.0f); // Dall'alto verso il basso
        pDirLight->intensity.setValue(0.5f);
        pDirLight->setOverride(true);
        pLayerRoot->addChild(pDirLight);

        // =============================================================================
        // CARICAMENTO TERRENO AUTOSUFFICIENTE NATIVO
        // =============================================================================
        TDem* pDem = new TDem();

        //QString glbPath = "D:\\TESI\\DATASETS\\SRTM\\Bari.glb";
        //SoSeparator* pTerrainNode = pDem->GenerateTerrainFromGlb(glbPath);

        const QString strPath = "D:\\TESI\\DATASETS\\SRTM\\Bari.json";
        SoSeparator* pTerrainNode = pDem->LoadFromFile(strPath);

        if (pTerrainNode) {
            pLayerRoot->addChild(pTerrainNode);
            pLayer->GetRoot()->addChild(pLayerRoot);
            g_p3DViewer->ViewAll();
            PRINT("[MaaS] Successo! Terreno illuminato uniformemente via SoEnvironment.");
        }
        else {
            PRINT("[MaaS] [ERRORE] Il motore GenerateTerrainFromGlb ha restituito nullptr!");
            pLayerRoot->unref();
        }

    }


    void TFormTest::GeoJson()
    {
        PRINT("GeoJSON Sample", Qt::blue);

        // Esempio di file GeoJSON (immagina sia caricato da un file .geojson)
        std::string geojson_string = R"({
            "type": "FeatureCollection",
            "features": [
                {
                    "type": "Feature",
                    "geometry": {
                        "type": "Point",
                        "coordinates": [12.4964, 41.9028]
                    },
                    "properties": { "name": "Colosseo", "city": "Roma" }
                },
                {
                    "type": "Feature",
                    "geometry": {
                        "type": "Point",
                        "coordinates": [9.1900, 45.4642]
                    },
                    "properties": { "name": "Duomo", "city": "Milano" }
                }
            ]
        })";


        std::stringstream ss;
        CLEAR();

        try {
            // Parsing della stringa (puoi usare anche un std::ifstream da file)
            json data = json::parse(geojson_string);

            // Verifica che sia effettivamente una FeatureCollection
            if (data.contains("type") && data["type"] == "FeatureCollection") {

                // Ciclo sicuro sulle features sfruttando i container di C++
                for (const auto& feature : data["features"]) {

                    // Estraiamo il tipo di geometria e le proprietà
                    std::string geom_type = feature["geometry"]["type"];
                    std::string name = feature["properties"]["name"];

                    ss << "Elemento: " << name << " | Tipo Geometria: " << geom_type << "\n";
                    PRINT(ss);

                    // Se è un punto, leggiamo longitudine e latitudine
                    if (geom_type == "Point") {
                        // In nlohmann/json le array si convertono direttamente in std::vector
                        std::vector<double> coords = feature["geometry"]["coordinates"];

                        // GeoJSON usa sempre lo standard: [Longitudine, Latitudine]
                        double lon = coords[0];
                        double lat = coords[1];

                        ss.clear();
                        ss << " -> Coordinate: Lon " << lon << ", Lat " << lat << "\n\n";
                        PRINT(ss);
                    }
                }
            }
        }
        catch (const json::parse_error& e)
        {
            ss.clear();
            ss << "Errore di parsing JSON: " << e.what() << "\n";
            PRINT(ss);
        }
        catch (const json::type_error& e)
        {
            ss.clear();
            ss << "Errore nei tipi di dati (es. chiave mancante o cast errato): " << e.what() << "\n";
            PRINT(ss);
        }
    }


    //std::string TFormTest::BuildGeoJson(int numLinePoints, int numPolySides)
    //{
    //    (void)numPolySides;
    //
    //    nlohmann::json lineCoordinates = json::array();
    //
    //    double x = 0.0;
    //    double y = 0.0;
    //    double z = 0.0;
    //
    //    for (int i = 0; i < numLinePoints; ++i) {
    //        // Angolo per curve e controcurve repentine in pianta
    //        double angle = i * 0.5;
    //
    //        // Sviluppo planimetrico metrico
    //        double radius = 15.0 + (i * 1.5);
    //
    //        // Curve arzigogolate su X e Y (orizzontali)
    //        double localX = x + (cos(angle) * radius) + (sin(i * 0.8) * 12.0);
    //        double localY = y + (sin(angle) * radius) + (cos(i * 0.6) * 12.0);
    //
    //        // Quota Z realistica: una leggera e costante pendenza stradale (es. +0.5 metri a nodo)
    //        // con un micro-dosso naturale quasi impercettibile
    //        double localZ = z + (i * 0.5) + (sin(i * 0.2) * 0.5);
    //
    //        lineCoordinates.push_back({ localX, localY, localZ });
    //    }
    //
    //    nlohmann::json geojsonFeature = {
    //        { "type", "Feature" },
    //        { "geometry",{
    //            { "type", "LineString" },
    //            { "coordinates", lineCoordinates }
    //        } },
    //        { "properties",{
    //            { "toponimo", "Tracciato Planimetrico Regolare" }
    //        } }
    //    };
    //
    //    return geojsonFeature.dump();
    //}
    //
    //
    //
    //void TFormTest::GeoJsonCoin3D()
    //{
    //    PRINT("GeoJson Coin3D");
    //
    //    // Struttura dati Core C++ (indipendente sia da Qt che da OpenInventor)
    //    struct Percorso3D {
    //        std::string nomeStrada;
    //        std::vector<SbVec3f> vertici; // Pronto per Coin3D
    //    };
    //
    //    TLayer* pLayer = g_p3DViewer->AddLayer("route");
    //    assert(pLayer);
    //
    //
    //    // Tipico output di una query PostGIS con ST_AsGeoJSON e attributi associati
    //    //std::string postgis_output = R"({
    //    //    "type": "Feature",
    //    //    "geometry": {
    //    //        "type": "LineString",
    //    //        "coordinates": [
    //    //            [12.4964, 41.9028, 20.5],
    //    //            [12.4975, 41.9035, 21.0],
    //    //            [12.4990, 41.9042, 22.3]
    //    //        ]
    //    //    },
    //    //    "properties": {
    //    //        "toponimo": "Via dei Fori Imperiali"
    //    //    }
    //    //})";
    //
    //    std::string postgis_output = BuildGeoJson(10, 10);
    //
    //
    //    std::stringstream ss;
    //    CLEAR();
    //
    //
    //    try {
    //        json feature = json::parse(postgis_output);
    //
    //        if (feature["geometry"]["type"] == "LineString") {
    //            Percorso3D strada;
    //            strada.nomeStrada = feature["properties"].value("toponimo", "Sconosciuto");
    //
    //            // Estraiamo la matrice di coordinate dal JSON
    //            auto coords_json = feature["geometry"]["coordinates"];
    //
    //            // Riserviamo lo spazio nel vettore STL per evitare riallocazioni (ottimizzazione x64)
    //            strada.vertici.reserve(coords_json.size());
    //
    //            for (const auto& pt : coords_json) {
    //                // PostGIS può sputare fuori 2D (X, Y) o 3D (X, Y, Z)
    //                float x = pt[0].get<float>();
    //                float y = pt[1].get<float>();
    //                float z = (pt.size() > 2) ? pt[2].get<float>() : 0.0f; // Default a 0 se 2D
    //
    //                // Nota: Se i dati sono in coordinate geografiche (WGS84 lat/lon), 
    //                // qui dovrai applicare una proiezione (es. UTM) prima di passarli a Coin3D,
    //                // altrimenti la scena 3D sarà deformata o microscopica.
    //                strada.vertici.push_back(SbVec3f{ x, y, z });
    //            }
    //
    //            //// --- QUI PASSI I DATI A COIN3D ---
    //            //SoSeparator* pRoot = pLayer->GetRoot();
    //            //assert(pRoot);
    //
    //            // SoVertexProperty* myVertices = new SoVertexProperty();
    //            // myVertices->vertex.setValues(0, strada.vertici.size(), strada.vertici.data());
    //            // SoLineSet* myLine = new SoLineSet();
    //            // myLine->numVertices.setValue(strada.vertici.size());
    //            //pRoot->addChild(myVertices);
    //            //pRoot->addChild(myLine);
    //
    //            //ss.clear();
    //            //ss << "Parsing completato per: " << strada.nomeStrada << "\n";
    //            //ss << "Numero di vertici pronti per Coin3D: " << strada.vertici.size() << "\n";
    //            //PRINT(ss);
    //
    //           // --- QUI PASSI I DATI A COIN3D (CORRETTO) ---
    //            SoSeparator* pRoot = pLayer->GetRoot();
    //            assert(pRoot);
    //
    //            // 1. Creazione del contenitore delle proprietà dei vertici
    //            SoVertexProperty* myVertices = new SoVertexProperty();
    //            myVertices->vertex.setValues(0, strada.vertici.size(), strada.vertici.data());
    //
    //            // 2. Creazione del LineSet e collegamento DIRETTO con le proprietà dei vertici
    //            SoLineSet* myLine = new SoLineSet();
    //            myLine->vertexProperty.setValue(myVertices); // <-- COLLEGAMENTO MANCANTE RISOLTO
    //            myLine->numVertices.setValue(strada.vertici.size());
    //
    //            // 3. Aggiungiamo alla scena solo il nodo linea (che ora ingloba internamente i suoi vertici)
    //            pRoot->addChild(myLine);
    //
    //        }
    //
    //        g_p3DViewer->ViewAll();
    //    }
    //    catch (const std::exception& e)
    //    {
    //        ss.clear();
    //        ss << "Errore: " << e.what() << "\n";
    //        PRINT(ss);
    //    }
    //}




    std::string TFormTest::BuildGeoJson(int numLinePoints, int numPolySides)
    {
        (void)numPolySides;

        // Struttura radice standard per una collezione di elementi geografici
        nlohmann::json geojsonDoc = {
            { "type", "FeatureCollection" },
            { "features", nlohmann::json::array() }
        };

        // Generiamo 3 strade distinte per popolare la scena
        const int totalRoutes = 3;
        for (int routeIdx = 0; routeIdx < totalRoutes; ++routeIdx) {
            nlohmann::json lineCoordinates = nlohmann::json::array();

            // Disallineamento spaziale iniziale per separare i tracciati nella scena 3D
            double offsetX = routeIdx * 80.0;
            double offsetY = routeIdx * -50.0;
            double startZ = routeIdx * 10.0;

            for (int i = 0; i < numLinePoints; ++i) {
                double angle = i * 0.5;
                double radius = 15.0 + (i * 1.8);

                double localX = offsetX + (cos(angle) * radius) + (sin(i * 0.8) * 12.0);
                double localY = offsetY + (sin(angle) * radius) + (cos(i * 0.6) * 12.0);
                double localZ = startZ + (i * 0.6) + (sin(i * 0.2) * 0.5);

                lineCoordinates.push_back({ localX, localY, localZ });
            }

            std::string roadName = "Tracciato Autostradale A" + std::to_string(routeIdx + 1);

            // Aggiungiamo la Feature geometrica della linea
            nlohmann::json lineFeature = {
                { "type", "Feature" },
                { "geometry",{
                    { "type", "LineString" },
                    { "coordinates", lineCoordinates }
                } },
                { "properties",{
                    { "toponimo", roadName },
                    { "tipo", "autostrada" }
                } }
            };
            geojsonDoc["features"].push_back(lineFeature);

            // Generiamo una Feature di tipo Point in corrispondenza del primo vertice (Inizio)
            auto firstPt = lineCoordinates.front();
            nlohmann::json startMarkerFeature = {
                { "type", "Feature" },
                { "geometry",{
                    { "type", "Point" },
                    { "coordinates",{ firstPt[0], firstPt[1], firstPt[2] + 4.0 } } // Sollevato di 4 metri per l'etichetta
                } },
                { "properties",{
                    { "toponimo", "START " + roadName },
                    { "tipo", "marker" }
                } }
            };
            geojsonDoc["features"].push_back(startMarkerFeature);
        }

        return geojsonDoc.dump();
    }

    void TFormTest::GeoJsonCoin3D()
    {
        PRINT("Elaborazione e rendering FeatureCollection GeoJSON");

        struct LocalFeatureData {
            std::string label;
            std::string geomType;
            std::vector<SbVec3f> nodes;
        };

        TLayer* pLayer = g_p3DViewer->AddLayer("geojson_scene");
        assert(pLayer);

        SoSeparator* pRoot = pLayer->GetRoot();
        assert(pRoot);
        pRoot->removeAllChildren(); // Pulizia preventiva della scena

        std::string postgis_output = BuildGeoJson(100, 3);
        std::stringstream ss;
        CLEAR();

        try {
            nlohmann::json root = nlohmann::json::parse(postgis_output);

            if (!root.contains("features") || !root["features"].is_array()) {
                throw std::runtime_error("Il GeoJSON non contiene un array di feature valido.");
            }

            // Iterazione guidata su tutti gli elementi della FeatureCollection
            for (const auto& feature : root["features"]) {
                LocalFeatureData item;
                item.geomType = feature["geometry"]["type"];
                item.label = feature["properties"].value("toponimo", "Nessun nome");

                auto coords_json = feature["geometry"]["coordinates"];

                if (item.geomType == "LineString") {
                    item.nodes.reserve(coords_json.size());
                    for (const auto& pt : coords_json) {
                        float x = pt[0].get<float>();
                        float y = pt[1].get<float>();
                        float z = (pt.size() > 2) ? pt[2].get<float>() : 0.0f;
                        item.nodes.push_back(SbVec3f{ x, y, z });
                    }

                    // Generazione dei nodi Coin3D per la stringa di linee
                    SoSeparator* pLineSep = new SoSeparator();

                    SoVertexProperty* pVertices = new SoVertexProperty();
                    pVertices->vertex.setValues(0, item.nodes.size(), item.nodes.data());

                    SoLineSet* pLineSet = new SoLineSet();
                    pLineSet->vertexProperty.setValue(pVertices);
                    pLineSet->numVertices.setValue(item.nodes.size());

                    pLineSep->addChild(pLineSet);
                    pRoot->addChild(pLineSep);

                    ss.str(""); ss.clear();
                    ss << "Renderizzato tracciato: " << item.label << " (" << item.nodes.size() << " vertici)\n";
                    PRINT(ss, Qt::blue);

                }
                else if (item.geomType == "Point") {
                    float x = coords_json[0].get<float>();
                    float y = coords_json[1].get<float>();
                    float z = (coords_json.size() > 2) ? coords_json[2].get<float>() : 0.0f;

                    // Creazione del nodo di posizionamento spaziale
                    SoSeparator* pMarkerSep = new SoSeparator();

                    SoTransform* pTransform = new SoTransform();
                    pTransform->translation.setValue(x, y, z);
                    pMarkerSep->addChild(pTransform);

                    // Il nodo Billboard mantiene gli oggetti figli orientati verso lo schermo
                    SoVRMLBillboard* pBillboard = new SoVRMLBillboard();
                    pBillboard->axisOfRotation.setValue(0, 0, 0); // Rotazione libera su tutti gli assi

                    // Impostiamo il materiale per il testo del marcatore
                    SoMaterial* pTextMaterial = new SoMaterial();
                    pTextMaterial->diffuseColor.setValue(1.0f, 0.0f, 0.0f); // Testo rosso acceso
                    pBillboard->addChild(pTextMaterial);

                    // Definizione del testo bidimensionale nella scena 3D
                    SoText2* pTextNode = new SoText2();
                    pTextNode->string.setValue(item.label.c_str());
                    pBillboard->addChild(pTextNode);

                    pMarkerSep->addChild(pBillboard);
                    pRoot->addChild(pMarkerSep);

                    ss.str(""); ss.clear();
                    ss << "Inserito marker cartografico: " << item.label << " alle coordinate [" << x << ", " << y << ", " << z << "]\n";
                    PRINT(ss, Qt::darkGreen);
                }
            }

            g_p3DViewer->ViewAll();
        }
        catch (const std::exception& e) {
            ss.str(""); ss.clear();
            ss << "Errore durante il ciclo di rendering: " << e.what() << "\n";
            PRINT(ss, Qt::red);
        }
    }

    /**
        * Carica un asset terreno texturizzato a partire dal solo file di metadati .json
        * @param jsonMetadataPath Percorso assoluto del file .json (es: D:\TESI\DATASETS\SRTM\N41E016.json)
        * @param texturePath Percorso dell'immagine OSM di Bari (PNG o JPEG)
        * @param demRef Riferimento all'istanza del tuo gestore DEM (TDem)
        * @return SoSeparator* Puntatore al sotto-albero Coin3D contenente la mesh texturizzata
        */
    //SoSeparator* TFormTest::LoadDem(const QString& jsonMetadataPath,const QString& texturePath, TDem& demRef)
    //{
    //    // 1. Verifica l'esistenza del file dei metadati
    //    if (!QFile::exists(jsonMetadataPath)) {
    //        // Sostituisci con il tuo meccanismo di log se preferisci (es: qWarning o PRINT)
    //        return nullptr;
    //    }

    //    // 2. Carica e deserializza i metadati JSON all'interno del modulo DEM
    //    // Questo ripristina istantaneamente l'ActiveMetadata interno (Ancore ed EPSG locali)
    //    demRef.LoadMetadata(jsonMetadataPath);
    //    const TDemMetadata& meta = demRef.GetActiveMetadata();

    //    // 3. Ricostruisci il percorso del file .hgt binario associato.
    //    // Assumiamo che il file .hgt si trovi nella stessa cartella del .json e abbia lo stesso nome base.
    //    QFileInfo fi(jsonMetadataPath);
    //    QString hgtPath = QDir(fi.absolutePath()).filePath(fi.baseName() + ".hgt");

    //    if (!QFile::exists(hgtPath)) {
    //        return nullptr; // File SRTM binario mancante
    //    }

    //    // 4. Invocazione del motore grafico (Generatore Scene Graph hardware)
    //    // Passiamo i parametri geometrici reali ripristinati dal JSON
    //    SoSeparator* pTerrainNode = demRef.GenerateTerrainAsset(
    //        hgtPath,
    //        texturePath,
    //        meta.MinLongitude,
    //        meta.MaxLongitude,
    //        meta.MinLatitude,
    //        meta.MaxLatitude
    //    );

    //    // 5. Restituisce il puntatore al nodo pronto per essere appeso alla radice (o a un TLayer)
    //    return pTerrainNode;
    //}

    void TFormTest::onDrawShapes()
    {
        ClearAll();
        DrawAxes(10.0f);
        
        //DrawShapes();
        //DrawSvgIcons();
       
        DrawSpheres();
        DrawLabels();
    }

    void TFormTest::DrawSvgIcons()
    {
        //std::vector<std::string> strFiles = GetAllSvgFiles("d:/tesi/datasets/svg/sport/");
        //std::vector<std::string> strFileList = GetAllSvgFiles("d:/tesi/datasets/svg/services/");

        std::vector<std::string> strFileList;

        std::vector<std::string> directoryPaths = {
            "d:/tesi/datasets/svg/services/",
            "d:/tesi/datasets/svg/transport/",
            "d:/tesi/datasets/svg/amenity/",
            "d:/tesi/datasets/svg/arrows/",
            "d:/tesi/datasets/svg/shopping/",
            "d:/tesi/datasets/svg/tourist/",
            "d:/tesi/datasets/svg/symbol/",
        };

        for (const std::string& path : directoryPaths)
        {
            std::vector<std::string> folderFiles = TUtils::GetAllSvgFiles(path);
            strFileList.reserve(strFileList.size() + folderFiles.size());
            strFileList.insert(strFileList.end(), folderFiles.begin(), folderFiles.end());
        }

        //PRINT(strFileList);

        //QString ExeDir = QCoreApplication::applicationDirPath();
        //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/cars.png");
        //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/scooters.png");
        //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/bikes.png");

        //int nCount = 10;
        float EdgeSize = 10.0;

        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->AddLayer("icons");
        assert(pLayer);

        SoSeparator* pRoot = pLayer->GetRoot();
        assert(pRoot);


        for (auto strPath : strFileList )
        {
            SbVec3f Pos = (SbVec3f(EdgeSize * rand() / float(RAND_MAX),
                EdgeSize * rand() / float(RAND_MAX), EdgeSize * rand() / float(RAND_MAX)));

            SbColor Color = SbColor(0.5 + 0.5 * rand() / float(RAND_MAX),
                0.5 + 0.5 * rand() / float(RAND_MAX),
                0.5 + 0.5 * rand() / float(RAND_MAX));

            TMarker* pMarker = new TMarker(pRoot, Pos);
            assert(pMarker);

            //pMarker->LoadTextureFromSvgFile(QString(strPath.c_str()));
            //pMarker->LoadTextureFromSvgFile(QString(strPath.c_str()), Qt::blue);
            pMarker->LoadTextureFromSvgFile(QString(strPath.c_str()), TUtils::RandomQtColor());

            pMarker->Show(true);
        }

        g_p3DViewer->ViewAll();
    }

    void TFormTest::DrawShapes()
    {
        //::MessageBox(0, "draw shapes", "info", MB_OK | MB_TOPMOST);

        assert(g_p3DViewer);

        TLayer *pLayer = g_p3DViewer->AddLayer("shapes");
        assert(pLayer);

        SoSeparator *pRoot = pLayer->GetRoot();
        assert(pRoot);

        srand(::GetCurrentTime());


        {
            float Len = 10.0;

            TAxes *pAxes = new TAxes(pRoot, Len);
            assert(pAxes);

            pAxes->SetThickness(8);
            pAxes->Show(true);
        }

                                                // draw random spheres
        {
            int nCount = 10;
            float EdgeSize = 10.0;
            srand(::GetCurrentTime());

            for(int i=0; i<nCount; i++)
            {
                TSphere *pSphere = new TSphere(pRoot, 0.1 + 0.9*rand()/float(RAND_MAX));
                assert(pSphere);

                pSphere->SetPos(SbVec3f(EdgeSize*rand()/float(RAND_MAX),
                    EdgeSize*rand()/float(RAND_MAX), EdgeSize*rand()/float(RAND_MAX)));

                pSphere->SetColor(SbColor(0.5 + 0.5*rand()/float(RAND_MAX),
                    0.5 + 0.5*rand() / float(RAND_MAX),
                    0.5 + 0.5*rand() / float(RAND_MAX) ));


                pSphere->GetDrawStyle()->style.setValue((rand() % 2) != 0  ? SoDrawStyle::LINES : SoDrawStyle::FILLED);

                pSphere->Show(true);
            }
        }

                                            // draw random lines
        {
            int nCount = 10;
            float MinLen = 0.1f;

            for(int i=0; i<nCount; i++)
            {
                SbVec3f StartPos(MinLen + 10*rand()/float(RAND_MAX),
                    MinLen + 10.0 * rand() / float(RAND_MAX),
                    MinLen + 10.0 * rand() / float(RAND_MAX) );

                SbVec3f EndPos(MinLen + 10 * rand() / float(RAND_MAX),
                    MinLen + 10.0 * rand() / float(RAND_MAX),
                    MinLen + 10.0 * rand() / float(RAND_MAX));


                TLine *pLine = new TLine(pRoot, StartPos, EndPos);
                assert(pLine);

                pLine->SetColor(SbColor(0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX)));

                pLine->SetThickness(10.0*rand()/float(RAND_MAX));
                //pLine->GetDrawStyle()->lineWidth.setValue(10.0*rand()/float(RAND_MAX));

                pLine->Show(true);
            }
        }

                                                    // draw an helix
        {
            int nCount = 100;
            double TMin = -4.0*M_PI;
            double TMax = -TMin;
            double X, Y, Z, T;
            double DT = (TMax-TMin) / nCount;
            double XSize = 1.0 + 3.0*rand()/float(RAND_MAX);
            double YSize = 1.0 + 6.0 * rand() / float(RAND_MAX);

            TVecPts Pts;

            for(int i=0; i < nCount; i++)
            {
                double t = i*DT;

                X = XSize*cos(t);
                Y = YSize*sin(t);
                Z = 0.5*t;

                Pts.push_back(SbVec3f(X, Y, Z));
            }

            TPolyline *pPline = new TPolyline(pRoot, Pts);
            assert(pPline);

            //pPline->GetMaterial()->diffuseColor = SbColor(1,0,0);
            pPline->SetColor(SbColor(0.5 + 0.5 * rand() / float(RAND_MAX),
                0.5 + 0.5 * rand() / float(RAND_MAX),
                0.5 + 0.5 * rand() / float(RAND_MAX)));


            pPline->GetDrawStyle()->lineWidth = 4.0;
            pPline->Show(true);
        }

                                            // draw markers
        {
            QString ExeDir = QCoreApplication::applicationDirPath();
            QString GlyphPath = QDir::cleanPath(ExeDir + "/media/cars.png");
            //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/scooters.png");
            //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/bikes.png");

            int nCount = 10;
            float EdgeSize = 10.0;

            for (int i = 0; i < nCount; i++)
            {
                SbVec3f Pos = (SbVec3f(EdgeSize * rand() / float(RAND_MAX),
                    EdgeSize * rand() / float(RAND_MAX), EdgeSize * rand() / float(RAND_MAX)));

                SbColor Color  = SbColor(0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX));

                TMarker* pMarker = new TMarker(pRoot, Pos, GlyphPath);
                assert(pMarker);


                pMarker->Show(true);
            }
        }
                                            // draw pinned markers
        {
            QString ExeDir = QCoreApplication::applicationDirPath();
            //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/cars.png");
            //QString GlyphPath = QDir::cleanPath(ExeDir + "/media/scooters.png");
            QString GlyphPath = QDir::cleanPath(ExeDir + "/media/bikes.png");

            int nCount = 10;
            float EdgeSize = 10.0;

            for (int i = 0; i < nCount; i++)
            {
                SbVec3f Pos = (SbVec3f(EdgeSize * rand() / float(RAND_MAX),
                    EdgeSize * rand() / float(RAND_MAX), EdgeSize * rand() / float(RAND_MAX)));

                SbColor Color = SbColor(0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX),
                    0.5 + 0.5 * rand() / float(RAND_MAX));

                float Offset = 5.0 + 5.0*rand()/float(RAND_MAX);
                TPinnedMarker* pMarker = new TPinnedMarker(pRoot, Pos, Offset, GlyphPath);
                assert(pMarker);

                pMarker->GetMast()->SetColor(SbColor(1.0, 0, 0));
                pMarker->GetMast()->GetDrawStyle()->lineWidth.setValue(4.0);

                pMarker->LoadTextureFromFile(GlyphPath);

                pMarker->Show(true);
            }
        }

        g_p3DViewer->ViewAll();
    }

    void TFormTest::DrawSpheres()
    {
        assert(g_p3DViewer);

        srand(::GetCurrentTime());

        TLayer *pLayer = g_p3DViewer->AddLayer("spheres");
        SoSeparator* pRoot = pLayer->GetRoot();

        int nCount = 10;
        float Range = 10.0f;
        float Radius = 1.0;
        SbBox3f Bounds(SbVec3f(0,0,0), SbVec3f(Range, Range, Range));

        TUtils::TVecSbVec3f Pts;
        TUtils::RandomSbVec3f(Bounds, nCount, Pts);

        for(int i=0; i<nCount; i++)
        {
            TSphere *pSphere = new TSphere(pRoot, 0.25 + TUtils::Random(Radius));
            //pSphere->SetPos(TUtils::RandomSbVec3f(Range));
            pSphere->SetPos(Pts[i]);
            pSphere->SetColor(TUtils::RandomSbColor());
            pSphere->Show(true);
        }

        g_p3DViewer->ViewAll();
    }


    void TFormTest::onDrawLabels()
    {
        PRINT("Draw Labels", QColor("#5BB082"));

        ClearAll();
        DrawAxes(10.0f);
        DrawLabels();
    }

    void TFormTest::onDrawMarkers()
    {
        PRINT("Draw Markers", QColor("#FB0F82"));

        ClearAll();
        DrawAxes(10.0f);
        DrawMarkers();
    }

    void TFormTest::onDrawPinnedMarkers()
    {
        PRINT("Draw Pinned Markers", QColor("#FFAABB"));

        ClearAll();
        DrawAxes(10.0f);
        DrawMarkers();
    }

    void TFormTest::DrawLabels()
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->AddLayer("shapes");
        SoSeparator* pRoot = pLayer->GetRoot();

        //int nCount = 10;
        //float Range = 10.0;

        //for (int i = 0; i < nCount; i++)
        //{
        //    TLabel* pLabel = new TLabel(pRoot,
        //        TUtils::RandomSbVec3f(Range), QString::asprintf("Label%02d", i));
        //    pLabel->Show(true);
        //}

        bool bFixedSize = true;
        TLabel* pLabel = new TLabel(pRoot, SbVec3f(10.0, 0, 0), "Label on X");
        pLabel->Show(true);
        pLabel->SetFontName("agrave");
        pLabel->SetFixedScreenSize(bFixedSize);

        pLabel = new TLabel(pRoot, SbVec3f(0, 10.0, 0), "Label on Y");
        pLabel->Show(true);
        pLabel->SetFontName("asimovian");
        pLabel->SetFixedScreenSize(bFixedSize);

        pLabel = new TLabel(pRoot, SbVec3f(0, 0, 10.0), "Label on Z");
        pLabel->Show(true);
        pLabel->SetFontName("sharetech");
        pLabel->SetFontSize(2.0f);
        pLabel->SetFixedScreenSize(bFixedSize);

        g_p3DViewer->ViewAll();
    }

    void TFormTest::DrawMarkers()
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->AddLayer("shapes");
        SoSeparator* pRoot = pLayer->GetRoot();

        int nCount = 10;
        float Range = 10.0;
        float MarkerSize = 100.0f;

        QString strExeDir = QCoreApplication::applicationDirPath();
        QString strGlyphPath = QDir::cleanPath(strExeDir + "/media/location-pin-blue.png");

        for (int i = 0; i < nCount; i++)
        {
            TMarker *pMarker= new TMarker(pRoot, TUtils::RandomSbVec3f(Range), strGlyphPath, MarkerSize);
            pMarker->Show(true);
        }

        {
            TMarker* pMarker = nullptr;
            QString strGlyphPath = QDir::cleanPath(strExeDir + "/media/location-pin-red.png");
            pMarker = new TMarker(pRoot, SbVec3f(5.0, 0, 0), strGlyphPath, MarkerSize);
            pMarker->Show(true);
            pMarker->SetLabel("Red");
            pMarker->ShowLabel(true);

            strGlyphPath = QDir::cleanPath(strExeDir + "/media/location-pin-green.png");
            pMarker = new TMarker(pRoot, SbVec3f(0.0, 5.0, 0), strGlyphPath, MarkerSize);
            pMarker->Show(true);
            pMarker->SetLabel("Green");
            pMarker->ShowLabel(true);

            strGlyphPath = QDir::cleanPath(strExeDir + "/media/location-pin-blue.png");
            pMarker = new TMarker(pRoot, SbVec3f(0, 0, 5.0), strGlyphPath, MarkerSize);
            pMarker->Show(true);
            pMarker->SetLabel("Blue");
            pMarker->ShowLabel(true);
        }


        g_p3DViewer->ViewAll();
    }

    void TFormTest::DrawPinnedMarkers()
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->AddLayer("shapes");
        SoSeparator* pRoot = pLayer->GetRoot();

        int nCount = 10;
        float Range = 10.0;
        float MarkerSize = 100.0f;

        QString strExeDir = QCoreApplication::applicationDirPath();
        QString strGlyphPath = QDir::cleanPath(strExeDir + "/media/location-pin-blue.png");

        for (int i = 0; i < nCount; i++)
        {
            TMarker* pMarker = new TMarker(pRoot, TUtils::RandomSbVec3f(Range), strGlyphPath, MarkerSize);
            pMarker->Show(true);
        }

        g_p3DViewer->ViewAll();
    }
} // namespace maas

