// Copyright (c) 2026 Francesco Settembrini

//#define NOMINMAX
#include <windows.h>

#include <QMessageBox>
#include <QProgressDialog>
#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QComboBox>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoLightModel.h>
#include <Inventor/nodes/SoCamera.h>
#include <Inventor/sensors/SoNodeSensor.h>
#include <Inventor/SbLinear.h>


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
#include <Inventor/SoPath.h>

#include "dem.h" 
#include "shapes.h"
#include "utils.h"
#include "commdefs.h"

#include "TFormInfo.h"
#include "T3DViewer.h"
#include "TDataBanker.h"

#include "ui_TFormMaas.h"
#include "TFormMaas.h"

using json = nlohmann::json;

#define MAAS_DATA_PATH              "data"
#define MAAS_DEM_METADATA_PATH      "bari.json"

#ifdef _DEPLOY_
    #define MAAS_POSTGIS_CONN_STRING    "Host=localhost;Port=5550;Username=postgres;Password=postgres;Database=maas"
#else
    #define MAAS_POSTGIS_CONN_STRING    "Host=localhost;Port=5432;Username=postgres;Password=postgres;Database=maas"
#endif

#ifndef _DEPLOY_
#define RENTALCARS_URL "http://localhost:8510"
#define RENTALBIKES_URL "http://localhost:8520"
#define RENTALSCOOTERS_URL "http://localhost:8530"
#else
#define RENTALCARS_URL "https://maas-rentalcars.francescosettembrini.it"
#define RENTALBIKES_URL "https://maas-rentalbikes.francescosettembrini.it"
#define RENTALSCOOTERS_URL "https://maas-rentalscooters.francescosettembrini.it"
#endif


#define PIN_LEVEL           75.0f
#define PIN_SIZE            100.0f
//#define PIN_SIZE            50.0f
#define PIN_THICKNESS       4.0f
#define PIN_FONT            "georgia-bold"

#define WAYS_LEVEL          10.0f
#define WAYS_THICKNESS      6.0f
#define BUSLINES_LEVEL      15.0f
#define BUSLINES_THICKNESS  16.0f
#define ROUTES_LEVEL        20.0f
#define ROUTES_THICKNESS    24.0f

#define SEARCH_RADIUS       10000.0f
#define SLERP_STEPS         64


#define MARKER_SIZE         35.0f
#define MAST_THICKNESS      4.0f
#define MAST_OFFSET         70.0f

#define BUS_MARKER_SIZE             MARKER_SIZE
#define BUS_MAST_OFFSET             MAST_OFFSET
#define BUS_MAST_THICKNESS          MAST_THICKNESS
#define BUS_MAST_COLOR              SbColor(0.0, 0.0, 1.0f)
#define BUS_GLYPH_FILE              "bus.png"

#define CAR_MARKER_SIZE             MARKER_SIZE
#define CAR_MAST_OFFSET             MAST_OFFSET
#define CAR_MAST_THICKNESS          MAST_THICKNESS
#define CAR_AVAILABLE_GLYPH_FILE    "car_green.png"
#define CAR_RENTED_GLYPH_FILE       "car_red.png"

#define BIKE_MARKER_SIZE            MARKER_SIZE
#define BIKE_MAST_OFFSET            MAST_OFFSET
#define BIKE_MAST_THICKNESS         MAST_THICKNESS
#define BIKE_AVAILABLE_GLYPH_FILE   "bike_green.png"
#define BIKE_RENTED_GLYPH_FILE      "bike_red.png"

#define SCOOTER_MARKER_SIZE             MARKER_SIZE
#define SCOOTER_MAST_OFFSET             MAST_OFFSET
#define SCOOTER_MAST_THICKNESS          MAST_THICKNESS
#define SCOOTER_AVAILABLE_GLYPH_FILE    "scooter_green.png"
#define SCOOTER_RENTED_GLYPH_FILE       "scooter_red.png"

#define SCENE_BOUNDS SbBox3f(SbVec3f(-6500.0f, -6500.0f, 25.0f), SbVec3f(6500.0f, 6500.0f, 3500.0f))
//#define SCENE_BOUNDS SbBox3f(SbVec3f(-6500.0f, -6500.0f, 100.0f), SbVec3f(6500.0f, 6500.0f, 3500.0f))
//inline const SbBox3f SCENE_BOUNDS{ SbVec3f{ -5000.0f, -5000.0f, 50.0f }, SbVec3f{ 5000.0f, 5000.0f, 3000.0f }};


