// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QString>


namespace maas {

    class TUserTag
    {
        public:
            virtual ~TUserTag() = default;
    };

    class TMarkerTag : public TUserTag
    {
        public:
            TMarkerTag(int id, const QString& name)
            {
                m_nId = id;
                m_strName = name;
            }

            virtual ~TMarkerTag() override = default;

            int getId() const { return m_nId; }
            const QString& getName() const { return m_strName; }
    
        private:
            int m_nId;
            QString m_strName;
    };

    class TWayTag : public TMarkerTag
    {
        public:
            TWayTag(int id, const QString& name, double length) : TMarkerTag(id, name)
            {
                m_length = length;
            }

            virtual ~TWayTag() override = default;

            double getLength() const { return m_length; }

        private:
            double m_length;      // Lunghezza calcolata del segmento in metri
    };

    class TVehicleTag : public TMarkerTag
    {
        public:
            TVehicleTag(int id,
                const QString& name,
                const QString& vehicleType,
                const QString& licensePlate,
                bool available,
                double hourlyRate)
                : TMarkerTag(id, name)
                , m_vehicleType(vehicleType)
                , m_licensePlate(licensePlate)
                , m_available(available)
                , m_hourlyRate(hourlyRate)
            {
            }

            virtual ~TVehicleTag() override = default;

            const QString& getVehicleType() const { return m_vehicleType; }
            const QString& getLicensePlate() const { return m_licensePlate; }
            bool           isAvailable() const { return m_available; }
            double         getHourlyRate() const { return m_hourlyRate; }

        private:
            QString m_vehicleType;
            QString m_licensePlate;
            bool    m_available;
            double  m_hourlyRate;
    };


} // namespace maas

