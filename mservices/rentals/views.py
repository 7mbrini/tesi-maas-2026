# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render, redirect
from decimal import Decimal, InvalidOperation
from django.http import HttpResponse
from .forms import RentalsForm

import os
import psycopg2
from psycopg2.extras import RealDictCursor

from django.conf import settings

from vehicles.models import Vehicle


# =============================================================================
# Restituisce la connessione al database PosgreSQL (PostGIS)
# =============================================================================
def get_db_connection():
    db_config = settings.DATABASES['default']

    connection = psycopg2.connect(
        dbname=db_config['NAME'],
        user=db_config['USER'],
        password=db_config['PASSWORD'],
        host=db_config['HOST'],
        port=db_config['PORT'],
    )
    return connection


# =============================================================================
# Gestisce la richiesta di noleggio
# =============================================================================
def rentals_view(request):
    # Recuperiamo il tenant corrente per adattare la logica della View
    tenant = str(getattr(settings, 'TENANT_NAME', 'default')).strip().lower()

    if request.method == 'POST':

        form = RentalsForm(request.POST)

        raw_decimal_lat = request.POST.get('hidden_decimal_lat', '')
        raw_decimal_lon = request.POST.get('hidden_decimal_lon', '')

        decimal_lat_value = None
        decimal_lon_value = None
        backend_error = None

        try:
            user_lat = Decimal(raw_decimal_lat)
            user_lon = Decimal(raw_decimal_lon)

        except InvalidOperation:
            backend_error = "One of the hidden decimal values was invalid."

        if form.is_valid() and backend_error is None:

            buffer_radius = form.cleaned_data['buffer']

            # Leggiamo porte e posti con il metodo .get() impostando il valore di default a '0' ("any")
            # Questo evita il KeyError se siamo su bici o monopattini
            choice_seats = form.cleaned_data.get('listbox_seats', '0')
            choice_doors = form.cleaned_data.get('listbox_doors', '0')

            connection = None
            try:
                connection = get_db_connection()
                cursor = connection.cursor(cursor_factory=RealDictCursor)

                # Costruiamo la query base PostGIS
                spatial_query = """
                    SELECT 
                        id, 
                        license_plate,
                        doors,
                        seats,
                        hourly_rate,
                        range_km,
                        battery_percentage,
                        ST_X(location) AS lon,
                        ST_Y(location) AS lat, 
                        ST_Distance(
                            location::geography, 
                            ST_SetSRID(ST_MakePoint(%s, %s), 4326)::geography
                        ) AS distance_meters
                    FROM vehicles_vehicle
                    WHERE ST_DWithin(
                        location::geography, 
                        ST_SetSRID(ST_MakePoint(%s, %s), 4326)::geography, 
                        %s
                    )
                """

                # Aggiungiamo i filtri sulle specifiche fisiche dell'auto SOLO se siamo su RentalCars
                if tenant == 'rentalcars':
                    spatial_query += """
                        AND doors >= %s
                        AND seats >= %s
                    """
                    query_params = (
                        user_lon, user_lat, user_lon, user_lat, buffer_radius,
                        choice_doors, choice_seats, Vehicle.MIN_BATTERY_LEVEL
                    )
                else:
                    # Per bici e monopattini escludiamo i parametri di porte/posti
                    query_params = (
                        user_lon, user_lat, user_lon, user_lat, buffer_radius,
                        Vehicle.MIN_BATTERY_LEVEL
                    )

                # Clausole di chiusura comuni a tutti i tenant
                spatial_query += """
                    AND is_available = TRUE
                    AND is_out_of_service = FALSE                    
                    AND battery_percentage > %s
                    ORDER BY distance_meters ASC;
                """

                cursor.execute(spatial_query, query_params)
                selVehicles = cursor.fetchall()

                for vehicle in selVehicles:
                    range_km = vehicle.get('range_km', 0)
                    battery_perc = vehicle.get('battery_percentage', 100)
                    vehicle['available_range_km'] = int((range_km * battery_perc) / 100)

            except (Exception, psycopg2.Error) as error:
                print(f"Error while fetching spatial data: {error}")
                return render(request, 'rentals/rentals.html', {'form': form})

            finally:
                if connection:
                    cursor.close()
                    connection.close()

            userPos = {'lat': user_lat, 'lon': user_lon}
            context = {'form': form, 'selVehicles': selVehicles, 'userPos': userPos}

            return render(request, 'rentals/rentals.html', context)

        context = {'form': form, 'error': backend_error}
        return render(request, 'rentals/rentals.html', context)

    else:
        form = RentalsForm()

    return render(request, 'rentals/rentals.html', {'form': form})
