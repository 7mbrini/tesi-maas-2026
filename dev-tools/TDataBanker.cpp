// Copyright (c) 2026 Francesco Settembrini

#include <cmath>

#include "TDataBanker.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>


#include "TFormInfo.h"

namespace maas {

    TDataBanker::TDataBanker(const QString& connectionName, QObject* parent) : QObject(parent)
    {
        m_strConnectionName = connectionName;
        m_pNetworkManager = new QNetworkAccessManager(this);
    }

    TDataBanker::~TDataBanker()
    {
        disconnectLocalDb();
    }

    bool TDataBanker::CheckConnection()
    {
                                            // Recupera la connessione dal registro
                                            // di Qt usando il suo nome univoco
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

                                            // Verifica logica: la connessione
                                            // è stata configurata ed è aperta?
        if (!db.isValid() || !db.isOpen())
        {
            return false;
        }

        QSqlQuery query(db);
                                            // Verifica fisica (PING):
                                            // query minimale sul server PostGIS
        if (!query.exec("SELECT 1;"))
        {
                                            // Se la query fallisce vuol dire che
                                            // la connessione è "appesa" o interrotta
            return false;
        }

        return true;
    }

#include <QRegularExpression>
#include <QSqlDatabase>
#include <QDebug>

//#define MAAS_POSTGIS_CONN_STRING "Host=localhost;Port=5432;Username=postgres;Password=postgres;Database=RentalCars"

    bool TDataBanker::connectLocalDb(const QString& connString)
    {
                                            // Regex con gruppi catturanti nominati (?<nome>...)
                                            // e flag CaseInsensitiveOption
        static const QRegularExpression regex(
            R"(^\s*Host=(?<host>[^;]+);\s*Port=(?<port>\d{1,5});\s*Username=(?<user>[^;]+);\s*Password=(?<pass>[^;]*);\s*Database=(?<db>[^;]+)\s*;?\s*$)",
            QRegularExpression::CaseInsensitiveOption
        );

        QRegularExpressionMatch match = regex.match(connString);

                                            // Check sintassi della stringa
        if (!match.hasMatch()) {
            qWarning() << "Errore: Formato connection string non valido!";
            return false;
        }
                                            // Estrazione valori
        QString host = match.captured("host").trimmed();
        QString user = match.captured("user").trimmed();
                                            // nessun trimmed() sulla password
                                            // per preservare spazi intenzionali
        QString pass = match.captured("pass");
        QString dbName = match.captured("db").trimmed();

                                            // Check validita' della prote
        bool portOk = false;
        int port = match.captured("port").toInt(&portOk);
        if (!portOk || port < 1 || port > 65535) {
            qWarning() << "Errore: Numero di porta non valido:" << match.captured("port");
            return false;
        }

                                            // Connessione QT
        if (QSqlDatabase::contains(m_strConnectionName)) {
            QSqlDatabase::removeDatabase(m_strConnectionName);
        }

        QSqlDatabase db = QSqlDatabase::addDatabase("QPSQL", m_strConnectionName);
        db.setHostName(host);
        db.setPort(port);
        db.setDatabaseName(dbName);
        db.setUserName(user);
        db.setPassword(pass);

        return db.open();
    }


    bool TDataBanker::connectLocalDb(const QString& host, int port, const QString& dbName, const QString& user, const QString& pass)
    {
                                            // Rimuove una vecchia istanza omonima per evitare
                                            // conflitti di sovrascrittura nel registro di Qt
        if (QSqlDatabase::contains(m_strConnectionName)) {
            QSqlDatabase::removeDatabase(m_strConnectionName);
        }

        QSqlDatabase db = QSqlDatabase::addDatabase("QPSQL", m_strConnectionName);
        db.setHostName(host);
        db.setPort(port);
        db.setDatabaseName(dbName);
        db.setUserName(user);
        db.setPassword(pass);

        bool bOk = db.open();

        if (!bOk)
        {
            QString errText = db.lastError().text();
            PRINT(QString("[QtSql Error]: %1").arg(errText).toUtf8().constData());
        }

        return bOk;
    }


    void TDataBanker::disconnectLocalDb()
    {
        if (m_db.isOpen())
        {
            m_db.close();
        }

        QSqlDatabase::removeDatabase(m_strConnectionName);
    }

    QString TDataBanker::LoadWaysNetwork()
    {
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

        if (!db.isOpen()) {
            qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
            return QString();
        }

        QSqlQuery query(db);
                                            // Query in formato Raw String Literal (R"()")
                                            // per poter gestire anche i caratteri speciali
        query.prepare(R"(
            SELECT jsonb_build_object(
                'type',     'FeatureCollection',
                'features', jsonb_agg(features.feature)
            )::text
            FROM (
                SELECT jsonb_build_object(
                    'type',       'Feature',
                    'id',         MIN(id), -- ID rappresentativo del gruppo di segmenti uniti
                    'geometry',   ST_AsGeoJSON(ST_Transform((ST_Dump(ST_LineMerge(ST_Union(geom_way)))).geom, 3857))::jsonb,
                    'properties', jsonb_build_object(
                        'nome',       COALESCE(osm_name, 'Via senza nome'),
                        'lunghezza',  SUM(length_m) -- Somma delle lunghezze di tutti i segmenti uniti
                    )
                ) AS feature
                FROM ways
                WHERE geom_way IS NOT NULL
                AND tag_id IN (101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 123, 124, 125, 401)
                GROUP BY COALESCE(osm_name, 'Via senza nome') -- Raggruppa i segmenti che condividono lo stesso nome
                ) features;
            )");

        if (!query.exec())
        {
            qWarning() << "Errore esecuzione query PostGIS [" << m_strConnectionName << "]:"
                << query.lastError().text();
            return QString();
        }

        if (query.next())
        {
            return query.value(0).toString();
        }

        return QString();
    }

    QString TDataBanker::LoadBusLinesNetwork()
    {
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

        if (!db.isOpen()) {
            qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
            return QString();
        }

        QSqlQuery query(db);

        query.prepare(R"(
        SELECT jsonb_build_object(
            'type',     'FeatureCollection',
            'features', jsonb_agg(features.feature)
        )::text
        FROM (
            SELECT jsonb_build_object(
                'type',       'Feature',
                'id',         row_number() OVER (),
                'geometry',   ST_AsGeoJSON(ST_Transform((ST_Dump(route)).geom, 3857))::jsonb,
                'properties', jsonb_build_object(
                    'shape_id',   shape_id,
                    'route_id',   COALESCE(route_id, ''),
                    'short_name', COALESCE(short_name, ''),
                    'long_name',  COALESCE(long_name, '')
                )
            ) AS feature
            FROM amtab_busroute
            WHERE route IS NOT NULL
        ) features;
    )");

        if (!query.exec()) {
            qWarning() << "Errore esecuzione query PostGIS [" << m_strConnectionName << "]:"
                << query.lastError().text();
            return QString();
        }

        if (query.next()) {
            return query.value(0).toString();
        }

        return QString();
    }


    QString TDataBanker::LoadVehicles(const QString& vehicleType)
    {
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

        if (!db.isOpen()) {
            qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
            return QString();
        }

        QSqlQuery query(db);

        query.prepare(R"(
        SELECT jsonb_build_object(
            'type',     'FeatureCollection',
            'features', COALESCE(jsonb_agg(features.feature), '[]'::jsonb)
        )::text
        FROM (
            SELECT jsonb_build_object(
                'type',       'Feature',
                'id',         id,
                'geometry',   ST_AsGeoJSON(ST_Transform(location, 3857))::jsonb,
                'properties', jsonb_build_object(
                    'vehicle_type',  vehicle_type,
                    'license_plate', TRIM(license_plate),
                    'is_available',     is_available,
                    'hourly_rate',   hourly_rate::float8
                )
            ) AS feature
            FROM vehicles
            WHERE location IS NOT NULL
              AND vehicle_type = :vtype
        ) features;
    )");

        query.bindValue(":vtype", vehicleType);

        if (!query.exec())
        {
            PRINT(QString::asprintf("Errore esecuzione query PostGIS LoadVehicles [ %s ] , %s",
                qUtf8Printable(m_strConnectionName), qUtf8Printable(query.lastError().text())));

            return QString();
        }

        if (query.next())
        {
            return query.value(0).toString();
        }

        return QString();
    }

