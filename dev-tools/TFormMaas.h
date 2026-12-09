// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QWidget>
#include <QTimer>
#include <QString>
#include <QFutureWatcher>
#include <QProgressDialog>
#include <QtConcurrent/QtConcurrent>

#include "dem.h"
#include "geoxf.h"
#include "T3DViewer.h"
#include "TDataBanker.h"
#include "TFormNarrator.h"


QT_BEGIN_NAMESPACE
    namespace Ui { class TFormMaas; }
QT_END_NAMESPACE


namespace maas {
    class TDataBanker;

    enum class QueryType {
        qtNone = 0,
        qtModalRouting,       // Calcolo percorso modale (singolo mezzo)
        qtIntermodalRouting   // Calcolo percorso intermodale (Orchestratore GoGreen / pgRouting)
    };

    struct TQueryStatus {
        static constexpr int TIMEOUT_MS = 15000; // 15 secondi (gestita dal compilatore)

        QueryType queryType = QueryType::qtNone;
        bool bExecuted = false; // Guardiano contro doppie esecuzioni, errori multipli o risposte tardive

                                            // Parametri della query di routing
        double startLat = 0.0, startLon = 0.0;
        double endLat = 0.0, endLon = 0.0;

        double bufferMeters = 150.0;

        bool bAllowBus = false;
        bool bHaveCar = false;
        bool bHaveBike = false;
        bool bHaveScooter = false;
                                            // Stato di completamento dei singoli servizi
                                            // (true = GeoJSON ricevuto con successo)
        bool bCarDone = false;
        bool bBikeDone = false;
        bool bScooterDone = false;

                                            // Payload GeoJSON
        QString strCarsJson;
        QString strBikesJson;
        QString strScootersJson;
                                            // Restituisce TRUE solo quando
                                            // tutti i servizi attivati dall'utente
                                            // hanno risposto
        bool isComplete() const
        {
            return (!bHaveCar || bCarDone) &&
                (!bHaveBike || bBikeDone) &&
                (!bHaveScooter || bScooterDone);
        }
    };

    struct TSceneryPreset
    {
        QString m_strName = QString();
        TCameraInfo m_CameraInfo;
        TGeoPoint2D m_StartPoint, m_EndPoint;
        bool m_bBus = false, m_bCar = false, m_bBike = false, m_bScooter = false;
    };
    
    typedef std::vector<TSceneryPreset> TVecSceneryPresets;


    class TFormMaas;
    extern TFormMaas* g_pFormMaas;

    class TFormMaas : public QWidget
    {
        Q_OBJECT

        public:
            explicit TFormMaas(QWidget* parent = nullptr, Qt::WindowFlags flags = Qt::WindowFlags());
            ~TFormMaas();

        private slots:
            void onWatchdogTimeout();

            void onRenderFinished();

            void onFindRoute();
            void onReset();

            void onShowLabels();

            void onFindNearestBusStop();
            void onFindNearestCar();
            void onFindNearestBike();
            void onFindNearestScooter();

            void onViewerPickingReceived(const maas::TPickingEventInfo& info);
            void onVerticalServiceResult(maas::enServiceType serviceType,
                maas::enApiEndpoint apiEndpoint, const QString& rawJson);

            void onSceneryPresetIndexChanged(int nIndex);

            void onToggleBus(bool bChecked);
            void onToggleCars(bool bChecked);
            void onToggleBikes(bool bChecked);
            void onToggleScooters(bool bChecked);

            void onToggleEndpoints(bool bChecked);
            void onToggleWays(bool bChecked);
            void onToggleBusLines(bool bChecked);

        private:
            Ui::TFormMaas* ui;

        private:


        protected:
            TGeoXf m_GeoXf;
            TFormNarrator* m_pNarrator;
            maas::TDataBanker* m_pDataBanker;
            TVecCameraInfos m_CameraPresets;
            QProgressDialog *m_pDlgProgress = nullptr;
            TVecSceneryPresets m_SceneryPresets;
            TGeoPoint2D m_StartPoint, m_EndPoint;
            TPinnedMarker *m_pStartMarker, *m_pEndMarker;

            QTimer* m_pWatchdogTimer = nullptr;
            maas::TQueryStatus m_currentQuery;


            void Setup();
            void Reset();

            void BuildLayers();
            void BuildScenery();
            void BuildAxes();
            void LoadDem();
            void LoadWaysNetwork();
            void LoadBusLinesNetwork();
            void LoadBusStops();
            void BuildEndpoints();

            void LoadCars();
            void LoadBikes();
            void LoadScooters();

            void DrawCars(const QString& strJson);
            void DrawBikes(const QString& strJson);
            void DrawScooters(const QString& strJson);

            void BuildViewpoints();
            void SetViewpoint(QString strVpoint);

            void BuildSceneryPresets();
            void SetCurSceneryPresets(int nIndex);

            void SetTopmost(QWidget* pWidget);

            inline QString GetMediaPath();

            TGeoPoint2D ToGeo(const TGeoPoint2D &Geo);
            TGeoPoint2D ToLocal(const TGeoPoint2D& Geo);

            void ShowLabels(bool bShow);

            void SetStartPoint(const TGeoPoint2D& Pos);
            void SetEndPoint(const TGeoPoint2D& Pos);

            void BlinkNearestBusStop(const QString& strJson);
            void BlinkNearestCar(const QString& strJson);
            void BlinkNearestBike(const QString& strJson);
            void BlinkNearestScooter(const QString& strJson);


            void SetBlinking(const QString& strLayer, bool bBlink);
            void DrawRouteFromJson(const QString& strJson);

            void startRoutingQuery(maas::QueryType type);
            void checkAndExecuteQuery();
            void abortQueryWithError(const QString& reason);
    };

} // namespace maas
