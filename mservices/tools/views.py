# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render
from django.http import HttpResponse
from django.urls import reverse
from django.http import HttpResponseRedirect
from django.db import connection

import os
import random
from django.contrib.gis.geos import Point
from django.contrib.auth.models import User

from django.conf import settings

from utils.logs import log_print

from vehicles.models import Vehicle


# =============================================================================
def tools_view(request):
    return render(request, "tools/tools.html")



# =============================================================================
# Genera intego random a 4 cifre e lo aggiunge ad una lista predefinita
# =============================================================================
def generate_unique_four_digit_id(target_list):
    while True:
                                            # genera un integer random tra 1000 and 9999 (incluso)
        new_id = random.randint(1000, 9999)

                                            # verifica per l'uncita' nella lista
        if new_id not in target_list:
            target_list.append(new_id)
            return new_id

# =============================================================================
# Genera intego random a 5 cifre e lo aggiunge ad una lista predefinita
# =============================================================================
def generate_unique_five_digit_id(target_list):
    while True:
                                            # genera un integer random tra 1000 and 9999 (incluso)
        new_id = random.randint(10000, 99999)

                                            # verifica per l'uncita' nella lista
        if new_id not in target_list:
            target_list.append(new_id)
            return new_id

# =============================================================================
# Genera in maniera random un punto geografico in un rettangolo assegnato
# =============================================================================
def generate_random_geopoint(bbox):

    min_lat = bbox[0]
    min_lon = bbox[1]
    max_lat = bbox[2]
    max_lon = bbox[3]

    random_latitude = random.uniform(min_lat, max_lat)
    random_longitude = random.uniform(min_lon, max_lon)

                                            # Crea un Point usando l'ordine (Lon, Lat)
                                            # Imposta il riferimento a srid=4326 WGS84 (GPS standard)
    random_point = Point(random_longitude, random_latitude, srid=4326)

    return random_point


# =============================================================================
# Riposiziona il punto (lat,lon) sul grafo stradale
# =============================================================================
def snap_to_road(lat, lon, radius_meters = 100):
    try:
                                            # Convertiamo i 100 metri in gradi
                                            # per adattarci all'indice spaziale esistente
                                            # 111000 metri = 1 grado nel nostro sistema. 100m = ~0.0009 gradi
        radius_degrees = radius_meters / 111000.0

        query = """
            SELECT 
                osm_name,
                ST_Y(ST_ClosestPoint(geom_way, ST_SetSRID(ST_Point(%s, %s), 4326))) AS snap_lat,
                ST_X(ST_ClosestPoint(geom_way, ST_SetSRID(ST_Point(%s, %s), 4326))) AS snap_lon,
                tag_id
            FROM ways
            WHERE ST_DWithin(
                geom_way, -- Rimosso il cast ::geography per ATTIVARE l'indice esistente!
                ST_SetSRID(ST_Point(%s, %s), 4326), 
                %s        -- Passiamo il raggio in gradi (radius_degrees)
            )
            ORDER BY geom_way <-> ST_SetSRID(ST_Point(%s, %s), 4326)
            LIMIT 1;
        """

        params = [
            lon, lat,  # Per ST_Y
            lon, lat,  # Per ST_X
            lon, lat, radius_degrees,  # Per ST_DWithin (Usa i gradi)
            lon, lat  # Per ORDER BY (Operatore KNN <-> velocissimo con l'indice)
        ]

        with connection.cursor() as cursor:
            cursor.execute(query, params)
            row = cursor.fetchone()

        if row:
            rclass = row[3]    # tag_id

            if (rclass > 11) and (rclass < 120) :
                return row[1], row[2]

        return None

    except Exception as e:
        log_print(str(e))
        return None


