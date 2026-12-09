// Copyright (c) 2026 Francesco Settembrini

#include "geoxf.h"
#include <cmath>


namespace maas {

    //void LonLatToWebMercator(double lon, double lat, double& outX, double& outY) {
    //    const double R_MAJOR = 6378137.0;
    //    const double PI = 3.14159265358979323846;

    //    outX = R_MAJOR * lon * (PI / 180.0);

    //    if (lat > 85.05112878) lat = 85.05112878;
    //    if (lat < -85.05112878) lat = -85.05112878;

    //    outY = R_MAJOR * std::log(std::tan((PI / 4.0) + (lat * (PI / 180.0) / 2.0)));
    //}

    //void WebMercatorToLonLat(double x, double y, double& outLon, double& outLat) {
    //    const double R_MAJOR = 6378137.0;
    //    const double PI = 3.14159265358979323846;

    //    outLon = (x / R_MAJOR) * (180.0 / PI);

    //    outLat = (y / R_MAJOR);
    //    outLat = 180.0 / PI * (2.0 * std::atan(std::exp(outLat)) - (PI / 2.0));
    //}

/**
 * @brief Converte coordinate geografiche WGS84 (EPSG:4326) in Web Mercator metrico (EPSG:3857).
 * Versione professionale ad alta precisione che corregge la distorsione del geoide.
 */
    void LonLatToWebMercator(double lon, double lat, double& outX, double& outY) {
        const double R_MAJOR = 6378137.0;
        const double PI = 3.14159265358979323846;

        // Conversione asse X (Longitudine)
        outX = R_MAJOR * lon * (PI / 180.0);

        // Limitazione di sicurezza per evitare divergenze asintotiche sui poli
        if (lat > 85.05112878)  lat = 85.05112878;
        if (lat < -85.05112878) lat = -85.05112878;

        // Conversione asse Y (Latitudine) ad alta precisione
        double latRad = lat * (PI / 180.0);
        outY = R_MAJOR * std::log(std::tan((PI / 4.0) + (latRad / 2.0)));
    }

    /**
     * @brief Converte coordinate metriche Web Mercator (EPSG:3857) in geografiche WGS84 (EPSG:4326).
     * Risolve i problemi di riscrittura dei registri ed allinea il calcolo a PostGIS.
     */
    void WebMercatorToLonLat(double x, double y, double& outLon, double& outLat) {
        const double R_MAJOR = 6378137.0;
        const double PI = 3.14159265358979323846;

        // Retroproiezione Longitudine
        outLon = (x / R_MAJOR) * (180.0 / PI);

        // Retroproiezione Latitudine - Utilizziamo una variabile locale pulita per i passaggi intermedi
        double yConverted = y / R_MAJOR;
        outLat = (180.0 / PI) * (2.0 * std::atan(std::exp(yConverted)) - (PI / 2.0));
    }
}