namespace maas {

TFormMaas *g_pFormMaas = nullptr;


TFormMaas::TFormMaas(QWidget* parent, Qt::WindowFlags flags) : QWidget(parent, flags)
{
    ui = new Ui::TFormMaas;
    ui->setupUi(this);

    m_pStartMarker = m_pEndMarker = nullptr;
    srand(::GetCurrentTime());

    Setup();

    //ui->radioButton_LocalDB->setChecked(true);
    
    ui->checkBox_Endpoints->setChecked(true);
    connect(ui->checkBox_Endpoints, &QCheckBox::toggled, this, &TFormMaas::onToggleEndpoints);

    ui->checkBox_Ways->setChecked(true);
    connect(ui->checkBox_Ways, &QCheckBox::toggled, this, &TFormMaas::onToggleWays);
    
    connect(ui->checkBox_BusLines, &QCheckBox::toggled, this, &TFormMaas::onToggleBusLines);
    connect(ui->checkBox_Labels, &QCheckBox::toggled, this, &TFormMaas::onShowLabels);

    
    connect(ui->checkBox_Bus, &QCheckBox::toggled, this, &TFormMaas::onToggleBus);
    connect(ui->checkBox_Car, &QCheckBox::toggled, this, &TFormMaas::onToggleCars);
    connect(ui->checkBox_Bike, &QCheckBox::toggled, this, &TFormMaas::onToggleBikes);
    connect(ui->checkBox_Scooter, &QCheckBox::toggled, this, &TFormMaas::onToggleScooters);

    connect(ui->pushButton_FindNearestBusStop, &QPushButton::clicked, this, &TFormMaas::onFindNearestBusStop);
    connect(ui->pushButton_Reset, &QPushButton::clicked, this, &TFormMaas::onReset);

    connect(ui->pushButton_FindNearestCar, &QPushButton::clicked, this, &TFormMaas::onFindNearestCar);
    connect(ui->pushButton_FindNearestBike, &QPushButton::clicked, this, &TFormMaas::onFindNearestBike);
    connect(ui->pushButton_FindNearestScooter, &QPushButton::clicked, this, &TFormMaas::onFindNearestScooter);
    connect(ui->pushButton_FindRoute, &QPushButton::clicked, this, &TFormMaas::onFindRoute);

    connect(&maas::TEventBus::instance(), &maas::TEventBus::viewerPicking, this, &TFormMaas::onViewerPickingReceived);
    
    connect(m_pDataBanker, &maas::TDataBanker::verticalServiceResult, this, &TFormMaas::onVerticalServiceResult);

    //connect(m_pDataBanker, &maas::TDataBanker::nearestVehiclesResult, this, &TFormMaas::onNearestVehiclesResult);

    //connect(ui->comboBox_SceneryPresets, QOverload<int>::of(&QComboBox::currentIndexChanged),this, &TFormMaas::onSceneryPresetIndexChanged);
    connect(ui->comboBox_SceneryPresets, QOverload<int>::of(&QComboBox::activated), this, &TFormMaas::onSceneryPresetIndexChanged);

    assert(g_p3DViewer);
    connect(g_p3DViewer, &T3DViewer::renderFinished, this, &TFormMaas::onRenderFinished);


    // Istanziazione del timer watchdog (figlio di TFormMaas, gestito da Qt)
    m_pWatchdogTimer = new QTimer(this);
    m_pWatchdogTimer->setSingleShot(true);

    // Collegamento dello scadere del timer allo slot di timeout
    connect(m_pWatchdogTimer, &QTimer::timeout, this, &TFormMaas::onWatchdogTimeout);

    
    //// 1. AMBRA / ARANCIONE
    //ui->pushButton_FindRoute->setStyleSheet(
    //    "QPushButton {background-color: #F57C00;color: #FFFFFF;font-weight: bold;"
    //    "border-radius: 4px;padding: 6px 12px;border: 1px solid #E65100;}"
    //    "QPushButton:hover { background-color: #FB8C00; }"
    //    "QPushButton:pressed { background-color: #E65100; }"
    //    "QPushButton:disabled { background-color: #BDBDBD; color: #757575; border: 1px solid #9E9E9E; }"
    //);

    //// 2. BLU NAVIGAZIONE
    //ui->pushButton_FindRoute->setStyleSheet(
    //    "QPushButton {background-color: #0078D4;color: #FFFFFF;font-weight: bold;"
    //    "border-radius: 4px;padding: 6px 12px;border: 1px solid #005A9E;}"
    //    "QPushButton:hover { background-color: #106EBE; }"
    //    "QPushButton:pressed { background-color: #005A9E; }"
    //    "QPushButton:disabled { background-color: #BDBDBD; color: #757575; border: 1px solid #9E9E9E; }"
    //);

    //// 3. VERDE SMERALDO
    //ui->pushButton_FindRoute->setStyleSheet(
    //    "QPushButton {background-color: #2E7D32;color: #FFFFFF;font-weight: bold;"
    //    "border-radius: 4px;padding: 6px 12px;border: 1px solid #1B5E20;}"
    //    "QPushButton:hover { background-color: #388E3C; }"
    //    "QPushButton:pressed { background-color: #1B5E20; }"
    //    "QPushButton:disabled { background-color: #BDBDBD; color: #757575; border: 1px solid #9E9E9E; }"
    //);

    // 4. TEAL / PETROLIO (GIS)
    ui->pushButton_FindRoute->setStyleSheet(
        "QPushButton {background-color: #00838F;color: #FFFFFF;font-weight: bold;"
        "border-radius: 4px;padding: 6px 12px;border: 1px solid #006064;}"
        "QPushButton:hover { background-color: #0097A7; }"
        "QPushButton:pressed { background-color: #006064; }"
        "QPushButton:disabled { background-color: #BDBDBD; color: #757575; border: 1px solid #9E9E9E; }"
    );

    // 5. INDACO / VIOLA TECNICO
    //ui->pushButton_FindRoute->setStyleSheet(
    //    "QPushButton {background-color: #3949AB;color: #FFFFFF;font-weight: bold;"
    //    "border-radius: 4px;padding: 6px 12px;border: 1px solid #1A237E;}"
    //    "QPushButton:hover { background-color: #3F51B5; }"
    //    "QPushButton:pressed { background-color: #1A237E; }"
    //    "QPushButton:disabled { background-color: #BDBDBD; color: #757575; border: 1px solid #9E9E9E; }"
    //);

}

void TFormMaas::onWatchdogTimeout()
{
    abortQueryWithError("Timeout di 15 secondi superato: uno o più server non hanno risposto.");
}

void TFormMaas::onRenderFinished()
{
    //if (m_waitDialog) {
    //    QApplication::restoreOverrideCursor();
    //    m_waitDialog->close(); // Chiude e distrugge il dialogo grazie a WA_DeleteOnClose
    //}

    //PRINT("render finito");
    //KillProgressDlg();
    TUtils::CloseWinWait();
}


TFormMaas::~TFormMaas()
{
    delete ui;
}

void TFormMaas::Setup()
{   
    m_pDataBanker = new TDataBanker("MAAS", this);

    if (!m_pDataBanker->connectLocalDb(MAAS_POSTGIS_CONN_STRING)) {
        PRINT("Errore critico: impossibile connettersi al DB locale!");
    }

    BuildLayers();
    BuildScenery();
}

void TFormMaas::BuildScenery()
{
    assert(g_p3DViewer);

    BuildAxes();
    LoadDem();
    LoadWaysNetwork();
    LoadBusLinesNetwork();
    BuildEndpoints();

    g_p3DViewer->GetLayer("dem")->Show(true);
    g_p3DViewer->GetLayer("ways")->Show(true);
    g_p3DViewer->GetLayer("endpoints")->Show(true);
    g_p3DViewer->GetLayer("routes")->Show(true);

    g_p3DViewer->EnableFog(true);
    g_p3DViewer->SetFogFalloffDistance(3500.0);
    g_p3DViewer->SetViewing(false);

    g_p3DViewer->EnableCameraZUp(true);
    g_p3DViewer->SetCameraBounds(SCENE_BOUNDS);
    g_p3DViewer->EnableCameraBounds(true);

 
    BuildViewpoints();
    SetViewpoint("view-01");
    
    BuildSceneryPresets();
    SetCurSceneryPresets(0);
}

void TFormMaas::BuildLayers()
{
    assert(g_p3DViewer);

    const std::vector<std::string> strLayers = {
        "axes", "dem", "endpoints", "ways", "routes", "bus-lines", "bus-stop", "car", "bike", "scooter"
    };

    for(const auto& strLayer : strLayers)
    {
        TLayer* pLayer = g_p3DViewer->AddLayer(strLayer.c_str());
        pLayer->Show(false);
    }
}

void TFormMaas::SetViewpoint(QString strName)
{
    assert(g_p3DViewer);

    for(auto cam : m_CameraPresets)
    {
        if( cam.strName == strName)
        {
            g_p3DViewer->SetCameraInfo(cam);
            break;
        }
    }
}


QString TFormMaas::GetMediaPath()
{
    return QDir::cleanPath(QCoreApplication::applicationDirPath()) + "/media/";
}

void TFormMaas::BuildViewpoints()
{
    {
        TCameraInfo CamInfo;
        CamInfo.strName = "view-01";
        CamInfo.Position = SbVec3f(2167.677, 906.262, 813.633);
        CamInfo.Orientation = SbRotation(0.522, 0.078, 0.080, 0.846);
        CamInfo.FocalDistance = 1975.279;
        CamInfo.HeightAngleOrHeight = 0.785;

        m_CameraPresets.push_back(CamInfo);
    }

    {
        TCameraInfo CamInfo;
        CamInfo.strName = "view-02";
        CamInfo.Position = SbVec3f(2457.787, 1532.654, 1574.995);
        CamInfo.Orientation = SbRotation(0.312, 0.061, 0.226, 0.921);
        CamInfo.FocalDistance = 2645.583;
        CamInfo.HeightAngleOrHeight = 0.785;

        m_CameraPresets.push_back(CamInfo);
    }

    {
        TCameraInfo CamInfo;
        CamInfo.strName = "view-03";
        CamInfo.Position = SbVec3f(1688.940, 1312.002, 694.356);
        CamInfo.Orientation = SbRotation(0.453, -0.012, 0.003, 0.891);
        CamInfo.FocalDistance = 1322.996;
        CamInfo.HeightAngleOrHeight = 0.785;

        m_CameraPresets.push_back(CamInfo);
    }

    {
        TCameraInfo CamInfo;
        CamInfo.strName = "view-10";
        CamInfo.Position = SbVec3f(2921.138, 128.055, 2058.382);
        CamInfo.Orientation = SbRotation(0.359, 0.062, 0.102, 0.926);
        CamInfo.FocalDistance = 4104.063;
        CamInfo.HeightAngleOrHeight = 0.785;

        m_CameraPresets.push_back(CamInfo);
    }
}

void TFormMaas::BuildAxes()
{
    TLayer* pLayer = g_p3DViewer->GetLayer("axes");
    assert(pLayer);
    
    SoSeparator* pRoot = pLayer->GetRoot();
    assert(pRoot);

    TAxes* pAxes = new TAxes(pLayer->GetRoot(), 5000.0);
    assert(pAxes);
    pAxes->Show(true);
    pAxes->SetThickness(4);
}

void TFormMaas::LoadDem()
{
    {
        //PRINT("[MaaS] Caricamento DEM ...");

        TLayer* pLayer = g_p3DViewer->GetLayer("dem");
        assert(pLayer);

        SoSeparator* pLayerRoot = new SoSeparator;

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

        TDem* pDem = new TDem();

        QDir appDir(QCoreApplication::applicationDirPath());
        const QString strPath = appDir.filePath(
            QString("%1/%2").arg(MAAS_DATA_PATH, MAAS_DEM_METADATA_PATH));

        float ZEmphasys = 0.1f;
        TDemMetadata DemMetadata;
        SoSeparator* pTerrainNode = pDem->LoadFromFile(strPath, ZEmphasys, &DemMetadata);
        m_GeoXf.SetFalseOrigin(DemMetadata.LocalOriginEpsgX, DemMetadata.LocalOriginEpsgY);

        if (pTerrainNode)
        {
            pLayerRoot->addChild(pTerrainNode);
            pLayer->GetRoot()->addChild(pLayerRoot);
        }
    }
}

void TFormMaas::LoadWaysNetwork()
{
    assert(g_p3DViewer);
    assert(m_pDataBanker);

    PRINT("Load ways");

    if( m_pDataBanker->CheckConnection() )
    {
        QString strWaysJson = m_pDataBanker->LoadWaysNetwork();

        //PRINT(strWaysJson);
        TLayer *pLayer = g_p3DViewer->GetLayer("ways");
        assert(pLayer);

        //SoSeparator *pRoot = pLayer->GetRoot();
        //assert(pRoot);

        float ZOffset = WAYS_LEVEL;
        float LineThickness = WAYS_THICKNESS;
        double XOffset = 0, YOffset = 0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);
        
        //pRoot->addChild( TUtils::DrawNetworks(strWaysJson.toStdString(), XOffset, YOffset, ZOffset) );
        TUtils::DrawNetworks(pLayer, strWaysJson.toStdString(),
            XOffset, YOffset, ZOffset, LineThickness);
    }
    else
    {
        PRINT("Invalid PostGIS connection");
    }
}