# =============================================================================
# Genera e restituisce una lista di autoveicoli con "snap" sulle strade vehiclerabili
# =============================================================================
def create_vehicles(nVehicles, bbox, snap=True, snap_radius=200, plates=None):

    tenant = str(getattr(settings, 'TENANT_NAME', 'default')).strip().lower()

    TENANT_PLATE_PREFIXES = {
        'rentalcars': 'BAC',
        'rentalbikes': 'BAB',
        'rentalscooters': 'BAS',
    }
    prefix = TENANT_PLATE_PREFIXES.get(tenant, 'BAX')  # 'BAX' o 'BA' come fallback di sicurezza

    vtype = {'rentalcars': 'car', 'rentalbikes': 'bike', 'rentalscooters': 'scooter'}.get(tenant, 'default')

    vehicleModels = [
        {'seats': 2, 'doors': 3, 'hourly_rate': 15.0, 'image': f'vehicle_images/{vtype}_01.jpg',
         'range_km': 100},
        {'seats': 2, 'doors': 3, 'hourly_rate': 15.0, 'image': f'vehicle_images/{vtype}_02.jpg',
         'range_km': 100},
        {'seats': 2, 'doors': 3, 'hourly_rate': 15.0, 'image': f'vehicle_images/{vtype}_03.jpg',
         'range_km': 100},
        {'seats': 4, 'doors': 5, 'hourly_rate': 20.0, 'image': f'vehicle_images/{vtype}_04.jpg',
         'range_km': 150},
        {'seats': 6, 'doors': 5, 'hourly_rate': 20.0, 'image': f'vehicle_images/{vtype}_05.jpg',
         'range_km': 150},
    ]

    counter = 0
    #plates = []
    if plates is None:
        plates = []



    while counter < nVehicles:
        randModel = vehicleModels[random.randint(0, len(vehicleModels)-1)]

        TheVehicle = Vehicle()

        #TheVehicle.license_plate = f'BAC{generate_unique_five_digit_id(plates)}'
        TheVehicle.license_plate = f'{prefix}{generate_unique_five_digit_id(plates)}'

        TheVehicle.seats = randModel['seats']
        TheVehicle.unlock_cost = 1.5
        TheVehicle.hourly_rate = randModel['hourly_rate']
        TheVehicle.doors = randModel['doors']
        TheVehicle.image = randModel['image']
        TheVehicle.range_km = randModel['range_km']
        TheVehicle.is_available = random.choice([True, False])
        TheVehicle.battery_percentage = random.randint(0, 100)

        pos = generate_random_geopoint(bbox)

                                            # se attivo lo "snap" posizione le auto sulle strade carrabili
        if snap == True :
            snapped_pos = snap_to_road(pos.y, pos.x, snap_radius)

            if snapped_pos:
                pos = Point(snapped_pos[1], snapped_pos[0], srid=4326)
            else:
                continue

        TheVehicle.location = pos
        TheVehicle.save()
        counter += 1


# =============================================================================
# Create a vechicles test database. Set o update the admin and test user
# =============================================================================
def tools_create_test_db(request):
    try:
        create_test_db()

    except Exception as e:
        log_print(f"An unexpected error occurred: {str(e)}")

    return HttpResponseRedirect(reverse('tools'))


# =============================================================================
#
# =============================================================================
def create_test_db():

    create_default_users()

    if settings.TENANT_NAME != "gogreen":

        # Bari bboxes
        outer_bbox = [41.090, 16.814, 41.140, 16.934]  # hinterland barese
        mid_bbox = [41.107, 16.848, 41.132, 16.899]  # intera area urbana
        inner_bbox = [41.111, 16.855, 41.125, 16.871]  # zona "murattiana"

        Vehicle.objects.all().delete()

        bSnap = True
        nMultiplier = 2
        plates = []

        create_vehicles(nVehicles=50 * nMultiplier, bbox=outer_bbox, snap=bSnap, plates=plates)
        create_vehicles(nVehicles=20 * nMultiplier, bbox=mid_bbox, snap=bSnap, plates=plates)
        create_vehicles(nVehicles=30 * nMultiplier, bbox=inner_bbox, snap=bSnap, plates=plates)


# =============================================================================
# Crea o resetta gli utenti Superuser, Staff, User, GoGreen
# =============================================================================
def create_default_users():
    # Configurazione e forzatura del Superuser (Admin)
    admin_user, created = User.objects.get_or_create(username='admin', defaults={'email': 'admin@email.com'})
    admin_user.set_password(os.environ.get('MAAS_ADMIN_PASS', 'admin'))
    admin_user.is_superuser = True
    admin_user.is_staff = True
    admin_user.save()

    # Configurazione e forzatura l'utente dello Staff
    staff_user, created = User.objects.get_or_create(username='staff', defaults={'email': 'staff@email.com'})
    staff_user.set_password(os.environ.get('MAAS_STAFF_PASS', 'staff'))
    staff_user.is_superuser = False
    staff_user.is_staff = True
    staff_user.save()

    # Configurazione e forzatura dell'utente generico di test (User)
    test_user, created = User.objects.get_or_create(username='user', defaults={'email': 'user@email.com'})
    test_user.set_password(os.environ.get('MAAS_USER_PASS', 'user'))
    test_user.is_superuser = False
    test_user.is_staff = False
    test_user.save()

    # Configurazione e forzatura dell'utente "speciale" GoGreen
    gogreen_user, created = User.objects.get_or_create(username='gogreen', defaults={'email': 'gogreen@email.com'})
    gogreen_user.set_password(os.environ.get('MAAS_GOGREEN_PASS', 'gogreen'))
    gogreen_user.is_superuser = False
    gogreen_user.is_staff = False
    gogreen_user.save()