    // Chiamata REST verso i singoli Docker Container Django (es. porta 8001, 8002...)
    void TDataBanker::queryVerticalService(enServiceType serviceType, enApiEndpoint apiEndpoint,
        const QString& baseUrl, const QString& endpoint)
    {
        QUrl url(baseUrl + endpoint);
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

        QNetworkReply* reply = m_pNetworkManager->get(request);

        connect(reply, &QNetworkReply::finished, this,
            [this, reply, serviceType, apiEndpoint]()
            {
                if (reply->error() == QNetworkReply::NoError)
                {
                    emit verticalServiceResult(serviceType, apiEndpoint, QString::fromUtf8(reply->readAll()));
                }
                else {
                    emit networkError(reply->errorString());
                }
                reply->deleteLater();
            });
    }

    QString TDataBanker::LoadBusStops()
    {
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

        if (!db.isOpen()) {
            qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
            return QString();
        }

        QSqlQuery query(db);

        query.prepare(R"(
        SELECT jsonb_build_object(
            'type',     'FeatureCollection',
            'features', COALESCE(jsonb_agg(features.feature), '[]'::jsonb)
        )::text
        FROM (
            SELECT jsonb_build_object(
                'type',       'Feature',
                'id',         COALESCE(stop_id_int, 0),
                'geometry',   ST_AsGeoJSON(ST_Transform(pos, 3857))::jsonb,
                'properties', jsonb_build_object(
                    'stop_id_int',  COALESCE(stop_id_int, -1),
                    'stop_id',   stop_id,
                    'name',      COALESCE(name, 'Fermata senza nome'),
                    'stop_code', COALESCE(stop_code, '')
                )
            ) AS feature
            FROM amtab_busstop
            WHERE pos IS NOT NULL
        ) features;
    )");

        if (!query.exec())
        {
            qWarning() << "Errore esecuzione query PostGIS [" << m_strConnectionName << "]:"
                << query.lastError().text();
            return QString();
        }

        if (query.next())
        {
            return query.value(0).toString();
        }

        return QString();
    }

    QString TDataBanker::GetNearestBusStop(double lat, double lon)
    {
        QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);

        if (!db.isOpen()) {
            qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
            return QString();
        }

        QSqlQuery query(db);

                                            // operatore <-> (KNN) per l'indice spaziale
        query.prepare(R"(
        SELECT jsonb_build_object(
            'type',       'Feature',
            'id',         COALESCE(stop_id_int, 0),
            'geometry',   ST_AsGeoJSON(ST_Transform(pos, 3857))::jsonb,
            'properties', jsonb_build_object(
                'stop_id',      stop_id,
                'stop_id_int',  COALESCE(stop_id_int, -1),
                'nme',         COALESCE(name, 'Fermata senza nome'),
                'stop_code',    COALESCE(stop_code, ''),
                'distanza_m',   ROUND(ST_Distance(
                                    ST_Transform(pos, 3857),
                                    ST_Transform(ST_SetSRID(ST_MakePoint(:lon, :lat), 4326), 3857)
                                )::numeric, 1)
            )
        )::text
        FROM amtab_busstop
        WHERE pos IS NOT NULL
        ORDER BY pos <-> ST_Transform(ST_SetSRID(ST_MakePoint(:lon, :lat), 4326), ST_SRID(pos))
        LIMIT 1;
    )");

        query.bindValue(":lon", lon);
        query.bindValue(":lat", lat);

        if (!query.exec())
        {
            qWarning() << "Errore esecuzione queryNearestBusStop PostGIS [" << m_strConnectionName << "]:"
                << query.lastError().text();
            return QString();
        }

        if (query.next())
        {
            return query.value(0).toString();
        }

        return QString();
    }

    QString TDataBanker::generateRouteInstructions(const QStringList& streetsSequence, double totalDistance)
    {
        int distInt = static_cast<int>(totalDistance);
        QString voiceText;

        if (streetsSequence.size() > 1) {
            voiceText = QString("Route details. Total distance: %1 meters. Start walking on %2")
                .arg(distInt)
                .arg(streetsSequence.first());

            if (streetsSequence.size() > 2) {
                QStringList middleStreets = streetsSequence.mid(1, streetsSequence.size() - 2);
                voiceText += QString(", then cross %1").arg(middleStreets.join(", then cross "));
            }

            voiceText += QString(", and finally turn towards your destination on %1. The vehicle is nearby.")
                .arg(streetsSequence.last());
        }
        else if (streetsSequence.size() == 1) {
            voiceText = QString("Very short route. Go straight on %1 for about %2 meters to reach the vehicle.")
                .arg(streetsSequence.first())
                .arg(distInt);
        }
        else {
            voiceText = QString("The vehicle is about %1 meters away. Follow the blue line displayed on the map.")
                .arg(distInt);
        }

        return voiceText;
    }