void TFormMaas::LoadBusLinesNetwork()
{
    assert(g_p3DViewer);
    assert(m_pDataBanker);

    PRINT("Load bus lines");

    if (m_pDataBanker->CheckConnection())
    {

        QString strJson = m_pDataBanker->LoadBusLinesNetwork();

        TLayer* pLayer = g_p3DViewer->GetLayer("bus-lines");
        assert(pLayer);

        //SoSeparator* pRoot = pLayer->GetRoot();
        //assert(pRoot);

        float ZOffset = BUSLINES_LEVEL;
        float LineThickness = BUSLINES_THICKNESS;
        double XOffset = 0, YOffset = 0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);

        //pRoot->addChild(TUtils::DrawNetworks(strJson.toStdString(), XOffset, YOffset, ZOffset));
        TUtils::DrawNetworks(pLayer, strJson.toStdString(),
            XOffset, YOffset, ZOffset, LineThickness);
    }
    else
    {
        PRINT("Invalid PostGIS connection");
    }
}


    void TFormMaas::BuildEndpoints()
    {
        assert(g_p3DViewer);

        PRINT("Build the endpoints");

        TLayer* pLayer = g_p3DViewer->GetLayer("endpoints");
        assert(pLayer);

        SoSeparator* pRoot = pLayer->GetRoot();

        float PinLevel = PIN_LEVEL;
        float PinSize = PIN_SIZE;
        float PinThickness = PIN_THICKNESS;

        {
            // piazza Giulio Cesare
            m_StartPoint.lat = 41.112263;
            m_StartPoint.lon = 16.863000;

            QString ExeDir = QCoreApplication::applicationDirPath();
            QString GlyphPath = QDir::cleanPath(ExeDir + "/media/location-pin-blue.png");

            TGeoPoint2D StartPos = ToLocal(m_StartPoint);
            //PRINT(QString::asprintf("StartPos: X= %6.3f, Y= %6.3f", StartPos.x, StartPos.y));

            m_pStartMarker = new TPinnedMarker(pRoot, SbVec3f(StartPos.x, StartPos.y, 0), PinLevel, GlyphPath, PinSize);
            m_pStartMarker->SetColor(SbColor(0, 0, 1.0));
            m_pStartMarker->SetThickness(PinThickness);
            m_pStartMarker->SetLabel("Start Point");
            //m_pStartMarker->GetLabel()->SetFontSize(0.1);
            m_pStartMarker->Show(true);
            m_pStartMarker->ShowLabel(true);
            //m_pStartMarker->GetLabel()->SetFontSize(32);
            //m_pStartMarker->GetLabel()->SetFontSize(10*PIN_SIZE);
            m_pStartMarker->GetLabel()->SetFontName(PIN_FONT);
        }

        {
            // Via Sparano
            m_EndPoint.lat = 41.123015;
            m_EndPoint.lon = 16.869617;

            QString ExeDir = QCoreApplication::applicationDirPath();
            QString GlyphPath = QDir::cleanPath(ExeDir + "/media/location-pin-yellow.png");

            TGeoPoint2D EndPos = ToLocal(m_EndPoint);

            SbColor Color(1.0, 1.0, 0.0);
            m_pEndMarker = new TPinnedMarker(pRoot, SbVec3f(EndPos.x, EndPos.y, 0), PinLevel, GlyphPath, PinSize);
            m_pEndMarker->SetColor(Color);
            m_pEndMarker->SetThickness(PinThickness);
            m_pEndMarker->SetLabel("Destination");
            m_pEndMarker->Show(true);
            m_pEndMarker->ShowLabel(true);

            //m_pEndMarker->GetLabel()->SetFontSize(32);
            m_pEndMarker->GetLabel()->SetFontName(PIN_FONT);
        }
    }

    TGeoPoint2D TFormMaas::ToLocal(const TGeoPoint2D& Geo)
    {
        double X = 0, Y = 0;
        LonLatToWebMercator(Geo.lon, Geo.lat, X, Y);

        //TGeoPoint2D LocalCoords;
        float LocalX = 0, LocalY = 0, LocalZ = 0;
        m_GeoXf.ToModelSpace(X, Y, 0, LocalX, LocalY, LocalZ);

        //return TGeoPoint2D(LocalX, LocalY);
        TGeoPoint2D LocalCoords;
        LocalCoords.x = LocalX;
        LocalCoords.y = LocalY;
        return LocalCoords;
    }
    
    TGeoPoint2D TFormMaas::ToGeo(const TGeoPoint2D& Geo)
    {
        double X=0, Y=0, Z=0;

        m_GeoXf.ToWorldSpace(Geo.x, Geo.y, 0, X, Y, Z);


        TGeoPoint2D GeoCoords;
        WebMercatorToLonLat(X, Y, GeoCoords.lon, GeoCoords.lat);

        return GeoCoords;
    }

    void TFormMaas::onViewerPickingReceived(const maas::TPickingEventInfo& info)
    {
        //CLEAR();

        //T3DViewer* p3DViewer = static_cast<T3DViewer*>(info.pViewer);
        //PRINT(QString::asprintf("Projection: %s", m_DemMetadata.ProjectionSystem.toLocal8Bit().constData()));

        //PRINT("PICKING");
        //PRINT(QString::asprintf("Mouse: X= %d, Y= %d", info.MouseCoords.x(), info.MouseCoords.y()));

        double ModelX = info.WorldCoords[0];
        double ModelY = info.WorldCoords[1];
        double ModelZ = info.WorldCoords[2];
        //PRINT(QString::asprintf("Local: X= %6.3f, Y=%6.3f, Z=%6.3f", ModelX, ModelY, ModelZ));

        double WorldX = 0, WorldY = 0, WorldZ = 0;
        m_GeoXf.ToWorldSpace(ModelX, ModelY, ModelZ, WorldX, WorldY, WorldZ);
        //PRINT(QString::asprintf("World: X= %6.3f, Y=%6.3f, Z=%6.3f", WorldX, WorldY, WorldZ));

        double Lon = 0, Lat = 0;
        WebMercatorToLonLat(WorldX, WorldY, Lon, Lat);
        //PRINT(QString::asprintf("Geo: lat= %9.6f, lon=%9.6f", Lat, Lon));


        if (info.pPickedNode)
        {
            SoPath* pPath = info.pPickedPath;
            SoNode* pTargetNode = nullptr;

            if (pPath != nullptr)
            {
                // Risale dal basso verso l'alto senza break: trova sempre m_pBaseRoot della TShape più esterna!
                for (int i = pPath->getLength() - 1; i >= 0; --i)
                {
                    if (pPath->getNode(i)->getUserData() != nullptr)
                    {
                        pTargetNode = pPath->getNode(i);
                    }
                }
            }

            //info.pPickedNode = pTargetNode;
            //void* pData = info.pPickedNode->getUserData();
            //if( !pTargetNode ) return;

            if( pTargetNode )
            {

                void* pData = pTargetNode->getUserData();


                if (pData != nullptr)
                {
                    //maas::TUserTag* pBaseInfo = static_cast<maas::TUserTag*>(pData);
                    maas::TShape* pShape = static_cast<maas::TShape*>(pData);

                    //if (auto* pPoly = dynamic_cast<maas::TPolyline*>(pShape))
                    //{
                    //    pPoly->SetThickness(16.0f);
                    //    pPoly->SetBlinking(true);
                    //}

                    //pShape->SetBlinking( !pShape->IsBlinking() );


                    maas::TUserTag* pBaseInfo = pShape->GetUserData();
                    //if (auto* pWayTag = dynamic_cast<maas::TWayTag*>(pBaseInfo))
                    //{
                    //    int roadId = pWayTag->getId();
                    //    QString roadName = pWayTag->getName();
                    //    double roadLength = pWayTag->getLength();

                    //    PRINT(roadName);
                    //}
                    if (pBaseInfo != nullptr)
                    {
                        if (auto* pWayTag = dynamic_cast<maas::TWayTag*>(pBaseInfo))
                        {
                            int roadId = pWayTag->getId();
                            QString roadName = pWayTag->getName();
                            double roadLength = pWayTag->getLength();

                            PRINT(roadName);
                        }
                        else if (auto* pMarkerTag = dynamic_cast<maas::TMarkerTag*>(pBaseInfo))
                        {
                            int stopId = pMarkerTag->getId();
                            QString stopName = pMarkerTag->getName();

                            PRINT(stopName);
                        }
                    }
                }
            }
        }

        if (info.bHasCtrl && info.bHasShift)
        {
            //PRINT("Pick + Ctrl + Shift");

            TGeoPoint2D Pos = ToGeo(TGeoPoint2D(ModelX, ModelY));

            SetEndPoint(Pos);
        }
        else if( info.bHasCtrl )
        {
            //PRINT("Pick + Ctrl");

            TGeoPoint2D Pos = ToGeo(TGeoPoint2D(ModelX, ModelY));

            SetStartPoint(Pos);
        }
    }

    void TFormMaas::SetStartPoint(const TGeoPoint2D& Pos)
    {
        assert(m_pStartMarker);

        m_StartPoint = Pos;

        TGeoPoint2D Local = ToLocal(Pos);
        m_pStartMarker->SetPos(SbVec3f(Local.x, Local.y, 0));

        LOG(QString::asprintf("Start Point: lat= %9.6f, lon= %9.6f",
            m_StartPoint.lat, m_StartPoint.lon));
    }

    void TFormMaas::SetEndPoint(const TGeoPoint2D& Pos)
    {
        assert(m_pEndMarker);

        m_EndPoint = Pos;

        TGeoPoint2D Local = ToLocal(Pos);
        m_pEndMarker->SetPos(SbVec3f(Local.x, Local.y, 0));

        LOG(QString::asprintf("End Point: lat= %9.6f, lon= %9.6f",
            m_StartPoint.lat, m_StartPoint.lon));
    }


    void TFormMaas::onToggleBus(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("bus-stop");
        assert(pLayer);
        pLayer->Show(bChecked);

        if( bChecked )
        {
            pLayer->Clear();
            //this->LoadTheBusStops();
            TUtils::ShowWinWait(L"Loading bus stops ...");
            LoadBusStops();
        }

        ui->pushButton_FindNearestBusStop->setEnabled(bChecked);
    }

    void TFormMaas::onToggleCars(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("car");
        assert(pLayer);
        pLayer->Show(bChecked);

        if (bChecked)
        {
            pLayer->Clear();
            TUtils::ShowWinWait(L"Loading cars ...");
            LoadCars();
        }

        ui->pushButton_FindNearestCar->setEnabled(bChecked);
    }

    void TFormMaas::onToggleBikes(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("bike");
        assert(pLayer);
        pLayer->Show(bChecked);

        if (bChecked)
        {
            pLayer->Clear();
            TUtils::ShowWinWait(L"Loading bikes ...");
            LoadBikes();
        }

        ui->pushButton_FindNearestBike->setEnabled(bChecked);
    }

    void TFormMaas::onToggleScooters(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("scooter");
        assert(pLayer);
        pLayer->Show(bChecked);

        if (bChecked)
        {
            pLayer->Clear();
            TUtils::ShowWinWait(L"Loading scooters ...");
            LoadScooters();
        }

        ui->pushButton_FindNearestScooter->setEnabled(bChecked);
    }


    void TFormMaas::onToggleEndpoints(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("endpoints");
        assert(pLayer);

        pLayer->Show(bChecked);
    }

    void TFormMaas::onToggleWays(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer *pLayer = g_p3DViewer->GetLayer("ways");
        assert(pLayer);

        pLayer->Show(bChecked);
    }

    void TFormMaas::onToggleBusLines(bool bChecked)
    {
        assert(g_p3DViewer);

        TLayer* pLayer = g_p3DViewer->GetLayer("bus-lines");
        assert(pLayer);

        pLayer->Show(bChecked);
    }


    void TFormMaas::LoadBusStops()
    {
        assert(g_p3DViewer);
        assert(m_pDataBanker);

        PRINT("Load bus stops");

        if (m_pDataBanker->CheckConnection())
        {
            QString strJson = m_pDataBanker->LoadBusStops();

            //PRINT(strJson); return;


            TLayer* pLayer = g_p3DViewer->GetLayer("bus-stop");
            assert(pLayer);

            //SoSeparator* pRoot = pLayer->GetRoot();
            //assert(pRoot);

            double XOffset = 0.0, YOffset = 0.0, ZOffset =0.0;
            m_GeoXf.GetFalseOrigin(XOffset, YOffset);

            QString strGlyphPath = GetMediaPath() + BUS_GLYPH_FILE;

            //double MastOffset = 50.0f;
            //double MastOffset = BUS_MAST_OFFSET/2.0f + TUtils::Random(BUS_MAST_OFFSET/2.0f);

            TUtils::DrawBusStops(pLayer, strJson.toStdString(),
                XOffset, YOffset, ZOffset, strGlyphPath,
                BUS_MAST_OFFSET, BUS_MARKER_SIZE, BUS_MAST_COLOR, BUS_MAST_THICKNESS);
        }
        else
        {
            PRINT("Invalid PostGIS connection");
        }
    }

    void TFormMaas::LoadCars()
    {
        assert(g_p3DViewer);
        assert(m_pDataBanker);

        PRINT("Load cars");

        //if( IsLocalDB() )
        //{
        //    if (m_pDataBanker->CheckConnection())
        //    {
        //        QString strJson = m_pDataBanker->LoadVehicles("e-car");
        //        if( strJson.length() ) { DrawTheCars(strJson); }
        //    }
        //    else
        //    {
        //        PRINT("Invalid PostGIS connection");
        //    }
        //}
        //else
        //{
        //    m_pDataBanker->queryVerticalService(stCar, RENTALCARS_URL, "/api/v1/vehicles/");
        //}
        
        m_pDataBanker->queryVerticalService(stCar, epApiVehiclesGetAll, RENTALCARS_URL, "/api/v1/vehicles/");
    }

    void TFormMaas::DrawCars(const QString& strJson)
    {
        //PRINT(strJson); return;

        TLayer* pLayer = g_p3DViewer->GetLayer("car");
        assert(pLayer);

        pLayer->Clear();

        double XOffset = 0.0, YOffset = 0.0, ZOffset = 0.0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);

        std::array<QString, 2> strGlyphPaths = {
            GetMediaPath() + CAR_AVAILABLE_GLYPH_FILE,
            GetMediaPath() + CAR_RENTED_GLYPH_FILE
        };

        std::array<SbColor, 2> MastColors = {
            SbColor(0.0f, 1.0f, 0.0f),
            SbColor(1.0f, 0.0f, 0.0f)
        };

        //if( IsLocalDB() )
        //{
        //    TUtils::DrawVehicles(pLayer, strJson.toStdString(),
        //        XOffset, YOffset, ZOffset, strGlyphPaths,
        //        CAR_MAST_OFFSET, CAR_MARKER_SIZE, MastColors, CAR_MAST_THICKNESS);
        //}
        //else
        //{
        //    TUtils::DrawVehiclesAPI(pLayer, strJson.toStdString(),
        //        XOffset, YOffset, ZOffset, strGlyphPaths,
        //        CAR_MAST_OFFSET, CAR_MARKER_SIZE, MastColors, CAR_MAST_THICKNESS);
        //}

        TUtils::DrawVehiclesAPI(pLayer, strJson.toStdString(),
            XOffset, YOffset, ZOffset, strGlyphPaths,
            CAR_MAST_OFFSET, CAR_MARKER_SIZE, MastColors, CAR_MAST_THICKNESS);
    }

    void TFormMaas::LoadBikes()
    {
        assert(g_p3DViewer);
        assert(m_pDataBanker);

        PRINT("Load bikes");

        m_pDataBanker->queryVerticalService(stBike, epApiVehiclesGetAll, RENTALBIKES_URL, "/api/v1/vehicles/");
    }

    void TFormMaas::DrawBikes(const QString& strJson)
    {
        TLayer* pLayer = g_p3DViewer->GetLayer("bike");
        assert(pLayer);

        pLayer->Clear();

        double XOffset = 0.0, YOffset = 0.0, ZOffset = 0.0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);

        std::array<QString, 2> strGlyphPaths = {
            GetMediaPath() + BIKE_AVAILABLE_GLYPH_FILE,
            GetMediaPath() + BIKE_RENTED_GLYPH_FILE
        };

        std::array<SbColor, 2> MastColors = {
            SbColor(0.0f, 1.0f, 0.0f),
            SbColor(1.0f, 0.0f, 0.0f)
        };

        TUtils::DrawVehiclesAPI(pLayer, strJson.toStdString(),
            XOffset, YOffset, ZOffset, strGlyphPaths,
            BIKE_MAST_OFFSET, BIKE_MARKER_SIZE, MastColors, BIKE_MAST_THICKNESS);
    }
    
    void TFormMaas::LoadScooters()
    {
        assert(g_p3DViewer);
        assert(m_pDataBanker);

        PRINT("Load scooters");

        m_pDataBanker->queryVerticalService(stScooter, epApiVehiclesGetAll, RENTALSCOOTERS_URL, "/api/v1/vehicles/");
    }

    void TFormMaas::DrawScooters(const QString& strJson)
    {
        TLayer* pLayer = g_p3DViewer->GetLayer("scooter");
        assert(pLayer);

        pLayer->Clear();

        double XOffset = 0.0, YOffset = 0.0, ZOffset = 0.0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);

        std::array<QString, 2> strGlyphPaths = {
            GetMediaPath() + SCOOTER_AVAILABLE_GLYPH_FILE,
            GetMediaPath() + SCOOTER_RENTED_GLYPH_FILE
        };

        std::array<SbColor, 2> MastColors = {
            SbColor(0.0f, 1.0f, 0.0f),
            SbColor(1.0f, 0.0f, 0.0f)
        };

        TUtils::DrawVehiclesAPI(pLayer, strJson.toStdString(),
            XOffset, YOffset, ZOffset, strGlyphPaths,
            SCOOTER_MAST_OFFSET, SCOOTER_MARKER_SIZE, MastColors, SCOOTER_MAST_THICKNESS);
    }

    void TFormMaas::onFindNearestBusStop()
    {
        assert(m_pDataBanker);

        LOG("Find nearest bus stop ...");

        SetBlinking("bus-stop", false);

        double latitude = m_StartPoint.lat;
        double longitude = m_StartPoint.lon;

        QString strJson = m_pDataBanker->GetNearestBusStop(latitude, longitude);
        
        if( strJson.length() )
        {
            //PRINT(strJson);
            BlinkNearestBusStop(strJson);
        }
    }

    void TFormMaas::onFindNearestCar()
    {
        assert(m_pDataBanker);

        LOG("Find nearest car ...");

        SetBlinking("car", false);

        double latitude = m_StartPoint.lat;
        double longitude = m_StartPoint.lon;
        double radiusMeters = SEARCH_RADIUS;

        //m_pDataBanker->queryNearestVehicles(stCar, RENTALCARS_URL, latitude, longitude, radiusMeters);
    
        QString endpoint = QString("/api/v1/vehicles/nearest-pos/%1/%2/%3/")
            .arg(latitude, 0, 'f', 6)
            .arg(longitude, 0, 'f', 6)
            .arg(radiusMeters, 0, 'f', 1);

        m_pDataBanker->queryVerticalService(
            maas::stCar,
            maas::epApiVehiclesGetNearest,
            RENTALCARS_URL,
            endpoint
        );
    }

    void TFormMaas::onFindNearestBike()
    {
        assert(m_pDataBanker);

        SetBlinking("bike", false);

        LOG("Find nearest bike ...");

        double latitude = m_StartPoint.lat;
        double longitude = m_StartPoint.lon;
        double radiusMeters = SEARCH_RADIUS;

        //m_pDataBanker->queryNearestVehicles(stBike, RENTALBIKES_URL, latitude, longitude, radiusMeters);
        QString endpoint = QString("/api/v1/vehicles/nearest-pos/%1/%2/%3/")
            .arg(latitude, 0, 'f', 6)
            .arg(longitude, 0, 'f', 6)
            .arg(radiusMeters, 0, 'f', 1);

        m_pDataBanker->queryVerticalService(
            maas::stBike,
            maas::epApiVehiclesGetNearest,
            RENTALBIKES_URL,
            endpoint
        );

    }

    void TFormMaas::onFindNearestScooter()
    {
        assert(m_pDataBanker);

        SetBlinking("scooter", false);

        LOG("Find nearest scooter...");

        double latitude = m_StartPoint.lat;
        double longitude = m_StartPoint.lon;
        double radiusMeters = SEARCH_RADIUS;

        //m_pDataBanker->queryNearestVehicles(stScooter, RENTALSCOOTERS_URL, latitude, longitude, radiusMeters);
        QString endpoint = QString("/api/v1/vehicles/nearest-pos/%1/%2/%3/")
            .arg(latitude, 0, 'f', 6)
            .arg(longitude, 0, 'f', 6)
            .arg(radiusMeters, 0, 'f', 1);

        m_pDataBanker->queryVerticalService(
            maas::stScooter,
            maas::epApiVehiclesGetNearest,
            RENTALSCOOTERS_URL,
            endpoint
        );

    }




    //// Slot di risposta del DataBanker al caricamento dei dati dai servizi API
    //void TFormMaas::onVerticalServiceResult(enServiceType serviceType,
    //    enApiEndpoint apiEndpoit, const QString& strJson)
    //{
    //    switch (serviceType)
    //    {
    //        case stCar:
    //            if (strJson.length()) { DrawCars(strJson); }
    //            break;
    //        case stBike:
    //            if (strJson.length()) { DrawBikes(strJson); }
    //            break;
    //        case stScooter:
    //            if (strJson.length()) { DrawScooters(strJson); }
    //            break;
    //        default:
    //            break;
    //    }
    //}


    void TFormMaas::onVerticalServiceResult(enServiceType serviceType,
        enApiEndpoint apiEndpoint, const QString& strJson)
    {
        if (strJson.isEmpty())
            return;

        if (apiEndpoint == epApiVehiclesGetAll)
        {
            switch (serviceType)
            {
                case stCar:
                    if( m_currentQuery.queryType == QueryType::qtIntermodalRouting )
                    {
                        m_currentQuery.strCarsJson = strJson;
                        m_currentQuery.bCarDone = true;
                        PRINT("CARS LOADED FROM VERTICAL SERVICE");
                        checkAndExecuteQuery();
                    }
                    else
                    {
                        DrawCars(strJson);
                    }
                break;

                case stBike:
                    if( m_currentQuery.queryType == QueryType::qtIntermodalRouting )
                    {
                        m_currentQuery.strBikesJson = strJson;
                        m_currentQuery.bBikeDone = true;
                        PRINT("BIKES LOADED FROM VERTICAL SERVICE");
                        checkAndExecuteQuery();
                    }
                    else
                    {
                        DrawBikes(strJson);
                    }
                break;

                case stScooter:
                    if( m_currentQuery.queryType == QueryType::qtIntermodalRouting )
                    {
                        m_currentQuery.strScootersJson = strJson;
                        m_currentQuery.bScooterDone = true;
                        PRINT("SCOOTERS LOADED FROM VERTICAL SERVICE");
                        checkAndExecuteQuery();
                    }
                    else
                    {
                        DrawScooters(strJson);
                    }
                break;

                default:
                break;
            }
        }
        else if (apiEndpoint == epApiVehiclesGetNearest)
        {
            switch (serviceType)
            {
                case stCar:     BlinkNearestCar(strJson);     break;
                case stBike:    BlinkNearestBike(strJson);    break;
                case stScooter: BlinkNearestScooter(strJson); break;
                default:        break;
            }
        }
        else if (apiEndpoint == epApiRoutesCalculate)
        {
            // Il percorso va sempre sul layer "routes", indipendentemente dal mezzo!
            //PRINT("API RESPONSE FOR ROUTES");
            DrawRouteFromJson(strJson);
        }
    }

    // Slot di risposta
    //void TFormMaas::onNearestVehiclesResult(enServiceType serviceType, const QString& strJson)
    //{
    //    switch (serviceType)
    //    {
    //    case stCar:
    //        if (strJson.length()) { BlinkNearestCar(strJson); }
    //        break;
    //    case stBike:
    //        if (strJson.length()) { BlinkNearestBike(strJson); }
    //        break;
    //    case stScooter:
    //        if (strJson.length()) { BlinkNearestScooter(strJson); }
    //        break;
    //    default:
    //        break;
    //    }
    //}

    void TFormMaas::BlinkNearestCar(const QString& strJson)
    {
        try
        {
            auto vehicles = nlohmann::json::parse(strJson.toStdString());

            if (!vehicles.is_array() || vehicles.empty())
            {
                PRINT("Nessun veicolo trovato nel raggio specificato");
                return;
            }

            const auto& nearest = vehicles[0];

            int id = nearest.value("id", 0);
            std::string plate = nearest.value("license_plate", "");
            int doors = nearest.value("doors", 0);
            int seats = nearest.value("seats", 0);
            int rangeKm = nearest.value("range_km", 0);
            double lon = nearest.value("lon", 0.0);
            double lat = nearest.value("lat", 0.0);
            double distMeters = nearest.value("distance_meters", 0.0);

            std::string rateStr = nearest.value("hourly_rate", "0.00");
            double hourlyRate = std::stod(rateStr);

            TVecPtrShapes Shapes = g_p3DViewer->GetLayer("car")->GetShapes();

            for(auto pShape : Shapes )
            {
                maas::TUserTag* pBaseInfo = pShape->GetUserData();

                if (pBaseInfo != nullptr)
                {
                    if (auto* pVehicleTag = dynamic_cast<maas::TVehicleTag*>(pBaseInfo))
                    {
                        int roadId = pVehicleTag->getId();
                        QString strLicensePlate = pVehicleTag->getLicensePlate();

                        if( QString(plate.c_str()) == strLicensePlate )
                        {
                            LOG(QString("Nearest car: %1").arg(strLicensePlate));
                            pShape->SetBlinking(true);
                            break;
                        }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            PRINT(QString("Error parsing nearest vehicle: %1").arg(e.what()));
        }
    }

    void TFormMaas::BlinkNearestBike(const QString& strJson)
    {
        try
        {
            auto vehicles = nlohmann::json::parse(strJson.toStdString());

            if (!vehicles.is_array() || vehicles.empty())
            {
                PRINT("Nessun veicolo trovato nel raggio specificato");
                return;
            }

            const auto& nearest = vehicles[0];

            int id = nearest.value("id", 0);
            std::string plate = nearest.value("license_plate", "");
            int doors = nearest.value("doors", 0);
            int seats = nearest.value("seats", 0);
            int rangeKm = nearest.value("range_km", 0);
            double lon = nearest.value("lon", 0.0);
            double lat = nearest.value("lat", 0.0);
            double distMeters = nearest.value("distance_meters", 0.0);

            std::string rateStr = nearest.value("hourly_rate", "0.00");
            double hourlyRate = std::stod(rateStr);

            TVecPtrShapes Shapes = g_p3DViewer->GetLayer("bike")->GetShapes();

            for (auto pShape : Shapes)
            {
                maas::TUserTag* pBaseInfo = pShape->GetUserData();

                if (pBaseInfo != nullptr)
                {
                    if (auto* pVehicleTag = dynamic_cast<maas::TVehicleTag*>(pBaseInfo))
                    {
                        int roadId = pVehicleTag->getId();
                        QString strLicensePlate = pVehicleTag->getLicensePlate();

                        if (QString(plate.c_str()) == strLicensePlate)
                        {
                            LOG(QString("Nearest bike: %1").arg(strLicensePlate));
                            pShape->SetBlinking(true);
                            break;
                        }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            PRINT(QString("Error parsing nearest vehicle: %1").arg(e.what()));
        }
    }

    void TFormMaas::BlinkNearestScooter(const QString& strJson)
    {
        try
        {
            auto vehicles = nlohmann::json::parse(strJson.toStdString());

            if (!vehicles.is_array() || vehicles.empty())
            {
                PRINT("Nessun veicolo trovato nel raggio specificato");
                return;
            }

            const auto& nearest = vehicles[0];

            int id = nearest.value("id", 0);
            std::string plate = nearest.value("license_plate", "");
            int doors = nearest.value("doors", 0);
            int seats = nearest.value("seats", 0);
            int rangeKm = nearest.value("range_km", 0);
            double lon = nearest.value("lon", 0.0);
            double lat = nearest.value("lat", 0.0);
            double distMeters = nearest.value("distance_meters", 0.0);

            std::string rateStr = nearest.value("hourly_rate", "0.00");
            double hourlyRate = std::stod(rateStr);

            TVecPtrShapes Shapes = g_p3DViewer->GetLayer("scooter")->GetShapes();

            for (auto pShape : Shapes)
            {
                maas::TUserTag* pBaseInfo = pShape->GetUserData();

                if (pBaseInfo != nullptr)
                {
                    if (auto* pVehicleTag = dynamic_cast<maas::TVehicleTag*>(pBaseInfo))
                    {
                        int roadId = pVehicleTag->getId();
                        QString strLicensePlate = pVehicleTag->getLicensePlate();

                        if (QString(plate.c_str()) == strLicensePlate)
                        {
                            LOG(QString("Nearest scooter: %1").arg(strLicensePlate));
                            pShape->SetBlinking(true);
                            break;
                        }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            PRINT(QString("Error parsing nearest vehicle: %1").arg(e.what()));
        }
    }

    void TFormMaas::SetBlinking(const QString& strLayer, bool bBlink)
    {
        assert(g_p3DViewer);

        TLayer *pLayer = g_p3DViewer->GetLayer(strLayer);

        if( pLayer )
        {
            TVecPtrShapes Shapes = pLayer->GetShapes();

            for(auto pShape : Shapes)
            {
                pShape->SetBlinking(bBlink);
            }
        }
    }

    
    void TFormMaas::BlinkNearestBusStop(const QString& strJson)
    {
        try
        {
            auto nearest = nlohmann::json::parse(strJson.toStdString());

            if (!nearest.is_object() || nearest.empty() || !nearest.contains("properties"))
            {
                PRINT("Nessuna fermata valida trovata");
                return;
            }

            const auto& props = nearest["properties"];
            int nStopId = -1;

            if (props.contains("stop_id_int"))
            {
                if (props["stop_id_int"].is_number_integer())
                    nStopId = props["stop_id_int"].get<int>();
            }

            if (nStopId < 0)
            {
                PRINT("ID fermata non valido in properties");
                return;
            }

            TVecPtrShapes Shapes = g_p3DViewer->GetLayer("bus-stop")->GetShapes();

            for (auto pShape : Shapes)
            {
                maas::TUserTag* pBaseInfo = pShape->GetUserData();

                if (pBaseInfo != nullptr)
                {
                    if (auto* pTag = dynamic_cast<maas::TMarkerTag*>(pBaseInfo))
                    {
                        int nBusId = pTag->getId();
                        QString strName = pTag->getName();

                        if (nBusId == nStopId )
                        {
                            LOG(QString("Nearest bus stop: %1 (ID: %2)").arg(strName).arg(nBusId));
                            pShape->SetBlinking(true);
                            break;
                        }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            PRINT(QString("Error parsing nearest bus-stop: %1").arg(e.what()));
        }
    }


    void TFormMaas::BuildSceneryPresets()
    {
        {
            TSceneryPreset Preset;

            Preset.m_strName = "Piazza Aldo Moro (stazione FS) - Piazza del Ferrarese";

            Preset.m_CameraInfo.Position = SbVec3f(2984.549, 2539.218, 842.871);
            Preset.m_CameraInfo.Orientation = SbRotation(0.403, 0.139, 0.294, 0.856);
            Preset.m_CameraInfo.FocalDistance = 951.818;
            Preset.m_CameraInfo.HeightAngleOrHeight = 0.785;

            Preset.m_StartPoint.lat = 41.118247;
            Preset.m_StartPoint.lon = 16.869934;

            Preset.m_EndPoint.lat = 41.126624;
            Preset.m_EndPoint.lon = 16.871891;

            Preset.m_bBus = false;
            Preset.m_bCar = false;
            Preset.m_bBike = false;
            Preset.m_bScooter = false;

            m_SceneryPresets.push_back(Preset);
        }

        {
            TSceneryPreset Preset;

            Preset.m_strName = "Piazza Giulio Cesare (Policlinico) - Piazza A. Moro (stazione FS)";

            Preset.m_CameraInfo.Position = SbVec3f(2167.677, 906.262, 813.633);
            Preset.m_CameraInfo.Orientation = SbRotation(0.522, 0.078, 0.080, 0.846);
            Preset.m_CameraInfo.FocalDistance = 1975.279;
            Preset.m_CameraInfo.HeightAngleOrHeight = 0.785;

            Preset.m_StartPoint.lat = 41.112263;
            Preset.m_StartPoint.lon = 16.863000;

            Preset.m_EndPoint.lat = 41.118247;
            Preset.m_EndPoint.lon = 16.869934;
            
            Preset.m_bBus = false;
            Preset.m_bCar = false;
            Preset.m_bBike = false;
            Preset.m_bScooter = false;

            m_SceneryPresets.push_back(Preset);
        }

        {
            TSceneryPreset Preset;

            Preset.m_strName = "Piazza Castello - Piazza Aldo Moro (stazione FS)";

            Preset.m_CameraInfo.Position = SbVec3f(1347.221, 4458.769, 703.981);
            Preset.m_CameraInfo.Orientation = SbRotation(-0.181, 0.418, 0.815, -0.359);
            Preset.m_CameraInfo.FocalDistance = 3456.371;
            Preset.m_CameraInfo.HeightAngleOrHeight = 0.785;

            Preset.m_StartPoint.lat = 41.127775;
            Preset.m_StartPoint.lon = 16.866606;

            Preset.m_EndPoint.lat = 41.118247;
            Preset.m_EndPoint.lon = 16.869934;

            Preset.m_bBus = false;
            Preset.m_bCar = false;
            Preset.m_bBike = false;
            Preset.m_bScooter = false;

            m_SceneryPresets.push_back(Preset);
        }

        {
            TSceneryPreset Preset;

            Preset.m_strName = "Piazza Aldo Moro (stazione FS) - Fiera del Levante";

            Preset.m_CameraInfo.Position = SbVec3f(3162.835, 2312.851, 750.670);
            Preset.m_CameraInfo.Orientation = SbRotation(0.490, 0.205, 0.327, 0.782);
            Preset.m_CameraInfo.FocalDistance = 2042.497;
            Preset.m_CameraInfo.HeightAngleOrHeight = 0.785;

            Preset.m_StartPoint.lat = 41.118251;
            Preset.m_StartPoint.lon = 16.869970;

            Preset.m_EndPoint.lat = 41.135032;
            Preset.m_EndPoint.lon = 16.843851;

            Preset.m_bBus = false;
            Preset.m_bCar = false;
            Preset.m_bBike = false;
            Preset.m_bScooter = false;

            m_SceneryPresets.push_back(Preset);
        }

        for(auto Preset : m_SceneryPresets)
        {
            ui->comboBox_SceneryPresets->addItem(Preset.m_strName);
        }
    }

    void TFormMaas::SetCurSceneryPresets(int nIndex)
    {
        assert(g_p3DViewer);

        if( nIndex >= 0 && nIndex < m_SceneryPresets.size() )
        {
            //PRINT("Set Scenery Presets");

            g_p3DViewer->GetLayer("bus-stop")->Clear();
            g_p3DViewer->GetLayer("car")->Clear();
            g_p3DViewer->GetLayer("bike")->Clear();
            g_p3DViewer->GetLayer("scooter")->Clear();

            ui->checkBox_Bus->setChecked(false);
            ui->checkBox_Car->setChecked(false);
            ui->checkBox_Bike->setChecked(false);
            ui->checkBox_Scooter->setChecked(false);

            TSceneryPreset Preset = m_SceneryPresets[nIndex];

            //ui->comboBox_SceneryPresets->setCurrentText(Preset.m_strName);

            if( Preset.m_bBus ) LoadBusStops();
            if( Preset.m_bCar ) LoadCars();
            if( Preset.m_bBike ) LoadBikes();
            if( Preset.m_bScooter ) LoadScooters();

            SetStartPoint(Preset.m_StartPoint);
            SetEndPoint(Preset.m_EndPoint);

            //g_p3DViewer->SetCameraInfo(Preset.m_CameraInfo);
            g_p3DViewer->Slerp(Preset.m_CameraInfo, SLERP_STEPS);
        }
    }

    void TFormMaas::onSceneryPresetIndexChanged(int nIndex)
    {
        Reset();
        SetCurSceneryPresets(nIndex);
    }





    void TFormMaas::onReset()
    {
        Reset();
    }

    void TFormMaas::Reset()
    {
        assert(g_p3DViewer);
        g_p3DViewer->GetLayer("routes")->Clear();
        g_p3DViewer->EnableCameraZUp(true);
        g_p3DViewer->EnableCameraBounds(true);
        
        SetBlinking("bus-stop", false);
        SetBlinking("car", false);
        SetBlinking("bike", false);
        SetBlinking("scooter", false);

        m_currentQuery.queryType = QueryType();

        assert(g_pFormNarrator);
        g_pFormNarrator->Reset();
        g_pFormNarrator->hide();
    }

    void TFormMaas::DrawRouteFromJson(const QString& strJson)
    {
        TLayer* pLayer = g_p3DViewer->GetLayer("routes");
        if (!pLayer)
        {
            PRINT("[MaaS Error] Layer 'routes' non trovato!");
            return;
        }


        double XOffset = 0.0, YOffset = 0.0;
        m_GeoXf.GetFalseOrigin(XOffset, YOffset);


        //PRINT(strJson); return;


        float ZOffset = ROUTES_LEVEL;
        float Thickness = ROUTES_THICKNESS;

        //TUtils::DrawRoutes(
        //    pLayer,
        //    strJson.toStdString(),
        //    XOffset,
        //    YOffset,
        //    ZOffset,
        //    SbColor(1.0f, 1.0f, 0.0f),
        //    Thickness
        //);

        TVecTTSInfo vecTTSInfo;

        //TUtils::DrawRoutes(
        //    pLayer, strJson.toStdString(),
        //    vecTTSInfo, XOffset, YOffset, ZOffset,
        //    SbColor(1.0f, 1.0f, 0.0f),
        //    Thickness
        //);

        //void TUtils::DrawIntermodalRoute(
        //    TLayer * pLayer,
        //    const std::string & jsonStr,
        //    TVecTTSInfo & outTTSInfo,
        //    double XOffset,
        //    double YOffset,
        //    float baseZOffset,
        //    float baseThickness)

        TUtils::DrawIntermodalRoute(pLayer, strJson.toStdString(),
            vecTTSInfo, XOffset, YOffset, ZOffset, Thickness);

        pLayer->Show(true);
        //SetBlinking("routes", true);

        // Forzare il ridisegno della scena Coin3D (se non avviene in automatico)
        //g_p3DViewer->Render(); // (o il tuo metodo di refresh del viewer, se serve)

        if (g_pFormNarrator && vecTTSInfo.size() )
        {
            SetTopmost(g_pFormNarrator);
            g_pFormNarrator->Reset();
            g_pFormNarrator->SetRoute(vecTTSInfo);
        }
    }

    void TFormMaas::SetTopmost(QWidget* pWidget)
    {
        if (!pWidget) return;
        pWidget->setWindowFlag(Qt::WindowStaysOnTopHint, true);
        pWidget->show();
        pWidget->raise();

#ifdef Q_OS_WIN
        HWND hwnd = reinterpret_cast<HWND>(pWidget->winId());
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
    }





    //void TFormMaas::onFindRoute()
    //{
    //    // Se il watchdog è attivo (attesa REST) o il calcolo è già in corso, ignora il click
    //    //if (m_pWatchdogTimer->isActive() || (m_currentQuery.queryType != maas::QueryType::qtNone && !m_currentQuery.bExecuted))
    //    //{
    //    //    return;
    //    //}

    //    LOG("Find BEST ROUTE");

    //    if( g_pFormNarrator )
    //    {
    //        g_pFormNarrator->hide();
    //        // Forza Qt e il server X11 di Wine a nascondere subito la finestra prima di bloccare il thread
    //        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    //    }

    //    TUtils::ShowWinWait(L"Finding best intermodal route ... ");
    //    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    //    // Disabilita temporaneamente il pulsante per evitare doppi click nei 50ms di attesa
    //    //ui->pushButton_FindRoute->setEnabled(false);

    //    //startRoutingQuery(QueryType::qtIntermodalRouting);

    //    //// Lascia 50-100ms all'event loop di Wine/X11 per chiudere il narratore e disegnare la WinWait
    //    QTimer::singleShot(100, this, [this]() {
    //        ui->pushButton_FindRoute->setEnabled(true);
    //        startRoutingQuery(QueryType::qtIntermodalRouting);
    //        });
    //}

    void TFormMaas::onFindRoute()
    {
        // 1. Guardia unica contro doppi click (copre sia i 100ms del timer sia la query in corso)
        //if (m_pWatchdogTimer->isActive() || !ui->pushButton_FindRoute->isEnabled())
        //{
        //    return;
        //}
        // Se il watchdog è attivo (attesa REST) o il calcolo è già in corso, ignora il click
        if (m_pWatchdogTimer->isActive() || (m_currentQuery.queryType != maas::QueryType::qtNone && !m_currentQuery.bExecuted))
        {
            return;
        }


        LOG("Find BEST ROUTE");

        if (g_pFormNarrator)
        {
            g_pFormNarrator->hide();
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }

        TUtils::ShowWinWait(L"Finding best intermodal route ... ");
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

        // 2. Blocca il pulsante nei 100ms in cui il timer aspetta prima di avviare il watchdog
        //ui->pushButton_FindRoute->setEnabled(false);

        startRoutingQuery(QueryType::qtIntermodalRouting);


        //QTimer::singleShot(100, this, [this]() {
        //    ui->pushButton_FindRoute->setEnabled(true);
        //    startRoutingQuery(QueryType::qtIntermodalRouting);
        //    });
    }


    void TFormMaas::startRoutingQuery(maas::QueryType type)
    {
        assert(m_pDataBanker);
        assert(g_p3DViewer);

        g_p3DViewer->GetLayer("routes")->Clear();


        // 1. Resetta tutti i campi della struct ai valori di default
        m_currentQuery = maas::TQueryStatus();
        m_currentQuery.queryType = type;

        // 2. Popola coordinate e preferenze utente dalla UI
        m_currentQuery.startLat = m_StartPoint.lat;
        m_currentQuery.startLon = m_StartPoint.lon;
        m_currentQuery.endLat = m_EndPoint.lat;
        m_currentQuery.endLon = m_EndPoint.lon;
        m_currentQuery.bHaveCar = ui->checkBox_Car->isChecked();
        m_currentQuery.bHaveBike = ui->checkBox_Bike->isChecked();
        m_currentQuery.bHaveScooter = ui->checkBox_Scooter->isChecked();
        m_currentQuery.bAllowBus = ui->checkBox_Bus->isChecked();

        // 3. Avvia il watchdog da 15 secondi
        m_pWatchdogTimer->start(maas::TQueryStatus::TIMEOUT_MS);

        // 4. Lancia le chiamate REST solo per i servizi abilitati
        if (m_currentQuery.bHaveCar) {
            m_pDataBanker->queryVerticalService(stCar,
                epApiVehiclesGetAll, RENTALCARS_URL, "/api/v1/vehicles/");
        }

        if (m_currentQuery.bHaveBike) { 
            m_pDataBanker->queryVerticalService(stBike,
                epApiVehiclesGetAll, RENTALBIKES_URL, "/api/v1/vehicles/");
        }

        if (m_currentQuery.bHaveScooter) {
            m_pDataBanker->queryVerticalService(stScooter,
                epApiVehiclesGetAll, RENTALSCOOTERS_URL, "/api/v1/vehicles/");
        }

        // 5. Controllo immediato: se l'utente ha scelto solo Bus/A piedi (nessun servizio sharing),
        // isComplete() è già true ed esegue subito senza attendere.
        checkAndExecuteQuery();
    }


    void TFormMaas::checkAndExecuteQuery()
    {
        // Se la query è già stata eseguita/abortita o mancano ancora risposte, esci
        if (m_currentQuery.bExecuted || !m_currentQuery.isComplete())
        {
            return;
        }

        m_currentQuery.bExecuted = true;
        m_pWatchdogTimer->stop();



        // Tutti i servizi richiesti hanno risposto con successo: chiama TDataBanker
        QString strRouteGeoJson;

        if (m_currentQuery.queryType == maas::QueryType::qtModalRouting)
        {
            //routeGeoJson = m_pDataBanker->GetModalRoute(
            //    m_currentQuery.startLat, m_currentQuery.startLon,
            //    m_currentQuery.endLat, m_currentQuery.endLon,
            //    m_currentQuery.strScooterJson,
            //    m_currentQuery.strBikesJson,
            //    m_currentQuery.strCarsJson,
            //    m_currentQuery.bAllowBus
            //);
        }
        else if (m_currentQuery.queryType == maas::QueryType::qtIntermodalRouting)
        {
            //CLEAR();
            //PRINT(m_currentQuery.strCarsJson);
            //PRINT(m_currentQuery.strScootersJson);

            strRouteGeoJson = m_pDataBanker->GetIntermodalRoute(
                m_currentQuery.startLat, m_currentQuery.startLon,
                m_currentQuery.endLat, m_currentQuery.endLon,
                m_currentQuery.strScootersJson,
                m_currentQuery.strBikesJson,
                m_currentQuery.strCarsJson,
                m_currentQuery.bAllowBus,
                m_currentQuery.bufferMeters
            );

            //strRouteGeoJson = m_pDataBanker->GetIntermodalRoute(
            //    m_StartPoint.lat, m_StartPoint.lon, m_EndPoint.lat, m_EndPoint.lon,
            //    "",    // scootersGeoJson vuoto -> monopattini disattivati
            //    "",    // bikesGeoJson vuoto    -> bici disattivate
            //    "",    // carsGeoJson vuoto     -> auto disattivate
            //    //true,  // allowBus = true       -> rete AMTAB attiva
            //    true,  // allowBus = true       -> rete AMTAB attiva
            //    150.0  // bufferMeters (per AMTAB viene usato automaticamente min. 250m)
            //);

            if (strRouteGeoJson.length())
            {
                assert(g_pFormNarrator);
                g_pFormNarrator->show();

                DrawRouteFromJson(strRouteGeoJson);
            }
        }

        TUtils::CloseWinWait();
        //ui->pushButton_FindRoute->setEnabled(true);


        // Visualizza routeGeoJson nello scenegraph Coin3D...
    }

    void TFormMaas::abortQueryWithError(const QString& reason)
    {
        TUtils::CloseWinWait();

        if (m_currentQuery.bExecuted)
        {
            return; // Evita popup multipli
        }

        m_currentQuery.bExecuted = true;
        m_pWatchdogTimer->stop();

        QMessageBox::critical(this, "Errore Routing GoGreen",
            "Calcolo percorso annullato:\n" + reason);
    }

    void TFormMaas::onShowLabels()
    {
        ShowLabels(ui->checkBox_Labels->isChecked());
    }

    void TFormMaas::ShowLabels(bool bShow)
    {
        //PRINT("show labels");

        assert(g_p3DViewer);

        //TLayer *pLayer = g_p3DViewer->GetLayer("
        TVecPtrLayers Layers = g_p3DViewer->GetLayers();

        for(auto Layer : Layers )
        {
            TVecPtrShapes Shapes = Layer->GetShapes();

            for(auto Shape : Shapes )
            {
                Shape->ShowLabel(bShow);
            }
        }
    }


} // namespace maas


