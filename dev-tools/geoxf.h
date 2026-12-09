// Copyright (c) 2026 Francesco Settembrini

#pragma once


namespace maas {

    void LonLatToWebMercator(double lon, double lat, double& outX, double& outY);
    void WebMercatorToLonLat(double x, double y, double& outLon, double& outLat);

    struct TGeoPoint2D {
        union {
            struct {
                double lon;
                double lat;
            };

            struct {
                double x;
                double y;
            };
        };

        explicit TGeoPoint2D() = default;
        explicit TGeoPoint2D(double X, double Y)
        {
            x = X;
            y = Y;
        }
    };

    class TGeoXf
    {
        private:
            double m_shiftX{ 0.0 };
            double m_shiftY{ 0.0 };

        public:
            TGeoXf() = default;

            // Definite nell'header: sono automaticamente inline e velocissime
            void SetFalseOrigin(double x, double y) {
                m_shiftX = x;
                m_shiftY = y;
            }

            void GetFalseOrigin(double &x, double &y)
            {
                x = m_shiftX;
                y = m_shiftY;
            }

            void Reset() {
                m_shiftX = 0.0;
                m_shiftY = 0.0;
            }

            void ToModelSpace(double epsgX, double epsgY, double layerZ,
                float& outX, float& outY, float& outZ) const
            {
                outX = static_cast<float>(epsgX - m_shiftX);
                outY = static_cast<float>(epsgY - m_shiftY);
                outZ = static_cast<float>(layerZ);
            }

            void ToWorldSpace(float modelX, float modelY, float modelZ,
                double& outEpsgX, double& outEpsgY, double& outLayerZ) const
            {
                outEpsgX = static_cast<double>(modelX) + m_shiftX;
                outEpsgY = static_cast<double>(modelY) + m_shiftY;
                outLayerZ = static_cast<double>(modelZ);
            }

    };


} // nsamespace maas
