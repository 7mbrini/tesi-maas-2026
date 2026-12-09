// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlDatabase>

#include <QUrl>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNetworkAccessManager>

#include <nlohmann/json.hpp>

namespace maas {

    enum enServiceType {
        stNone = 0,
        //stBus,
        stCar,
        stBike,
        stScooter,
        //stGoGreen
    };

    enum enApiEndpoint {
        epApiNone = 0,
        epApiVehiclesGetAll,            // api/v1/vehicles/
        epApiVehiclesGetAvailable,      // api/v1/vehicles/available/...
        epApiVehiclesGetNearest,        // api/v1/vehicles/nearest-pos/...
        epApiRoutesCalculate,           // api/v1/routes/calculate/...
        epApiRent,
        epApiUnlock
    };

    class TDataBanker : public QObject
    {
        Q_OBJECT

        public:
            explicit TDataBanker(const QString& connectionName = "MaaS_Bari_Pool", QObject* parent = nullptr);
            ~TDataBanker();

            bool connectLocalDb(const QString& connString);
            bool connectLocalDb(const QString& host, int port, const QString& dbName, const QString& user, const QString& pass);
            void disconnectLocalDb();
            bool CheckConnection();
                                            // Chiamate ASINCRONE (signal/slot) per le REST API
            void queryVerticalService(enServiceType serviceType,
                enApiEndpoint apiEndpoint,const QString& baseUrl, const QString& endpoint);

            QString LoadWaysNetwork();
            QString LoadBusLinesNetwork();
            QString LoadBusStops();
            QString LoadVehicles(const QString& vehicleType);

            QString GetNearestBusStop(double lat, double lon);
            QString GetRoute(double startLat, double startLon, double endLat, double endLon);
            
            QString TDataBanker::GetIntermodalRoute(
                double startLat, double startLon, double endLat, double endLon,
                const QString& scootersGeoJson, const QString& bikesGeoJson, const QString& carsGeoJson,
                bool allowBus, double bufferMeters);

        signals:
            void verticalServiceResult(maas::enServiceType serviceType,
                maas::enApiEndpoint apiEndpoint, const QString& strJson);

            void networkError(const QString& errorStr);

        private:
            QSqlDatabase m_db;
            QString m_strConnectionName;
            QNetworkAccessManager* m_pNetworkManager;

            QString generateRouteInstructions(const QStringList& streetsSequence, double totalDistance);
    };

} // namespace maas