QString TDataBanker::GetRoute(double startLat, double startLon, double endLat, double endLon)
{
    auto makeJsonError = [](const QString& errorMsg) -> QString {
        nlohmann::json errObj;
        errObj["error"] = errorMsg.toStdString();
        return QString::fromStdString(errObj.dump());
        };

    if (qIsNaN(startLat) || qIsNaN(startLon) || qIsNaN(endLat) || qIsNaN(endLon) ||
        startLat < -90.0 || startLat > 90.0 || endLat < -90.0 || endLat > 90.0 ||
        startLon < -180.0 || startLon > 180.0 || endLon < -180.0 || endLon > 180.0)
    {
        return makeJsonError("Invalid coordinate format");
    }

    QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);
    if (!db.isOpen()) {
        qWarning() << "Errore TDataBanker [" << m_strConnectionName << "]: Database non aperto.";
        return makeJsonError("Internal server routing error: Database closed");
    }

    QSqlQuery queryNodes(db);
    queryNodes.prepare(R"(
        SELECT 
            (SELECT id FROM ways_vertices_pgr 
             ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(:start_lon, :start_lat), 4326) LIMIT 1) AS start_node,
            (SELECT id FROM ways_vertices_pgr 
             ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(:end_lon, :end_lat), 4326) LIMIT 1) AS end_node;
    )");

    queryNodes.bindValue(":start_lon", startLon);
    queryNodes.bindValue(":start_lat", startLat);
    queryNodes.bindValue(":end_lon", endLon);
    queryNodes.bindValue(":end_lat", endLat);

    if (!queryNodes.exec()) {
        qWarning() << "Errore GetRoute (find_nodes) [" << m_strConnectionName << "]:" << queryNodes.lastError().text();
        return makeJsonError("Internal server routing error: " + queryNodes.lastError().text());
    }

    if (!queryNodes.next() || queryNodes.value("start_node").isNull() || queryNodes.value("end_node").isNull()) {
        return makeJsonError("Unable to snap positions to the road network");
    }

    qlonglong startNode = queryNodes.value("start_node").toLongLong();
    qlonglong endNode = queryNodes.value("end_node").toLongLong();

    QSqlQuery queryRouting(db);

    // Estraiamo ogni arco già orientato nel verso di percorrenza (ST_Reverse se percorso da target a source)
    // e in formato GeoJSON completo (mantiene tutte le curve intermedie della strada)
    QString sqlRouting = QString(R"(
        SELECT 
            w.osm_name AS street_name,
            w.length_m AS segment_length,
            ST_AsGeoJSON(
                CASE 
                    WHEN path.node = w.source THEN w.geom_way 
                    ELSE ST_Reverse(w.geom_way) 
                END
            ) AS edge_geojson
        FROM pgr_dijkstra(
            'SELECT id, source, target, length_m AS cost, length_m AS reverse_cost FROM ways',
            %1::bigint, %2::bigint, directed := false
        ) AS path
        JOIN ways w ON path.edge = w.id
        ORDER BY path.seq;
    )").arg(startNode).arg(endNode);

    if (!queryRouting.exec(sqlRouting)) {
        qWarning() << "Errore GetRoute (pgr_dijkstra) [" << m_strConnectionName << "]:" << queryRouting.lastError().text();
        return makeJsonError("Internal server routing error: " + queryRouting.lastError().text());
    }

                                            // Struttura temporanea di supporto per aggregare
                                            // a valle gli archi consecutivi della stessa strada
    struct GroupedStreet {
        QString name;
        double distance = 0.0;
        nlohmann::json coords = nlohmann::json::array(); // Array di [lon, lat]
    };

    QVector<GroupedStreet> groupedSteps;
    nlohmann::json globalCoordinatesList = nlohmann::json::array();
    QStringList streetsSequence;
    double totalDistance = 0.0;
    bool hasRows = false;

    while (queryRouting.next()) {
        hasRows = true;

        QString rawName = queryRouting.value("street_name").toString().trimmed();
        QString actualName = rawName.isEmpty() ? "Strada senza nome" : rawName;
        double segmentLength = queryRouting.value("segment_length").toDouble();
        std::string edgeGeoJsonStr = queryRouting.value("edge_geojson").toString().toStdString();

        if (segmentLength > 0.0) {
            totalDistance += segmentLength;
        }

                                            // Parse delle coordinate [lon, lat] del singolo arco PostGIS
        nlohmann::json edgeCoords = nlohmann::json::array();
        try {
            nlohmann::json edgeObj = nlohmann::json::parse(edgeGeoJsonStr);
            if (edgeObj.contains("coordinates") && edgeObj["coordinates"].is_array()) {
                edgeCoords = edgeObj["coordinates"];
            }
        }
        catch (...) {
            qWarning() << "[GetRoute] Errore parsing GeoJSON arco su:" << actualName;
        }

                                            // Raggruppamento a valle: se la strada è
                                            // la stessa dell'arco precedente allora accodiamo
        if (groupedSteps.isEmpty() || groupedSteps.last().name != actualName) {
            GroupedStreet newStep;
            newStep.name = actualName;
            newStep.distance = (segmentLength > 0.0) ? segmentLength : 0.0;
            newStep.coords = edgeCoords;
            groupedSteps.append(newStep);

            streetsSequence.append(actualName);
        }
        else {
            GroupedStreet& currentStep = groupedSteps.last();
            if (segmentLength > 0.0) {
                currentStep.distance += segmentLength;
            }
                                            // Accoda i vertici evitando di duplicare
                                            // il punto di giunzione tra due archi consecutivi
            for (size_t i = 0; i < edgeCoords.size(); ++i) {
                if (i == 0 && !currentStep.coords.empty() && currentStep.coords.back() == edgeCoords[0]) {
                    continue;
                }
                currentStep.coords.push_back(edgeCoords[i]);
            }
        }
    }

    if (!hasRows || groupedSteps.isEmpty()) {
        return makeJsonError("No routing path available between the selected points");
    }

                                            // Chiudiamo l'ultimo tratto sul punto
                                            // esatto di destinazione (endLon, endLat)
    groupedSteps.last().coords.push_back({ endLon, endLat });

                                            // Costruiamo l'array JSON "steps" (1 elemento = 1
                                            // strada = 1 polilinea GeoJSON = 1 frase TTS)
    nlohmann::json stepsJsonArray = nlohmann::json::array();

    for (int i = 0; i < groupedSteps.size(); ++i) {
        const GroupedStreet& step = groupedSteps[i];
        int roundedStepDist = qRound(step.distance);

        QString stepInstruction;
        if (i == 0) {
            stepInstruction = QString("Parti su %1 e prosegui per %2 metri.")
                .arg(step.name).arg(roundedStepDist);
        }
        else if (i == groupedSteps.size() - 1) {
            stepInstruction = QString("Imbocca %1 per %2 metri fino a destinazione.")
                .arg(step.name).arg(roundedStepDist);
        }
        else {
            stepInstruction = QString("Prosegui su %1 per %2 metri.")
                .arg(step.name).arg(roundedStepDist);
        }

                                            // Costruiamo una LineString GeoJSON
                                            // standard pronta per TUtils::DrawRoutes
        nlohmann::json lineStringGeoJson;
        lineStringGeoJson["type"] = "LineString";
        lineStringGeoJson["coordinates"] = step.coords;

        nlohmann::json stepObj;
        stepObj["step_index"] = i;
        stepObj["street_name"] = step.name.toStdString();
        stepObj["distance_meters"] = std::round(step.distance * 10.0) / 10.0;
        stepObj["instruction"] = stepInstruction.toStdString();
        stepObj["geometry"] = lineStringGeoJson;

        stepsJsonArray.push_back(stepObj);

                                            // Popoliamo anche globalCoordinatesList per retrocompatibilità
        for (const auto& pt : step.coords) {
            if (pt.is_array() && pt.size() >= 2) {
                if (!globalCoordinatesList.empty() &&
                    globalCoordinatesList.back()["lon"] == pt[0] &&
                    globalCoordinatesList.back()["lat"] == pt[1]) {
                    continue;
                }
                globalCoordinatesList.push_back({ { "lon", pt[0] },{ "lat", pt[1] } });
            }
        }
    }

    QString routeText = generateRouteInstructions(streetsSequence, totalDistance);
    double roundedDistance = std::round(totalDistance * 10.0) / 10.0;

    nlohmann::json responsePayload;
    responsePayload["steps"] = stepsJsonArray;
    responsePayload["coordinates"] = globalCoordinatesList;
    responsePayload["voice_instructions"] = routeText.toStdString();
    responsePayload["distance_meters"] = roundedDistance;

    return QString::fromStdString(responsePayload.dump());
}


QString TDataBanker::GetIntermodalRoute(
    double startLat, double startLon, double endLat, double endLon,
    const QString& scootersGeoJson, const QString& bikesGeoJson, const QString& carsGeoJson,
    bool allowBus, double bufferMeters)
{
    auto makeJsonError = [](const QString& errorMsg) -> QString {
            nlohmann::json errObj;
            errObj["error"] = errorMsg.toStdString();
            return QString::fromStdString(errObj.dump());
        };

    QSqlDatabase db = QSqlDatabase::database(m_strConnectionName);
    if (!db.isOpen()) {
        return makeJsonError("Database PostGIS non aperto.");
    }
                                            // Calcola il percorso pedonale base
                                            // per ottenere la polilinea del corridoio
    QString baseWalkJsonStr = GetRoute(startLat, startLon, endLat, endLon);

    nlohmann::json baseWalkJson = nlohmann::json::parse(baseWalkJsonStr.toStdString(), nullptr, false);

    if (baseWalkJson.is_discarded() || baseWalkJson.contains("error") || !baseWalkJson.contains("coordinates"))
    {
        return makeJsonError("Impossibile calcolare la dorsale pedonale base per il buffer.");
    }

    QStringList wktPts;
    for (const auto& pt : baseWalkJson["coordinates"])
    {
        if (pt.contains("lon") && pt.contains("lat"))
        {
            wktPts << QString("%1 %2")
                .arg(pt["lon"].get<double>(), 0, 'f', 7)
                .arg(pt["lat"].get<double>(), 0, 'f', 7);
        }
    }
    if (wktPts.size() < 2) {
        return baseWalkJsonStr;
    }

    QString baseLineWkt = QString("LINESTRING(%1)").arg(wktPts.join(", "));

    nlohmann::json rawVehicles = nlohmann::json::array();

    int syntheticVehId = 1;

    auto appendAvailableFleet = [&](const QString& geoJsonStr,
        const std::string& vehType, double defaultUnlockEur, double defaultHourlyEur)
    {
        if (geoJsonStr.trimmed().isEmpty()) return;

        nlohmann::json root = nlohmann::json::parse(geoJsonStr.toStdString(), nullptr, false);
        if (root.is_discarded() || !root.contains("features") || !root["features"].is_array()) return;

        for (const auto& feat : root["features"] )
        {
            if (!feat.contains("geometry") || !feat["geometry"].is_object()) continue;
        
            const auto& geom = feat["geometry"];
            if (geom.value("type", "") != "Point" || !geom.contains("coordinates")) continue;
            
            const auto& coords = geom["coordinates"];
            if (!coords.is_array() || coords.size() < 2) continue;

            bool isAvailable = true;
            std::string plate = "";
            double hourlyRate = defaultHourlyEur;
            double unlockCost = defaultUnlockEur;

            if (feat.contains("properties") && feat["properties"].is_object())
            {
                const auto& props = feat["properties"];
                isAvailable = props.value("is_available", true);
                plate = props.value("license_plate", "");

                if (props.contains("hourly_rate")) {
                    if (props["hourly_rate"].is_number()) {
                        hourlyRate = props["hourly_rate"].get<double>();
                    }
                    else if (props["hourly_rate"].is_string()) {
                        try { hourlyRate = std::stod(props["hourly_rate"].get<std::string>()); }
                        catch (...) {}
                    }
                }

                if (props.contains("unlock_cost")) {
                    if (props["unlock_cost"].is_number()) {
                        unlockCost = props["unlock_cost"].get<double>();
                    }
                    else if (props["unlock_cost"].is_string()) {
                        try { unlockCost = std::stod(props["unlock_cost"].get<std::string>()); }
                        catch (...) {}
                    }
                }
            }

            if (!isAvailable) continue;

            nlohmann::json vObj;

            vObj["id"] = syntheticVehId++;
            vObj["type"] = vehType;
            vObj["plate"] = plate;
            vObj["lon"] = coords[0].get<double>();
            vObj["lat"] = coords[1].get<double>();
            vObj["unlock_cost"] = unlockCost;
            vObj["hourly_rate"] = hourlyRate;

            rawVehicles.push_back(vObj);
        }
    };

    appendAvailableFleet(scootersGeoJson, "SCOOTER", 1.00, 12.00);
    appendAvailableFleet(bikesGeoJson, "BIKE", 0.50, 9.00);
    appendAvailableFleet(carsGeoJson, "CAR", 2.00, 18.00);
    
                                            // Singola spatial query PostGIS.
                                            // Considera solo i veicoli entro 'bufferMeters'
                                            // dal corridoio tra partenza e destinazione
    QString candidateVehiclesJsonStr = "[]";
    if (!rawVehicles.empty() && bufferMeters > 0.0)
    {
        QSqlQuery qBuf(db);

        qBuf.prepare(R"(
            WITH corridor AS (
                SELECT
                    ST_GeogFromText(:line_wkt) AS geog,
                    ST_SetSRID(ST_MakePoint(:orig_lon, :orig_lat), 4326)::geography AS orig_geog
            )
            SELECT COALESCE(jsonb_agg(v), '[]'::jsonb)::text
            FROM jsonb_array_elements(:raw_vehicles::jsonb) AS v
            CROSS JOIN corridor c
            WHERE ST_DWithin(
                    c.geog,
                    ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326)::geography,
                    :buffer_m
                  )
               OR ST_DWithin(
                    c.orig_geog,
                    ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326)::geography,
                    :origin_radius_m
       );
        )");

        qBuf.bindValue(":line_wkt", baseLineWkt);
        qBuf.bindValue(":orig_lon", startLon);
        qBuf.bindValue(":orig_lat", startLat);
        qBuf.bindValue(":raw_vehicles", QString::fromStdString(rawVehicles.dump()));
        qBuf.bindValue(":buffer_m", bufferMeters);
        qBuf.bindValue(":origin_radius_m", std::max(bufferMeters, 400.0));

        if (qBuf.exec() && qBuf.next()) {
            candidateVehiclesJsonStr = qBuf.value(0).toString();
        }
    }

    QString vehiclesJsonEscaped = candidateVehiclesJsonStr;
    vehiclesJsonEscaped.replace("'", "''");
    QString baseLineWktEscaped = baseLineWkt;
    baseLineWktEscaped.replace("'", "''");
    QString allowBusStr = allowBus ? "true" : "false";
    double busBufferMeters = std::max(bufferMeters, 350.0);

                                            // Query intermodale CTE in memoria
                                            // con geometria reale della linea AMTAB
    QString sqlIntermodal = QString(
        R"(
        WITH
        params AS (
         SELECT
         %1::float8 AS orig_lon, %2::float8 AS orig_lat,
         %3::float8 AS dest_lon, %4::float8 AS dest_lat,
         %5::boolean AS allow_bus,
         %6::float8 AS bus_buffer_m,
         '%7'::text AS corridor_wkt,
         '%8'::jsonb AS vehicles_json
        ),
        walkable_vertices AS (
         SELECT DISTINCT v.id, v.geom_vertex
         FROM public.ways_vertices_pgr v
         JOIN public.ways w ON (v.id = w.source OR v.id = w.target)
         WHERE w.tag_id NOT IN (101, 102, 103, 104, 105)
           AND w.length_m > 0
        ),
        endpoints AS (
         SELECT
         (SELECT id FROM walkable_vertices ORDER BY geom_vertex <-> 
        ST_SetSRID(ST_MakePoint(p.orig_lon, p.orig_lat), 4326) LIMIT 1) AS start_node,
         (SELECT id FROM walkable_vertices ORDER BY geom_vertex <-> 
        ST_SetSRID(ST_MakePoint(p.dest_lon, p.dest_lat), 4326) LIMIT 1) AS end_node
         FROM params p
        ),
        amtab_rep_trips AS (
         SELECT DISTINCT ON (t.route_id, COALESCE(t.direction_id, 0))
         t.trip_id, t.route_id
         FROM public.amtab_trip t
         JOIN public.amtab_stoptime st ON st.trip_id = t.trip_id
         CROSS JOIN params p
         WHERE p.allow_bus = true
         GROUP BY t.trip_id, t.route_id, t.direction_id
         ORDER BY t.route_id, COALESCE(t.direction_id, 0), COUNT(st.id) DESC, t.trip_id
        ),
        stoptime_rn AS (
         SELECT st.id AS stoptime_id, ROW_NUMBER() OVER (ORDER BY st.id)::bigint AS rn
         FROM amtab_rep_trips rt
         JOIN public.amtab_stoptime st ON st.trip_id = rt.trip_id
        ),
        dijkstra_res AS (
         SELECT d.*, LEAD(d.node) OVER (ORDER BY d.seq) AS next_node
         FROM pgr_dijkstra(
         $sql$
         WITH
         params AS (
         SELECT
         %5::boolean AS allow_bus,
         %6::float8 AS bus_buffer_m,
         '%7'::text AS corridor_wkt,
         120.0::float8 AS vot_sec_per_eur,
         1.30::float8 AS speed_walk_ms,
         5.00::float8 AS speed_scooter_ms,
         5.20::float8 AS speed_bike_ms,
         1.00::float8 AS car_time_factor,
         5.50::float8 AS speed_bus_ms,
         20.0::float8 AS bus_dwell_sec,
         20.0::float8 AS t_unlock_micromobility,
         15.0::float8 AS t_park_micromobility,
         60.0::float8 AS t_unlock_car,
         90.0::float8 AS t_park_car,
         60.0::float8 AS penalty_transfer_sec,
         180.0::float8 AS cost_board_amtab,
         15.0::float8 AS cost_alight_amtab,
         '%8'::jsonb AS vehicles_json
         ),
         corridor AS (
         SELECT ST_GeogFromText(p.corridor_wkt) AS geog FROM params p
         ),
         fleet_flags AS (
         SELECT
         BOOL_OR(UPPER(v->>'type') = 'SCOOTER') AS has_scooter,
         BOOL_OR(UPPER(v->>'type') = 'BIKE') AS has_bike,
         BOOL_OR(UPPER(v->>'type') = 'CAR') AS has_car,
         COALESCE(AVG((v->>'hourly_rate')::float8) FILTER (WHERE 
        UPPER(v->>'type') = 'SCOOTER'), 12.0) AS scooter_hr,
         COALESCE(AVG((v->>'hourly_rate')::float8) FILTER (WHERE 
        UPPER(v->>'type') = 'BIKE'), 9.0) AS bike_hr,
         COALESCE(AVG((v->>'hourly_rate')::float8) FILTER (WHERE 
        UPPER(v->>'type') = 'CAR'), 18.0) AS car_hr
         FROM params p LEFT JOIN LATERAL jsonb_array_elements(p.vehicles_json) v 
        ON true
         ),
         walkable_vertices AS (
         SELECT DISTINCT v.id, v.geom_vertex
         FROM public.ways_vertices_pgr v
         JOIN public.ways w ON (v.id = w.source OR v.id = w.target)
         WHERE w.tag_id NOT IN (101, 102, 103, 104, 105)
           AND w.length_m > 0
         ),
         micromobility_vertices AS (
         SELECT DISTINCT v.id, v.geom_vertex
         FROM public.ways_vertices_pgr v
         JOIN public.ways w ON (v.id = w.source OR v.id = w.target)
         WHERE w.tag_id NOT IN (101, 102, 103, 104, 105, 122)
           AND w.length_m > 0
         ),
         car_vertices AS (
         SELECT DISTINCT v.id, v.geom_vertex
         FROM public.ways_vertices_pgr v
         JOIN public.ways w ON (v.id = w.source OR v.id = w.target)
         WHERE w.tag_id NOT IN (114, 117, 118, 119, 120, 122)
           AND w.length_m > 0
           AND (w.cost_s > 0 OR w.reverse_cost_s > 0)
         ),
         e_walk AS (
         SELECT w.id::bigint AS id, w.source::bigint AS source, w.target::bigint 
        AS target,
         (w.length_m / p.speed_walk_ms)::float8 AS cost,
         (w.length_m / p.speed_walk_ms)::float8 AS reverse_cost
         FROM public.ways w CROSS JOIN params p
         WHERE w.tag_id NOT IN (101, 102, 103, 104, 105) AND w.length_m > 0
         ),
         e_scooter AS (
         SELECT (10000000::bigint + w.id)::bigint AS id,
         (10000000::bigint + w.source)::bigint AS source,
         (10000000::bigint + w.target)::bigint AS target,
         CASE WHEN w.one_way = -1 THEN -1.0 ELSE ((w.length_m / 
        p.speed_scooter_ms) * (1.0 + (p.vot_sec_per_eur * (r.scooter_hr / 3600.0)))) 
        END::float8 AS cost,
         CASE WHEN w.one_way = 1 THEN -1.0 ELSE ((w.length_m / 
        p.speed_scooter_ms) * (1.0 + (p.vot_sec_per_eur * (r.scooter_hr / 3600.0)))) 
        END::float8 AS reverse_cost
         FROM public.ways w CROSS JOIN params p CROSS JOIN fleet_flags r
         WHERE COALESCE(r.has_scooter, false) = true AND w.tag_id NOT IN (101, 
        102, 103, 104, 105, 122) AND w.length_m > 0
         ),
         e_bike AS (
         SELECT (20000000::bigint + w.id)::bigint AS id,
         (20000000::bigint + w.source)::bigint AS source,
         (20000000::bigint + w.target)::bigint AS target,
         CASE WHEN w.one_way = -1 THEN -1.0 ELSE ((w.length_m / 
        p.speed_bike_ms) * (1.0 + (p.vot_sec_per_eur * (r.bike_hr / 3600.0)))) 
        END::float8 AS cost,
         CASE WHEN w.one_way = 1 THEN -1.0 ELSE ((w.length_m / 
        p.speed_bike_ms) * (1.0 + (p.vot_sec_per_eur * (r.bike_hr / 3600.0)))) END::float8 
        AS reverse_cost
         FROM public.ways w CROSS JOIN params p CROSS JOIN fleet_flags r
         WHERE COALESCE(r.has_bike, false) = true AND w.tag_id NOT IN (101, 102, 
        103, 104, 105, 122) AND w.length_m > 0
         ),
         e_car AS (
         SELECT (30000000::bigint + w.id)::bigint AS id,
         (30000000::bigint + w.source)::bigint AS source,
         (30000000::bigint + w.target)::bigint AS target,
         CASE WHEN w.cost_s <= 0 THEN -1.0 ELSE (w.cost_s * 
        p.car_time_factor * (1.0 + (p.vot_sec_per_eur * (r.car_hr / 3600.0)))) END::float8 
        AS cost,
         CASE WHEN w.reverse_cost_s <= 0 THEN -1.0 ELSE (w.reverse_cost_s 
        * p.car_time_factor * (1.0 + (p.vot_sec_per_eur * (r.car_hr / 3600.0)))) END::float8
        AS reverse_cost
         FROM public.ways w CROSS JOIN params p CROSS JOIN fleet_flags r
         WHERE COALESCE(r.has_car, false) = true AND w.tag_id NOT IN (114, 117, 
        118, 119, 120, 122) AND w.length_m > 0
         ),
         amtab_rep_trips AS (
         SELECT DISTINCT ON (t.route_id, COALESCE(t.direction_id, 0)) t.trip_id
         FROM public.amtab_trip t
         JOIN public.amtab_stoptime st ON st.trip_id = t.trip_id
         CROSS JOIN params p
         WHERE p.allow_bus = true
         GROUP BY t.trip_id, t.route_id, t.direction_id
         ORDER BY t.route_id, COALESCE(t.direction_id, 0), COUNT(st.id) DESC, 
        t.trip_id
         ),
         stoptime_rn AS (
         SELECT st.id AS stoptime_id, ROW_NUMBER() OVER (ORDER BY st.id)::bigint 
        AS rn
         FROM amtab_rep_trips rt
         JOIN public.amtab_stoptime st ON st.trip_id = rt.trip_id
         ),
         amtab_corridor_trips AS (
         SELECT DISTINCT st.trip_id
         FROM amtab_rep_trips rt
         JOIN public.amtab_stoptime st ON st.trip_id = rt.trip_id
         JOIN public.amtab_busstop s ON s.stop_id = st.stop_id
         CROSS JOIN params p
         CROSS JOIN corridor c
         WHERE p.allow_bus = true
         AND s.pos IS NOT NULL
         AND ST_DWithin(c.geog, s.pos::geography, p.bus_buffer_m)
         ),
         amtab_snapped_stops AS (
         SELECT DISTINCT s.stop_id, s.pos, v.id::bigint AS walk_node_id
         FROM amtab_corridor_trips ct
         JOIN public.amtab_stoptime st ON st.trip_id = ct.trip_id
         JOIN public.amtab_busstop s ON s.stop_id = st.stop_id
         CROSS JOIN LATERAL (
         SELECT id FROM walkable_vertices ORDER BY geom_vertex <-> 
        s.pos LIMIT 1
         ) v
         WHERE s.pos IS NOT NULL
         ),
         amtab_ordered_stops AS (
         SELECT
         sr.rn, ss.walk_node_id, ss.pos AS stop_geom,
         (40000000::bigint + sr.rn)::bigint AS bus_node_id,
         LEAD(40000000::bigint + sr.rn) OVER (PARTITION BY st.trip_id ORDER 
        BY st.stop_sequence, st.id) AS next_bus_node_id,
         LEAD(ss.pos) OVER (PARTITION BY st.trip_id ORDER BY 
        st.stop_sequence, st.id) AS next_stop_geom
         FROM amtab_corridor_trips ct
         JOIN public.amtab_stoptime st ON st.trip_id = ct.trip_id
         JOIN stoptime_rn sr ON sr.stoptime_id = st.id
         JOIN amtab_snapped_stops ss ON ss.stop_id = st.stop_id
         ),
         e_amtab AS (
         SELECT (40000000::bigint + o.rn)::bigint AS id, o.bus_node_id AS source,
        o.next_bus_node_id AS target,
         ((ST_Distance(o.stop_geom::geography, 
        o.next_stop_geom::geography) * 1.25 / p.speed_bus_ms) + p.bus_dwell_sec)::float8 AS 
        cost, -1.0::float8 AS reverse_cost
         FROM amtab_ordered_stops o CROSS JOIN params p WHERE o.next_bus_node_id 
        IS NOT NULL
         UNION ALL
         SELECT (50000000::bigint + o.rn)::bigint AS id, o.walk_node_id AS 
        source, o.bus_node_id AS target, p.cost_board_amtab, -1.0::float8
         FROM amtab_ordered_stops o CROSS JOIN params p
         UNION ALL
         SELECT (60000000::bigint + o.rn)::bigint AS id, o.bus_node_id AS source,
        o.walk_node_id AS target, p.cost_alight_amtab, -1.0::float8
         FROM amtab_ordered_stops o CROSS JOIN params p
         ),
         snapped_vehicles AS (
         SELECT 
           (v->>'id')::bigint AS veh_id, 
           UPPER(v->>'type')::text AS veh_type, 
           (v->>'unlock_cost')::float8 AS unlock_cost, 
           nw.id::bigint AS walk_node_id,
           CASE UPPER(v->>'type')
             WHEN 'CAR' THEN nc.id::bigint
             ELSE nm.id::bigint
           END AS mode_node_id
         FROM params p, jsonb_array_elements(p.vehicles_json) v
         CROSS JOIN LATERAL (
           SELECT id FROM walkable_vertices 
           ORDER BY geom_vertex <-> ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326) 
           LIMIT 1
         ) nw
         LEFT JOIN LATERAL (
           SELECT id FROM micromobility_vertices 
           ORDER BY geom_vertex <-> ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326) 
           LIMIT 1
         ) nm ON UPPER(v->>'type') IN ('SCOOTER', 'BIKE')
         LEFT JOIN LATERAL (
           SELECT id FROM car_vertices 
           ORDER BY geom_vertex <-> ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326) 
           LIMIT 1
         ) nc ON UPPER(v->>'type') = 'CAR'
         ),
         e_transfers AS (
         SELECT (70000000::bigint + sv.veh_id)::bigint AS id, sv.walk_node_id AS 
        source,
         CASE sv.veh_type
         WHEN 'SCOOTER' THEN 10000000::bigint + sv.mode_node_id
         WHEN 'BIKE' THEN 20000000::bigint + sv.mode_node_id
         WHEN 'CAR' THEN 30000000::bigint + sv.mode_node_id
         END::bigint AS target,
         (CASE sv.veh_type WHEN 'CAR' THEN p.t_unlock_car ELSE 
        p.t_unlock_micromobility END + (p.vot_sec_per_eur * sv.unlock_cost) + 
        p.penalty_transfer_sec)::float8 AS cost,
         -1.0::float8 AS reverse_cost
         FROM snapped_vehicles sv CROSS JOIN params p
         WHERE sv.mode_node_id IS NOT NULL
         UNION ALL
         SELECT (80000000::bigint + v.id)::bigint, (10000000::bigint + 
        v.id)::bigint, v.id::bigint, p.t_park_micromobility, -1.0::float8 FROM 
        walkable_vertices v CROSS JOIN params p CROSS JOIN fleet_flags r WHERE 
        COALESCE(r.has_scooter, false) = true
         UNION ALL
         SELECT (90000000::bigint + v.id)::bigint, (20000000::bigint + 
        v.id)::bigint, v.id::bigint, p.t_park_micromobility, -1.0::float8 FROM 
        walkable_vertices v CROSS JOIN params p CROSS JOIN fleet_flags r WHERE 
        COALESCE(r.has_bike, false) = true
         UNION ALL
         SELECT (100000000::bigint + v.id)::bigint, (30000000::bigint + 
        v.id)::bigint, v.id::bigint, p.t_park_car, -1.0::float8 FROM 
        walkable_vertices v CROSS JOIN params p CROSS JOIN fleet_flags r WHERE 
        COALESCE(r.has_car, false) = true
         )
         SELECT id, source, target, cost, reverse_cost FROM e_walk
         UNION ALL SELECT id, source, target, cost, reverse_cost FROM e_scooter
         UNION ALL SELECT id, source, target, cost, reverse_cost FROM e_bike
         UNION ALL SELECT id, source, target, cost, reverse_cost FROM e_car
         UNION ALL SELECT id, source, target, cost, reverse_cost FROM e_amtab
         UNION ALL SELECT id, source, target, cost, reverse_cost FROM e_transfers
         $sql$,
         (SELECT start_node FROM endpoints),
         (SELECT end_node FROM endpoints),
         directed := true
         ) d WHERE d.edge <> -1
        ),
        amtab_lookup AS (
         WITH used_bus_edges AS (
         SELECT DISTINCT
         CASE
         WHEN d.edge < 50000000::bigint THEN d.edge - 40000000::bigint
         WHEN d.edge < 60000000::bigint THEN d.edge - 50000000::bigint
         ELSE d.edge - 60000000::bigint
         END AS rn
         FROM dijkstra_res d
         WHERE d.edge BETWEEN 40000000::bigint AND 69999999::bigint
         )
         SELECT
         sr.rn,
         COALESCE(NULLIF(TRIM(TRAILING '/' FROM TRIM(t.route_id)), ''), 
        t.route_id::text) AS line_name,
         s.name AS stop_name,
         s.pos AS stop_geom,
         nxt.next_stop_name,
         nxt.next_stop_geom,
         CASE
         WHEN br.route IS NOT NULL AND GeometryType(ST_LineMerge(br.route)) = 
        'LINESTRING'
         AND s.pos IS NOT NULL AND nxt.next_stop_geom IS NOT NULL THEN
         CASE
         WHEN ST_LineLocatePoint(ST_LineMerge(br.route), s.pos) <= 
        ST_LineLocatePoint(ST_LineMerge(br.route), nxt.next_stop_geom) THEN
         ST_LineSubstring(ST_LineMerge(br.route), 
        ST_LineLocatePoint(ST_LineMerge(br.route), s.pos), 
        ST_LineLocatePoint(ST_LineMerge(br.route), nxt.next_stop_geom))
         ELSE
         ST_Reverse(ST_LineSubstring(ST_LineMerge(br.route), 
        ST_LineLocatePoint(ST_LineMerge(br.route), nxt.next_stop_geom), 
        ST_LineLocatePoint(ST_LineMerge(br.route), s.pos)))
         END
         WHEN s.pos IS NOT NULL AND nxt.next_stop_geom IS NOT NULL THEN
         ST_MakeLine(s.pos, nxt.next_stop_geom)
         ELSE NULL
         END AS bus_segment_geom
         FROM used_bus_edges u
         JOIN stoptime_rn sr ON sr.rn = u.rn
         JOIN public.amtab_stoptime st ON st.id = sr.stoptime_id
         JOIN public.amtab_trip t ON t.trip_id = st.trip_id
         LEFT JOIN LATERAL (
         SELECT route
         FROM public.amtab_busroute
         WHERE shape_id = t.shape_id
         ORDER BY id
         LIMIT 1
         ) br ON true
         LEFT JOIN public.amtab_busstop s ON s.stop_id = st.stop_id
         LEFT JOIN LATERAL (
         SELECT s2.name AS next_stop_name, s2.pos AS next_stop_geom
         FROM public.amtab_stoptime st2
         JOIN public.amtab_busstop s2 ON s2.stop_id = st2.stop_id
         WHERE st2.trip_id = st.trip_id
         AND (st2.stop_sequence > st.stop_sequence OR (st2.stop_sequence = 
        st.stop_sequence AND st2.id > st.id))
         ORDER BY st2.stop_sequence, st2.id
         LIMIT 1
         ) nxt ON true
        ),
        vehicles_lookup AS (
         SELECT DISTINCT ON ((v->>'id')::bigint)
         (v->>'id')::bigint AS veh_id,
         UPPER(v->>'type')::text AS veh_type,
         (v->>'plate')::text AS plate,
         COALESCE((v->>'unlock_cost')::float8, 0.0) AS unlock_cost,
         COALESCE((v->>'hourly_rate')::float8, CASE UPPER(v->>'type') WHEN 'SCOOTER' THEN 12.0 WHEN 'BIKE' THEN 9.0 ELSE 18.0 END) AS hourly_rate,
         ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326) AS veh_geom
         FROM params p, jsonb_array_elements(p.vehicles_json) v
         ORDER BY (v->>'id')::bigint
        ),
        raw_steps AS (
         SELECT DISTINCT ON (d.seq)
         d.seq,
         CASE
         WHEN d.edge < 10000000::bigint THEN 'WALK'
         WHEN d.edge < 20000000::bigint THEN 'SCOOTER'
         WHEN d.edge < 30000000::bigint THEN 'BIKE'
         WHEN d.edge < 40000000::bigint THEN 'CAR'
         WHEN d.edge < 50000000::bigint THEN 'BUS'
         WHEN d.edge < 60000000::bigint THEN 'TRANSFER_BOARD_BUS'
         WHEN d.edge < 70000000::bigint THEN 'TRANSFER_ALIGHT_BUS'
         WHEN d.edge < 80000000::bigint THEN 'TRANSFER_PICKUP_' || COALESCE(vl.veh_type, 'VEHICLE')
         WHEN d.edge < 90000000::bigint THEN 'TRANSFER_DROPOFF_SCOOTER'
         WHEN d.edge < 100000000::bigint THEN 'TRANSFER_DROPOFF_BIKE'
         ELSE 'TRANSFER_DROPOFF_CAR'
         END AS mode,
         CASE
         WHEN d.edge < 10000000::bigint THEN COALESCE(NULLIF(w.osm_name, ''), 'Tratto stradale')
         WHEN d.edge < 20000000::bigint THEN COALESCE(NULLIF(w.osm_name, ''), 'Tratto in monopattino')
         WHEN d.edge < 30000000::bigint THEN COALESCE(NULLIF(w.osm_name, ''), 'Tratto in bici')
         WHEN d.edge < 40000000::bigint THEN COALESCE(NULLIF(w.osm_name, ''), 'Tratto in auto')
         WHEN d.edge < 50000000::bigint THEN format('Linea AMTAB %s: %s -> %s', COALESCE(al.line_name, '?'), COALESCE(al.stop_name, '?'), COALESCE(al.next_stop_name, '?'))
         WHEN d.edge < 60000000::bigint THEN format('Salita Linea %s presso %s', COALESCE(al.line_name, '?'), COALESCE(al.stop_name, '?'))
         WHEN d.edge < 70000000::bigint THEN format('Discesa Linea %s presso %s', COALESCE(al.line_name, '?'), COALESCE(al.stop_name, '?'))
         WHEN d.edge < 80000000::bigint THEN format('Noleggio %s %s (sblocco %s €)', vl.veh_type, vl.plate, to_char(vl.unlock_cost, 'FM999990.00'))
         ELSE 'Rilascio mezzo (free-floating)'
         END AS label,
         COALESCE(CASE WHEN d.edge < 40000000::bigint THEN w.length_m WHEN d.edge < 50000000::bigint THEN COALESCE(ST_Length(al.bus_segment_geom::geography), ST_Distance(al.stop_geom::geography, al.next_stop_geom::geography) * 1.25) ELSE 0.0 END, 0.0) AS distance_m,
         d.cost AS generalized_cost_sec,
         CASE
         WHEN d.edge < 10000000::bigint THEN w.length_m / 1.30
         WHEN d.edge < 20000000::bigint THEN w.length_m / 5.00
         WHEN d.edge < 30000000::bigint THEN w.length_m / 5.20
         WHEN d.edge < 40000000::bigint THEN GREATEST(w.cost_s, w.reverse_cost_s)
         WHEN d.edge < 50000000::bigint THEN (COALESCE(ST_Length(al.bus_segment_geom::geography), ST_Distance(al.stop_geom::geography, al.next_stop_geom::geography) * 1.25) / 5.50) + 20.0
         ELSE 0.0
         END AS real_step_sec,
         vl.veh_id AS pickup_veh_id, vl.plate AS pickup_plate, vl.unlock_cost AS pickup_unlock_cost, vl.hourly_rate AS pickup_hourly_rate,
         al.line_name AS bus_line, al.stop_name AS bus_stop, al.next_stop_name AS bus_next_stop,
         ST_AsGeoJSON(
         CASE
         WHEN d.edge < 40000000::bigint THEN CASE WHEN (d.node - (d.node / 10000000::bigint) * 10000000::bigint) = w.source THEN w.geom_way ELSE ST_Reverse(w.geom_way) END
         WHEN d.edge < 50000000::bigint THEN COALESCE(al.bus_segment_geom, ST_MakeLine(al.stop_geom, al.next_stop_geom))
         WHEN d.edge < 60000000::bigint THEN ST_MakeLine(v.geom_vertex, al.stop_geom)
         WHEN d.edge < 70000000::bigint THEN ST_MakeLine(al.stop_geom, v.geom_vertex)
         WHEN d.edge < 80000000::bigint THEN ST_MakeLine(v.geom_vertex, vl.veh_geom)
         ELSE ST_MakeLine(v.geom_vertex, ST_Translate(v.geom_vertex, 0.00001, 0.00001))
         END
         ) AS edge_geojson
         FROM dijkstra_res d
         LEFT JOIN public.ways w ON d.edge < 40000000::bigint AND w.id = (CASE WHEN d.edge < 10000000::bigint THEN d.edge WHEN d.edge < 20000000::bigint THEN d.edge - 10000000::bigint WHEN d.edge < 30000000::bigint THEN d.edge - 20000000::bigint ELSE d.edge - 30000000::bigint END)
         LEFT JOIN amtab_lookup al ON d.edge BETWEEN 40000000::bigint AND 69999999::bigint AND al.rn = (CASE WHEN d.edge < 50000000::bigint THEN d.edge - 40000000::bigint WHEN d.edge < 60000000::bigint THEN d.edge - 50000000::bigint ELSE d.edge - 60000000::bigint END)
         LEFT JOIN vehicles_lookup vl ON d.edge BETWEEN 70000000::bigint AND 79999999::bigint AND vl.veh_id = (d.edge - 70000000::bigint)
         LEFT JOIN public.ways_vertices_pgr v ON d.edge >= 50000000::bigint AND v.id = (CASE WHEN d.edge < 60000000::bigint THEN d.node WHEN d.edge < 70000000::bigint THEN d.next_node WHEN d.edge < 80000000::bigint THEN d.node WHEN d.edge < 90000000::bigint THEN d.edge - 80000000::bigint WHEN d.edge < 100000000::bigint THEN d.edge - 90000000::bigint ELSE d.edge - 100000000::bigint END)
         ORDER BY d.seq
        ),
        grouped_steps AS (
         SELECT *,
         SUM(CASE WHEN mode LIKE 'TRANSFER_%' OR seq = 1 THEN 1 ELSE 0 END) OVER (ORDER BY seq) AS raw_group_id,
         COUNT(pickup_veh_id) OVER (ORDER BY seq) AS rental_session_id
         FROM raw_steps
        ),
        steps_with_leg AS (
         SELECT
         seq, mode, label, distance_m, generalized_cost_sec, real_step_sec, edge_geojson AS edge_geojson_text, edge_geojson::jsonb AS edge_geojson_jsonb,
         DENSE_RANK() OVER (ORDER BY raw_group_id)::int AS leg_id,
         CASE WHEN mode IN ('SCOOTER', 'BIKE', 'CAR') OR mode LIKE 'TRANSFER_PICKUP_%' OR mode LIKE 'TRANSFER_DROPOFF_%'
              THEN FIRST_VALUE(pickup_veh_id) OVER (PARTITION BY rental_session_id ORDER BY seq) ELSE NULL END AS active_veh_id,
         CASE WHEN mode IN ('SCOOTER', 'BIKE', 'CAR') OR mode LIKE 'TRANSFER_PICKUP_%' OR mode LIKE 'TRANSFER_DROPOFF_%'
              THEN FIRST_VALUE(pickup_plate) OVER (PARTITION BY rental_session_id ORDER BY seq) ELSE NULL END AS active_plate
         FROM grouped_steps
        ),
        leg_summaries AS (
         SELECT
         DENSE_RANK() OVER (ORDER BY raw_group_id)::int AS leg_id,
         MAX(mode) FILTER (WHERE mode NOT LIKE 'TRANSFER_%') AS leg_mode,
         MAX(MAX(pickup_veh_id)) OVER (PARTITION BY rental_session_id) AS vehicle_id,
         MAX(MAX(pickup_plate)) OVER (PARTITION BY rental_session_id) AS vehicle_plate,
         COALESCE(MAX(MAX(pickup_unlock_cost)) OVER (PARTITION BY rental_session_id), 0.0) AS unlock_cost_eur,
         COALESCE(MAX(MAX(pickup_hourly_rate)) OVER (PARTITION BY rental_session_id), 0.0) AS hourly_rate_eur,
         (ARRAY_AGG(bus_line ORDER BY seq) FILTER (WHERE mode = 'BUS')) AS bus_line,
         (ARRAY_AGG(bus_stop ORDER BY seq) FILTER (WHERE mode = 'BUS')) AS bus_board_stop,
         (ARRAY_AGG(bus_next_stop ORDER BY seq DESC) FILTER (WHERE mode = 'BUS')) AS bus_alight_stop,
         ROUND(SUM(distance_m)::numeric, 1)::float8 AS leg_distance_m,
         ROUND(SUM(real_step_sec)::numeric, 1)::float8 AS leg_duration_sec
         FROM grouped_steps
         GROUP BY raw_group_id, rental_session_id
        ),
        enriched_legs AS (
         SELECT
         leg_id, leg_mode AS mode,
         CASE WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN vehicle_id ELSE NULL END AS vehicle_id,
         CASE WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN vehicle_plate ELSE NULL END AS plate,
         bus_line, bus_board_stop, bus_alight_stop,
         leg_distance_m AS distance_m,
         leg_duration_sec AS duration_sec,
         CASE WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN ROUND(unlock_cost_eur::numeric, 2)::float8 ELSE 0.00::float8 END AS unlock_cost_eur,
         CASE WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN ROUND(hourly_rate_eur::numeric, 2)::float8 ELSE 0.00::float8 END AS hourly_rate_eur,
         CASE WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN ROUND(((leg_duration_sec / 3600.0) * hourly_rate_eur)::numeric, 2)::float8 ELSE 0.00::float8 END AS time_cost_eur,
         CASE
           WHEN leg_mode IN ('SCOOTER', 'BIKE', 'CAR') THEN ROUND((unlock_cost_eur + (leg_duration_sec / 3600.0) * hourly_rate_eur)::numeric, 2)::float8
           WHEN leg_mode = 'BUS' THEN 1.00::float8
           ELSE 0.00::float8
         END AS total_leg_price_eur
         FROM leg_summaries
         WHERE leg_mode IS NOT NULL
        ),
        json_outputs AS (
         SELECT
           jsonb_build_object(
             'type', 'FeatureCollection',
             'features', COALESCE((
               SELECT jsonb_agg(
                 jsonb_build_object(
                   'type', 'Feature', 'id', seq, 'geometry', edge_geojson_jsonb,
                   'properties', jsonb_build_object(
                     'seq', seq, 'leg_id', leg_id, 'mode', mode, 'label', label,
                     'distance_m', ROUND(distance_m::numeric, 1)::float8,
                     'duration_sec', ROUND(real_step_sec::numeric, 1)::float8,
                     'generalized_cost_sec', ROUND(generalized_cost_sec::numeric, 1)::float8,
                     'vehicle_id', active_veh_id, 'plate', active_plate
                   )
                 ) ORDER BY seq
               ) FROM steps_with_leg
             ), '[]'::jsonb)
           )::text AS route_geojson,
           jsonb_build_object(
             'vehicles_to_rent', COALESCE((
               SELECT jsonb_agg(
                 jsonb_build_object(
                   'leg_id', leg_id, 'type', mode, 'vehicle_id', vehicle_id, 'plate', plate,
                   'distance_m', distance_m, 'duration_sec', duration_sec, 'duration_min', ROUND((duration_sec / 60.0)::numeric, 1)::float8,
                   'unlock_cost_eur', unlock_cost_eur, 'hourly_rate_eur', hourly_rate_eur,
                   'time_cost_eur', time_cost_eur, 'total_price_eur', total_leg_price_eur
                 ) ORDER BY leg_id
               ) FROM enriched_legs WHERE mode IN ('SCOOTER', 'BIKE', 'CAR')
             ), '[]'::jsonb),
             'bus_tickets', COALESCE((
               SELECT jsonb_agg(
                 jsonb_build_object(
                   'leg_id', leg_id, 'line', bus_line, 'board_stop', bus_board_stop, 'alight_stop', bus_alight_stop,
                   'distance_m', distance_m, 'duration_sec', duration_sec, 'ticket_price_eur', total_leg_price_eur
                 ) ORDER BY leg_id
               ) FROM enriched_legs WHERE mode = 'BUS'
             ), '[]'::jsonb),
             'counts_by_type', jsonb_build_object(
               'SCOOTER', COALESCE((SELECT COUNT(*)::int FROM enriched_legs WHERE mode = 'SCOOTER'), 0),
               'BIKE', COALESCE((SELECT COUNT(*)::int FROM enriched_legs WHERE mode = 'BIKE'), 0),
               'CAR', COALESCE((SELECT COUNT(*)::int FROM enriched_legs WHERE mode = 'CAR'), 0),
               'BUS_TICKETS', COALESCE((SELECT COUNT(*)::int FROM enriched_legs WHERE mode = 'BUS'), 0)
             )
           )::text AS rentals_summary_json,
           jsonb_build_object(
             'total_distance_m', COALESCE((SELECT ROUND(SUM(distance_m)::numeric, 1)::float8 FROM enriched_legs), 0.0),
             'total_walk_distance_m', COALESCE((SELECT ROUND(SUM(distance_m)::numeric, 1)::float8 FROM enriched_legs WHERE mode = 'WALK'), 0.0),
             'total_duration_sec', COALESCE((SELECT ROUND(SUM(duration_sec)::numeric, 1)::float8 FROM enriched_legs), 0.0),
             'total_duration_min', COALESCE((SELECT ROUND((SUM(duration_sec) / 60.0)::numeric, 1)::float8 FROM enriched_legs), 0.0),
             'total_price_eur', COALESCE((SELECT ROUND(SUM(total_leg_price_eur)::numeric, 2)::float8 FROM enriched_legs), 0.0),
             'total_legs', COALESCE((SELECT COUNT(*)::int FROM enriched_legs), 0)
           )::text AS trip_totals_json
        )
        SELECT
         s.seq,
         s.mode,
         s.label,
         s.distance_m,
         s.generalized_cost_sec,
         s.edge_geojson_text AS edge_geojson,
         j.route_geojson,
         j.rentals_summary_json,
         j.trip_totals_json
        FROM steps_with_leg s
        CROSS JOIN json_outputs j
        ORDER BY s.seq;
        )"
    ).arg(startLon, 0, 'f', 7).arg(startLat, 0, 'f', 7)
    .arg(endLon, 0, 'f', 7).arg(endLat, 0, 'f', 7)
    .arg(allowBusStr).arg(busBufferMeters, 0, 'f', 1)
    .arg(baseLineWktEscaped).arg(vehiclesJsonEscaped);

    QSqlQuery queryRouting(db);

    if (!queryRouting.exec(sqlIntermodal))
    {
        return makeJsonError("Errore GetIntermodalRoute: " + queryRouting.lastError().text());
    }

    struct IntermodalStep {
        QString mode;
        QString label;
        double distance = 0.0;
        double durationSec = 0.0;
        nlohmann::json coords = nlohmann::json::array();
    };

    QVector<IntermodalStep> groupedSteps;
    nlohmann::json globalCoordinatesList = nlohmann::json::array();
    double totalDistance = 0.0, totalCostSec = 0.0;

    while (queryRouting.next())
    {
        QString mode = queryRouting.value("mode").toString();
        QString label = queryRouting.value("label").toString();
        double distM = queryRouting.value("distance_m").toDouble();
        double costSec = queryRouting.value("generalized_cost_sec").toDouble();
        std::string geoStr = queryRouting.value("edge_geojson").toString().toStdString();
        totalDistance += distM;
        totalCostSec += costSec;

        nlohmann::json edgeCoords = nlohmann::json::array();
        nlohmann::json edgeObj = nlohmann::json::parse(geoStr, nullptr, false);
        if (!edgeObj.is_discarded() && edgeObj.contains("coordinates") && edgeObj["coordinates"].is_array()) edgeCoords = edgeObj["coordinates"];

        bool isTransfer = mode.startsWith("TRANSFER_");

        if (!isTransfer && !groupedSteps.isEmpty()
            && groupedSteps.last().mode == mode && groupedSteps.last().label == label)
        {
            groupedSteps.last().distance += distM;
            groupedSteps.last().durationSec += costSec;

            for (size_t i = 0; i < edgeCoords.size(); ++i)
            {
                if (i == 0 && !groupedSteps.last().coords.empty()
                    && groupedSteps.last().coords.back() == edgeCoords[i])
                {
                    continue;
                }

                groupedSteps.last().coords.push_back(edgeCoords[i]);
            }
        }
        else
        {
            groupedSteps.append({ mode, label, distM, costSec, edgeCoords });
        }
    }

    if (groupedSteps.isEmpty()) return makeJsonError("Nessun percorso intermodale trovato.");

    nlohmann::json stepsJsonArray = nlohmann::json::array();
    
    for (int i = 0; i < groupedSteps.size(); ++i)
    {
        const auto& st = groupedSteps[i];
        int distInt = qRound(st.distance);
    
        QString instr = (st.mode == "WALK") ? QString("A piedi su %1 per %2 metri.").arg(st.label).arg(distInt)
            : (st.mode == "SCOOTER") ? QString("In monopattino su %1 per %2 metri.").arg(st.label).arg(distInt)
            : (st.mode == "BIKE") ? QString("In bicicletta su %1 per %2 metri.").arg(st.label).arg(distInt)
            : (st.mode == "CAR") ? QString("In auto su %1 per %2 metri.").arg(st.label).arg(distInt)
            : (st.label + ".");

        nlohmann::json lineGeom = { { "type", "LineString" },{ "coordinates", st.coords } };

        stepsJsonArray.push_back({
            { "step_index", i },
            { "mode", st.mode.toStdString() },
            { "street_name", st.label.toStdString() },
            { "distance_meters", std::round(st.distance * 10.0) / 10.0 },
            { "duration_sec", std::round(st.durationSec * 10.0) / 10.0 },
            { "instruction", instr.toStdString() },
            { "geometry", lineGeom }
        });

        for (const auto& pt : st.coords)
        {
            if (pt.is_array() && pt.size() >= 2)
            {
                globalCoordinatesList.push_back({ { "lon", pt[0] },{ "lat", pt[1] } });
            }
        }
    }

    nlohmann::json responsePayload = {
        { "steps", stepsJsonArray },
        { "coordinates", globalCoordinatesList },
        { "distance_meters", std::round(totalDistance * 10.0) / 10.0 },
        { "total_cost_sec", std::round(totalCostSec * 10.0) / 10.0 }
    };

    return QString::fromStdString(responsePayload.dump());
}


} // namespace maas
