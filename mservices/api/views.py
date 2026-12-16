# Copyright (c) 2026 Francesco Settembrini

                                            # Libreria Standard Python
import io
import os
import re
import uuid
import base64
import json
import logging
from decimal import Decimal, InvalidOperation

                                            # Librerie di Terze Parti
import qrcode
import requests
import urllib3
import psycopg2
from psycopg2.extras import RealDictCursor
from geopy.geocoders import ArcGIS, Photon

                                            # Framework Django e Django REST Framework
from django.conf import settings
from django.shortcuts import render
from django.contrib.auth import authenticate
from django.contrib.auth.models import User
from django.core.exceptions import ObjectDoesNotExist
from django.core.mail import EmailMultiAlternatives
from django.core.serializers import serialize
from django.core.serializers.json import DjangoJSONEncoder
from django.db import connection as django_connection, transaction
from django.http import HttpResponse, JsonResponse
from django.views.decorators.csrf import csrf_exempt

from rest_framework import status
from rest_framework.permissions import AllowAny
from rest_framework.response import Response
from rest_framework.decorators import api_view, permission_classes

                                            # Moduli e Applicazioni Interni del Progetto
from payments.models import PaymentTransaction
from payments.views import send_confirmation_email
from rentals.models import Booking
from tools.views import snap_to_road
from utils.logs import log_clear, log_print
from vehicles.models import Vehicle
from django.db import connection as django_connection

                                            # Configurazione Logging e Sicurezza HTTP
urllib3.disable_warnings(urllib3.exceptions.InsecureRequestWarning)
logger = logging.getLogger(__name__)


PHOTON_URL = "https://photon.komoot.io/api/"
NOMINATIM_URL = "https://nominatim.openstreetmap.org/search"
PHOTON_REVERSE_URL = "https://photon.komoot.io/reverse"

if settings.DEBUG:
    VERTICAL_SERVICES = {
        'cars': 'http://rentalcars-web:8000',
        'bikes': 'http://rentalbikes-web:8000',
        'scooters': 'http://rentalscooters-web:8000',
    }
else:
    VERTICAL_SERVICES = {
        'cars': 'https://maas-rentalcars.francescosettembrini.it',
        'bikes': 'https://maas-rentalbikes.francescosettembrini.it',
        'scooters': 'https://maas-rentalscooters.francescosettembrini.it',
    }

# =============================================================================
# Endpoint API per validare le credenziali dell'utente MaaS.
# Riceve username e password via POST, verifica sul database nativo di Django
# e restituisce il JSON rafforzativo in caso di successo.
# =============================================================================
@csrf_exempt
def api_user_login(request):
    if request.method != 'POST':
        return JsonResponse({'status': 'error', 'message': 'Only POST method allowed'}, status=405)
    try:
        data = json.loads(request.body)
        username = data.get('username')
        password = data.get('password')

        if not username or not password:
            return JsonResponse({'status': 'error', 'message': 'Missing username or password'}, status=400)

                                            # Autenticazione nativa di Django: Verifica utente e password hashata sul DB
        user = authenticate(username=username, password=password)

        if user is not None:
            if user.is_active:
                print(f"[API LOGIN] Utente '{username}' autenticato con successo.")

                return JsonResponse({
                    'status': 'success',
                    'username': user.username
                }, status=200)
            else:
                return JsonResponse({'status': 'error', 'message': 'User account is disabled'}, status=403)
        else:
            print(f"[API LOGIN] Tentativo di login fallito per l'utente: '{username}'")
            return JsonResponse({'status': 'error', 'message': 'Invalid credentials'}, status=401)

    except json.JSONDecodeError:
        return JsonResponse({'status': 'error', 'message': 'Invalid JSON payload'}, status=400)
    except Exception as e:
        print(f"[API LOGIN] Errore interno: {str(e)}")
        return JsonResponse({'status': 'error', 'message': 'Internal server error'}, status=500)


# =============================================================================
# Restituisce la connessione al database integrato
# =============================================================================
def get_db_connection():
                                            # Se Django non ha ancora aperto la connessione
                                            # in questa richiesta, la forza ad aprirsi
    if django_connection.connection is None:
        django_connection.ensure_connection()

                                            # Restituisce l'oggetto psycopg2 nativo
                                            # (sottostante al wrapper di Django)
    return django_connection.connection


# =============================================================================
# API: Restituisce tutte le auto presenti nel database
# =============================================================================
def api_vehicles_get_all(request):

    geojson_data = {}

    try:
        vehicles = Vehicle.objects.all()

        geojson_data = serialize('geojson', vehicles,
            geometry_field = 'location',
            fields = ('license_plate', 'seats', 'hourly_rate', 'unlock_cost',
                'doors', 'range_km', 'is_available', 'location' )
        )

    except Exception:
        log_print("errore in: api_vehicles_get_all")

    return HttpResponse(geojson_data, content_type='application/json')


# =============================================================================
# API: Restituisce l'auto con la targa richiesta (Con Image Base64 per Tesi)
# =============================================================================
def api_vehicles_get_by_license_plate(request, license_plate):
    sel_vehicles = None
    connection = None

    try:
        connection = get_db_connection()
                                            # Usa RealDictCursor per ottenere il risultato come dizionario
        cursor = connection.cursor(cursor_factory=RealDictCursor)

        str_query = """
              SELECT 
                  id, 
                  license_plate,
                  doors,
                  seats,
                  hourly_rate,
                  range_km,
                  image,
                  ST_X(location) AS lon,
                  ST_Y(location) AS lat 
              FROM vehicles_vehicle
              WHERE license_plate = %s
          """
                                            # esegue la query
        cursor.execute(str_query, (str(license_plate),))

        sel_vehicles = cursor.fetchone()

                                            # Se il veicolo esiste converte il
                                            # file dell'immagine in stringa Base64
        if sel_vehicles:
            base64_image = ""
            image_filename = sel_vehicles.get('image')  # Recupera il percorso registrato sul DB

            if image_filename:
                                            # Compone il tracciato assoluto sul server
                                            # usando le configurazioni di MEDIA_ROOT
                image_path = os.path.join(settings.MEDIA_ROOT, str(image_filename))
                if os.path.exists(image_path):
                    try:
                        with open(image_path, "rb") as img_file:
                            base64_image = base64.b64encode(img_file.read()).decode('utf-8')
                    except Exception as img_err:
                        log_print(f"Error reading image file: {img_err}")

                                            # Aggiunge la chiave Base64 nel dizionario dei risultati
            sel_vehicles['image_base64'] = base64_image

                                            # Rimuove  il puntatore stringa nativo per non appesantire il JSON
            if 'image' in sel_vehicles:
                del sel_vehicles['image']

    except (Exception, psycopg2.Error) as error:
        log_print(f"Error while fetching spatial data: {error}")

    finally:
        if connection:
            cursor.close()

    return HttpResponse(
        json.dumps(sel_vehicles, indent=4, cls=DjangoJSONEncoder),
        content_type='application/json'
    )


# =============================================================================
# API: Restituisce tutte le auto che hanno numero di posti a sedere
# maggiore o uguale al valore richiesto
# =============================================================================
def api_vehicles_get_by_seats(request, seats):

    sel_vehicles = []
    connection = None

    #log_print(seats)
    #log_print(type(seats))

    try:
        connection = get_db_connection()
                                            # Usa RealDictCursor per ottenere il risultato come dizionario
        cursor = connection.cursor(cursor_factory=RealDictCursor)

        str_query = """
              SELECT 
                  id, 
                  license_plate,
                  doors,
                  seats,
                  hourly_rate,
                  range_km,
                  ST_X(location) AS lon,
                  ST_Y(location) AS lat 
              FROM vehicles_vehicle
              WHERE seats >= %s
          """
                                            # esegue la query
        cursor.execute(str_query, [seats])

        sel_vehicles = cursor.fetchall()

    except (Exception, psycopg2.Error) as error:
        log_print(f"Error while fetching spatial data: {error}")

    finally:
        if connection:
            cursor.close()

    return HttpResponse(
        json.dumps(sel_vehicles, indent=4, cls=DjangoJSONEncoder),
        content_type='application/json'
    )

# =============================================================================
# API: Restituisce tutte le auto che hanno numero di porte maggiore o uguale
#      al valore richiesto
# =============================================================================
def api_vehicles_get_by_doors(request, doors):

    sel_vehicles = []
    connection = None

    try:
        connection = get_db_connection()
                                            # Usa RealDictCursor per ottenere il risultato come dizionario
        cursor = connection.cursor(cursor_factory=RealDictCursor)

        str_query = """
              SELECT 
                  id, 
                  license_plate,
                  doors,
                  seats,
                  hourly_rate,
                  range_km,
                  ST_X(location) AS lon,
                  ST_Y(location) AS lat 
              FROM vehicles_vehicle
              WHERE doors >= %s
          """
                                            # esegue la query
        cursor.execute(str_query, (doors,))

        sel_vehicles = cursor.fetchall()

    except (Exception, psycopg2.Error) as error:
        log_print(f"Error while fetching spatial data: {error}")

    finally:
        if connection:
            cursor.close()

    return HttpResponse(
        json.dumps(sel_vehicles, indent=4, cls=DjangoJSONEncoder),
        content_type='application/json'
    )

# =============================================================================
# API: Restituisce tutte le auto che hanno una autonomia chilommetria
#      maggiore o uguale al valore richiesto
# =============================================================================
def api_vehicles_get_by_range_km(request, range):

    sel_vehicles = []
    connection = None

    #log_print(seats)
    #log_print(type(seats))

    try:
        connection = get_db_connection()
                                            # Usa RealDictCursor per ottenere il risultato come dizionario
        cursor = connection.cursor(cursor_factory=RealDictCursor)

        str_query = """
              SELECT 
                  id, 
                  license_plate,
                  doors,
                  seats,
                  hourly_rate,
                  range_km,
                  ST_X(location) AS lon,
                  ST_Y(location) AS lat 
              FROM vehicles_vehicle
              WHERE range_km >= %s
          """
                                            # esegue la query
        cursor.execute(str_query, (range,))

        sel_vehicles = cursor.fetchall()

    except (Exception, psycopg2.Error) as error:
        log_print(f"Error while fetching spatial data: {error}")

    finally:
        if connection:
            cursor.close()

    return HttpResponse(
        json.dumps(sel_vehicles, indent=4, cls=DjangoJSONEncoder),
        content_type='application/json'
    )

# =============================================================================
# API: Restituisce tutte le auto piu' vicine alla posizione richiesta,
#      con le distanze in ordine crescente
# =============================================================================
def api_vehicles_get_by_nearest_pos(request, latitude, longitude, radius):
    connection = None
    sel_vehicles = []

    # log_clear()
    # log_print(latitude)
    # log_print(longitude)
    # log_print(radius)

    lat = Decimal(latitude)
    lon = Decimal(longitude)
    radius = Decimal(radius)

    # log_clear()
    # log_print(lat)
    # log_print(lon)
    # log_print(radius)

    try:
        connection = get_db_connection()
                                            # Usa RealDictCursor per ottenere il risultato come dizionario
        cursor = connection.cursor(cursor_factory=RealDictCursor)

                                            # spatial query di tipo BUFFER
        str_spatial_query = """
            SELECT 
                id, 
                license_plate,
                doors,
                seats,
                hourly_rate,
                range_km,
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
            ORDER BY distance_meters ASC;
        """
                                    # esegue la 'spatial query'
        cursor.execute(str_spatial_query, [longitude, latitude, longitude, latitude, radius])

        sel_vehicles = cursor.fetchall()

    except (Exception, psycopg2.Error) as error:
        log_print(f"Error while fetching spatial data: {error}")

    finally:
        if connection:
            cursor.close()

    return HttpResponse(
        json.dumps(sel_vehicles, indent=4, cls=DjangoJSONEncoder),
        content_type='application/json'
    )

# =============================================================================
# API: Rimuove l'obbligo del token CSRF per le richieste esterne (M2M)
# =============================================================================
@csrf_exempt
def api_vehicle_unlock(request):
                                            # Consente esclusivamente richieste in POST
    if request.method != 'POST':
        return JsonResponse({'error': 'Only POST method allowed'}, status=405)

    try:
                                            # Estrae il payload JSON inviato dall'hardware o dallo smartphone
        data = json.loads(request.body)
        code = data.get('unlock_code', '').strip().upper()
    except json.JSONDecodeError:
        return JsonResponse({'error': 'Invalid JSON payload'}, status=400)

                                            # Verifica la presenza del codice di sblocco
    if not code:
        return JsonResponse({'error': 'Missing unlock_code'}, status=400)

    try:
                                            # Tenta di recuperare il noleggio associato a quel PIN specifico
        rental = Booking.objects.get(check_code=code, status='reserved')

                                            # Attiva ufficialmente il noleggio facendo partire il timer a runtime ora
        rental.status = 'active'
        rental.start_time = timezone.now()
        rental.save()

                                            # Invia l'impulso hardware all'auto associata sbloccando la serratura
        if rental.vehicle:
            rental.vehicle.is_locked = False  # Le portiere fisiche si aprono!
            rental.vehicle.save()

            # Debug: log per confermare l'evento M2M a terminale
            # print(f"[{timezone.now().strftime('%H:%M:%S')}] M2M API - UNLOCK CAR {rental.vehicle.license_plate} CODE {code}")

                                            # Restituisce la risposta di successo in inglese per il client
        return JsonResponse({
            'status': 'success',
            'message': f'Vehicle {rental.vehicle.license_plate} successfully unlocked. Enjoy your ride!',
            'start_time': rental.start_time.isoformat(),
            'estimated_end_time': rental.end_time.isoformat()  # Calcolata in RAM dalla property!
        }, status=200)

    except Booking.DoesNotExist:
                                            # Codice errato, scaduto o già utilizzato
        return JsonResponse({'error': 'Invalid or expired unlock code'}, status=404)


# =============================================================================
# Endpoint API per l'orchestratore MaaS.
# Imita al 100% la stessa logica atomica e disaccoppiata del noleggio diretto da browser (payment_process).
# Il conteggio del tempo NON parte qui: lo stato iniziale è 'reserved'.
# =============================================================================
@csrf_exempt
def api_vehicle_rent(request):
    if request.method != 'POST':
        return JsonResponse({'status': 'error', 'message': 'Only POST method allowed'}, status=405)

    try:
                                            # Parsing dei dati in ingresso dal JSON
        data = json.loads(request.body)
        username = data.get('username')
        vehicle_id = data.get('vehicle_id')
        duration_minutes = data.get('duration_minutes')

                                            # Controlla la presenza dei dati obbligatori
        if not all([username, vehicle_id, duration_minutes]):
            return JsonResponse(
                {'status': 'error', 'message': 'Missing required fields: username, vehicle_id, duration_minutes'},
                status=400)

                                            # Validazione preventiva del tipo di dato per la durata
        try:
            dec_minutes = Decimal(str(duration_minutes))
            int_duration_minutes = int(duration_minutes)
        except (ValueError, TypeError):
            return JsonResponse({'status': 'error', 'message': 'Invalid format for duration_minutes'}, status=400)

                                            # Recupero dell'utente e dell'auto con gestione pulita ed esplicita degli errori
        try:
            user = User.objects.get(username=username)
            vehicle = Vehicle.objects.get(id=vehicle_id)
        except ObjectDoesNotExist:
            return JsonResponse({'status': 'error', 'message': 'User or Vehicle not found'}, status=404)

                                            # Calcolo economico analitico coerente con le tariffe del mezzo
        dec_hourly_rate = Decimal(str(vehicle.hourly_rate))
        dec_unlock_cost = Decimal(str(vehicle.unlock_cost))
        time_cost = (dec_hourly_rate * dec_minutes) / Decimal('60.0')
        total_amount = (dec_unlock_cost + time_cost).quantize(Decimal('0.01'))

        with transaction.atomic():
                                            # Blocca la riga su PostgreSQL per evitare doppie prenotazioni concorrenti
            vehicle_locked = Vehicle.objects.select_for_update().get(id=vehicle.id)

            if not vehicle_locked.is_available:
                return JsonResponse({'status': 'error', 'message': 'Vehicle is already booked'}, status=400)

                                            # Creazione Booking (Django gestisce in automatico la colonna 'timestamp' come sul browser)
            new_rental = Booking.objects.create(
                user=user,
                vehicle=vehicle_locked,
                status='reserved',
                duration_minutes=int_duration_minutes
            )

                                            # Creazione PaymentTransaction agganciata al Booking appena nato
            new_transaction = PaymentTransaction.objects.create(
                rental=new_rental,
                user=user,
                amount=total_amount,
                status='completed',
                is_paid=True,
                gateway_transaction_id=str(uuid.uuid4())
            )
                                            # Blocco dell'auto sulla mappa del MaaS
            vehicle_locked.is_available = False
            vehicle_locked.save()

            vehicle = vehicle_locked
                                            # Recupera il codice di sblocco generato automaticamente dal modello
        token = new_rental.check_code

        # --- FEEDBACK NEL LOGGER [API] ---
        #print(
        #    f"[API] M2M API - RESERVATION CREATED FOR CAR {vehicle.license_plate} CODE {token} DURATION {int_duration_minutes} MIN. WAITING FOR UNLOCK.")

        qr_bytes = generate_rental_qr_bytes(token)

                                            # Configurazione email per la deviazione al passeggero reale a Bari
        passenger_email = data.get('user_email', user.email)
        user.email = passenger_email

                                            # Spedizione email protetta da un try/except locale per isolare gli errori SMTP
        try:
            send_confirmation_email(user, new_rental, token, vehicle.license_plate, qr_bytes)
        except Exception as mail_err:
            print(f"[API] Errore non bloccante nell'invio della mail: {str(mail_err)}")

                                            # Payload JSON pulito di risposta per l'orchestratore MaaS
        return JsonResponse({
            'status': 'success',
            'booking_id': new_rental.id,
            'unlock_code': token,
            'license_plate': vehicle.license_plate,
            'amount_paid': float(total_amount),
            'gateway_transaction_id': new_transaction.gateway_transaction_id,
            'message': 'Booking successfully processed via MaaS Orchestrator'
        }, status=201)

    except json.JSONDecodeError:
        print("[API] Errore: payload JSON non valido inviato all'API")
        return JsonResponse({'status': 'error', 'message': 'Invalid JSON payload'}, status=400)
    except Exception as e:
        print(f"[API] Errore interno nell'API api_vehicle_rent: {str(e)}")
        return JsonResponse({'status': 'error', 'message': 'Internal server error'}, status=500)


# =============================================================================
# Genera dinamicamente un QR-code a partire dal token di sblocco
# e restituisce il buffer in formato byte (PNG).
# Pronta per future evoluzioni (es. firme crittografiche, JWT, ecc.).
# =============================================================================
def generate_rental_qr_bytes(token):
                                            # Configurazione del generatore QR
    qr = qrcode.QRCode(version=1, box_size=10, border=4)

    qr.add_data(token)
    qr.make(fit=True)
                                            # Creazione dell'immagine in memoria
    img = qr.make_image(fill_color="black", back_color="white")

                                            # Salvataggio nel buffer e restituzione dei byte puri
    buffer = io.BytesIO()
    img.save(buffer, format="PNG")

    return buffer.getvalue()

# =============================================================================
# Ritorna lo storico completo delle ultime 16 prenotazioni di un utente,
# ordinate da PostgreSQL dalla più recente alla più vecchia.
# Include i dati di sblocco e il QR-Code in Base64 per massima reattività dell'app.
# =============================================================================
@csrf_exempt
def api_booking_history(request):
    if request.method != 'GET':
        return JsonResponse({'status': 'error', 'message': 'Only GET method allowed'}, status=405)

    username = request.GET.get('username')
    if not username:
        return JsonResponse({'status': 'error', 'message': 'Missing username parameter'}, status=400)

    try:
        user = User.objects.get(username=username)
    except ObjectDoesNotExist:
        return JsonResponse({'status': 'error', 'message': 'User not found'}, status=404)

    if getattr(settings, 'TENANT_NAME', 'default') == 'gogreen':
        return _gogreen_booking_history(user)

    rentals = Booking.objects.filter(user=user, status='reserved').select_related('vehicle').order_by('-timestamp')
    history_list = []
    for r in rentals:
        qr_bytes = generate_rental_qr_bytes(r.check_code)
        history_list.append({
            'booking_id': r.id,
            'date': r.timestamp.strftime('%Y-%m-%d'),
            'time': r.timestamp.strftime('%H:%M:%S'),
            'license_plate': r.vehicle.license_plate if r.vehicle else "N/A",
            'unlock_code': r.check_code,
            'qr_code_base64': base64.b64encode(qr_bytes).decode('utf-8'),
        })
    return JsonResponse({'status': 'success', 'bookings': history_list}, status=200)


# =============================================================================
# Declizione del booking per il servizio "GoGreen"
# =============================================================================
def _gogreen_booking_history(user):
    rentals = Booking.objects.filter(user=user, status='reserved').order_by('-timestamp')
    history_list = []
    for r in rentals:
        mdata = r.maas_route_data or {}
        ticket_id = mdata.get('ticket_id', r.check_code)
        qr_payload = json.dumps({
            'issuer': 'GoGreen MaaS', 'ticket_id': ticket_id, 'user': user.username,
            'vehicles': [{'type': v['type'], 'plate': v['license_plate'], 'code': v['unlock_code']} for v in mdata.get('rented_vehicles', [])],
            'buses': [{'line': b['line'], 'code': b['ticket_code']} for b in mdata.get('bus_tickets', [])],
        }, ensure_ascii=False)
        qr_b64 = base64.b64encode(generate_rental_qr_bytes(qr_payload)).decode('utf-8')
        history_list.append({
            'booking_id': r.id, 'is_gogreen': True,
            'date': r.timestamp.strftime('%Y-%m-%d'), 'time': r.timestamp.strftime('%H:%M:%S'),
            'license_plate': ticket_id, 'unlock_code': ticket_id,
            'qr_code_base64': qr_b64, 'maas_route_data': mdata,
        })
    return JsonResponse({'status': 'success', 'bookings': history_list}, status=200)


# =============================================================================
# Endpoint per l'onboarding autonomo dall'app .NET MAUI.
# Crea un nuovo utente nel database standard di Django Admin.
# =============================================================================
@csrf_exempt
@api_view(['POST'])
@permission_classes([AllowAny])
def api_register_account(request):
    try:
                                            # Estrae  il payload JSON inviato dal client C#
        data = json.loads(request.body)
        username = data.get('username', '').strip()
        email = data.get('email', '').strip()
        password = data.get('password', '')
                                            # Validazione locale "Fail-Fast" lato server (Sicurezza Totale!)
        if not username or not email or not password:
            return JsonResponse({'error': 'Missing mandatory fields'}, status=status.HTTP_400_BAD_REQUEST)

        if User.objects.filter(username=username).exists():
            return JsonResponse({'error': 'Username already taken'}, status=status.HTTP_400_BAD_REQUEST)

        if User.objects.filter(email=email).exists():
            return JsonResponse({'error': 'Email already registered'}, status=status.HTTP_400_BAD_REQUEST)

                                            # Creazione atomica dell'utente nel DB con password cifrata nativamente
        user = User.objects.create_user(username=username, email=email, password=password)
        user.save()

        return JsonResponse({'message': 'Account created successfully!'}, status=status.HTTP_201_CREATED)

    except json.JSONDecodeError:
        return JsonResponse({'error': 'Invalid JSON payload'}, status=status.HTTP_400_BAD_REQUEST)
    except Exception as e:
        return JsonResponse({'error': f'Internal Server Error: {str(e)}'}, status=status.HTTP_500_INTERNAL_SERVER_ERROR)


# =============================================================================
# Converte il routing in una sequenza di istruzioni (stringhe) da visualizzare
# a schermo ma anche da utilizzare per il motore HTML5/C# di TTS (Text-To-Speech)
# =============================================================================
def generate_route_instructions_ita(streets_sequence: list, total_distance: float) -> str:
    if not streets_sequence:
        meters = int(total_distance)
        if meters >= 1000:
            return f"Il veicolo si trova a circa {meters / 1000:.1f} chilometri di distanza. Segui la linea evidenziata sulla mappa."
        return f"Il veicolo si trova a circa {meters} metri di distanza. Segui la linea evidenziata sulla mappa."

    valid_streets = [s for s in streets_sequence if s and str(s).strip().lower() != "unnamed street"]
    meters = int(total_distance)
    distance_str = f"{meters / 1000:.1f} chilometri" if meters >= 1000 else f"{meters} metri"

    if not valid_streets:
        return f"Dettagli del percorso. Distanza totale: {distance_str}. Inizia a camminare verso la destinazione. Il veicolo si trova nelle vicinanze."

    if len(valid_streets) == 1:
        return f"Percorso molto breve. Prosegui dritto su {valid_streets[0]} per circa {distance_str} per raggiungere il veicolo."

    header = f"Dettagli del percorso. Distanza totale: {distance_str}. Inizia a camminare su {valid_streets[0]}"
    if len(valid_streets) > 2:
        intermediate = ", poi attraversa ".join(valid_streets[1:-1])
        header += f", poi attraversa {intermediate}"

    return f"{header}, e infine svolta verso la tua destinazione su {valid_streets[-1]}. Il veicolo si trova nelle vicinanze."


# =============================================================================
# Converte il routing in una sequenza di istruzioni (stringhe) da visualizzare
# a schermo ma anche da utilizzare per il motore HTML5/C# di TTS (Text-To-Speech)
# =============================================================================
def generate_route_instructions_eng(streets_sequence: list, total_distance: float) -> str:
    if not streets_sequence:
        meters = int(total_distance)
        if meters >= 1000:
            return f"The vehicle is about {meters / 1000:.1f} kilometers away. Follow the highlighted line displayed on the map."
        return f"The vehicle is about {meters} meters away. Follow the highlighted line displayed on the map."

    valid_streets = [s for s in streets_sequence if s and str(s).strip().lower() != "unnamed street"]
    meters = int(total_distance)
    distance_str = f"{meters / 1000:.1f} kilometers" if meters >= 1000 else f"{meters} meters"

    if not valid_streets:
        return f"Route details. Total distance: {distance_str}. Start walking toward your destination. The vehicle is nearby."

    if len(valid_streets) == 1:
        return f"Very short route. Go straight on {valid_streets[0]} for about {distance_str} to reach the vehicle."

    header = f"Route details. Total distance: {distance_str}. Start walking on {valid_streets[0]}"
    if len(valid_streets) > 2:
        intermediate = ", then cross ".join(valid_streets[1:-1])
        header += f", then cross {intermediate}"

    return f"{header}, and finally turn toward your destination on {valid_streets[-1]}. The vehicle is nearby."


# =============================================================================
# Converte il routing in una sequenza di istruzioni (stringhe) da visualizzare
# a schermo ma anche da utilizzare per il motore HTML5/C# di TTS (Text-To-Speech)
# =============================================================================
def generate_route_instructions(streets_sequence: list, total_distance: float) -> str:
    return generate_route_instructions_ita(streets_sequence, total_distance)


# =============================================================================
# API Reverse geocoding, Toponimo a partire dalla posizione geografica.
# =============================================================================
def api_reverse_geocode(request):
    lat = request.GET.get('lat')
    lng = request.GET.get('lng')

    if not lat or not lng:
        return JsonResponse({'status': 'error', 'message': 'Parametri lat e lng obbligatori'}, status=400)

    try:
        geocoder = ArcGIS(user_agent="GoGreenMaaSOrchestrator/1.0 (Thesis Research; Bari, Italy)")
        location = geocoder.reverse((float(lat), float(lng)), timeout=5)

        if location and location.address:
                                            # Stringa di partenza es: "Via Andrea da Bari 11, Bari, Puglia 70122, ITA"
            indirizzo_originale = location.address
                                            # Regeex per filtrare la stringa di input
            pattern_con_civico = r"^([^,\d]+?)(?:\s+(\d+[\w/ -]*))?,\s*(.*)$"

            if re.match(pattern_con_civico, indirizzo_originale):
                                            # Se c'è il civico, formattiamo inserendo la virgola in mezzo: "Via, Civico"
                display_address = re.sub(pattern_con_civico, r"\1, \2", indirizzo_originale)
            else:
                                            # FALLBACK REGEX (Senza Civico - es: "Piazza Armando Diaz, Bari, ...")
                                            # Prende tutto fino alla prima virgola e scarta il resto
                display_address = re.sub(r"^([^,]+),.*$", r"\1", indirizzo_originale)

            return JsonResponse({
                'status': 'success',
                'address': display_address.strip()
            })

    except Exception as e:
        print(f"[MaaS Reverse Esri] Errore: {str(e)}")

    return JsonResponse({
        'status': 'fallback',
        'address': f"Punto impostato a ({float(lat):.5f}, {float(lng):.5f})"
    })


# =============================================================================
# Test
# =============================================================================
def debug_dummy_json_response(address_query):
    return JsonResponse({
        'status': 'success',
        'message': 'DEBUG: Forzato fallback per indirizzo non trovato in Bari.',
        'data': {
            'lat': 41.118204,
            'lng': 16.869871,
            'address': address_query
        }
    }, status=200)


# =============================================================================
# API - Endpoint di geocoding intermodale per l'orchestratore GoGreen.
# Fase A: Utilizza Photon (Elasticsearch) per normalizzare input fortemente errati o troncati.
# Fase B: Impiega ArcGIS (ESRI) per la segmentazione lineare e l'interpolazione delle coordinate.
# Sicurezza: Include un pre-processore aggressivo basato su espressioni regolari e una bounding box spaziale.
# Formato: Rimuove automaticamente CAP e riferimenti nazionali, assicurando la conservazione del numero civico.
# =============================================================================
def api_geocode(request):
    address_query = request.GET.get("q", "").strip()

    if not address_query:
        return JsonResponse(
            {"status": "error", "message": "Query parameter 'q' is required"},
            status=400,
        )

    photon_geolocator = Photon(user_agent="gogreen_photon_parser", timeout=10)
    arcgis_geolocator = ArcGIS(user_agent="gogreen_bari_vettorial", timeout=15)

                                        # Parametri geometrici allargati all'intera area della Citta' di Bari
    lat_min, lat_max = 41.07, 41.15
    lon_min, lon_max = 16.76, 16.95
    bbox_bari = [lon_min, lat_min, lon_max, lat_max]

                                        # Fase 0: Pipeline di espansione fonetica per le contrazioni piu' aggressive
    normalized_text = address_query.lower()
    normalized_text = re.sub(r"\b(vl|vle)\b", "viale", normalized_text)
    normalized_text = re.sub(r"\bv\b", "via", normalized_text)
    normalized_text = re.sub(
        r"\b(saland|salnd|salndra)\b", "salandra", normalized_text
    )
    normalized_text = re.sub(r"\b(sparan|sprn)\b", "sparano", normalized_text)
    normalized_text = re.sub(r"\b(enni|en)\b", "ennio", normalized_text)

    clean_input = re.sub(r"[^\w\s]", "", normalized_text)

    stop_words = {
        "via",
        "viale",
        "corso",
        "piazza",
        "bari",
        "italy",
        "italia",
        "strada",
    }
    search_tokens = [
        w
        for w in clean_input.split()
        if len(w) > 2 and w not in stop_words and not w.isdigit()
    ]

                                        # Salva il civico originale da parte per reinserirlo alla fine
    civic_match = re.search(r"\b\d+\b", address_query)
    house_number = civic_match.group(0) if civic_match else ""

    latitude = None
    longitude = None
    resolved_address = ""
    purified_street_name = ""

                                        # FASE 1: Risoluzione dei refusi ortografici e recupero del toponimo ufficiale
    if search_tokens:
        try:
            photon_query = f"{' '.join(search_tokens)} bari"
            logger.debug(
                f"[GoGreen GIS] Photon text-search query: '{photon_query}'"
            )

            bbox_bari = ((41.0800, 16.7600), (41.1500, 16.9400))

            photon_location = photon_geolocator.geocode(
                photon_query,
                bbox=bbox_bari,
                timeout=30,
                language="it",
            )

            if photon_location:
                properties = photon_location.raw.get("properties", {})
                osm_value = properties.get("osm_value", "")

                if osm_value in ["city", "town", "administrative"]:
                    logger.warning(
                        "[GoGreen GIS] Photon matched a generic urban centroid. Rejected."
                    )
                else:
                    osm_key = properties.get("osm_key", "")
                    if osm_key == "highway" or osm_value == "residential":
                        purified_street_name = properties.get(
                            "name", properties.get("street", "")
                        )
                    else:
                        purified_street_name = properties.get(
                            "street", properties.get("name", "")
                        )
                    logger.debug(
                        f"[GoGreen GIS] Photon normalized street name: '{purified_street_name}'"
                    )

        except Exception as photon_error:
            logger.error(
                f"[GoGreen GIS] Photon service exception: {str(photon_error)}"
            )

                                            # Ripiego sui token alfabetici originali se la chiamata di Fase 1 fallisce
    if not purified_street_name and search_tokens:
        purified_street_name = " ".join(search_tokens)

                                            # FASE 2: Calcolo della proiezione metrica del civico tramite ArcGIS
    if purified_street_name:
        try:
            if house_number:
                perfect_query = (
                    f"{purified_street_name} {house_number}, Bari, Italy"
                )
            else:
                perfect_query = f"{purified_street_name}, Bari, Italy"

            logger.debug(
                f"[GoGreen GIS] ArcGIS execution query: '{perfect_query}'"
            )
            location = arcgis_geolocator.geocode(perfect_query)

            if location:
                                            # Controllo di inclusione cartesiana sul perimetro allargato di Bari centro
                if not (
                    lat_min <= location.latitude <= lat_max
                    and lon_min <= location.longitude <= lon_max
                ):
                    logger.warning(
                        f"[GoGreen GIS] ArcGIS out of bounds detection ({location.latitude}, {location.longitude}). Result discarded."
                    )
                else:
                    address_lower = location.address.lower()
                    if address_lower.strip() in [
                        "bari",
                        "bari, puglia, italia",
                        "bari, italy",
                    ]:
                        logger.warning(
                            "[GoGreen GIS] ArcGIS fell back to generic city centroid."
                        )
                    else:
                        latitude = location.latitude
                        longitude = location.longitude

                        raw_address = location.address

                        # Rimozione programmata delle componenti ridondanti regionali e nazionali
                        clean_addr = re.sub(r",\s*\d{5}.*$", "", raw_address)
                        clean_addr = re.sub(
                            r",\s*Bari.*$",
                            "",
                            clean_addr,
                            flags=re.IGNORECASE,
                        )
                        clean_addr = re.sub(
                            r",\s*Puglia.*$",
                            "",
                            clean_addr,
                            flags=re.IGNORECASE,
                        )
                        clean_addr = re.sub(
                            r",\s*Italia.*$",
                            "",
                            clean_addr,
                            flags=re.IGNORECASE,
                        )

                        clean_addr = clean_addr.strip(", ")

                                            # Ricostruzione strutturata: Se c'era un civico e la regex lo ha rimosso, lo riappendiamo
                        if house_number and not re.search(
                            rf"\b{house_number}\b", clean_addr
                        ):
                            resolved_address = f"{clean_addr}, {house_number}"
                        else:
                            resolved_address = clean_addr

                        logger.info(
                            f"[GoGreen GIS] Successfully geocoded and formatted: '{resolved_address}' -> ({latitude}, {longitude})"
                        )

        except Exception as arcgis_error:
            logger.error(
                f"[GoGreen GIS] ArcGIS service exception: {str(arcgis_error)}"
            )

                                            # Consegna del payload JSON strutturato al frontend in caso di esito positivo
    if latitude is not None and longitude is not None:
        return JsonResponse(
            {
                "status": "success",
                "data": {
                    "lat": latitude,
                    "lng": longitude,
                    "address": resolved_address,
                },
            }
        )
                                            # Tabella GIS statica per il piazzamento di failout offline dei POI nodali
    local_gis_database = {
        "centrale": {
            "lat": 41.118204,
            "lng": 16.869871,
            "address": "Piazza Aldo Moro (Stazione Centrale)",
        },
        "sparano": {
            "lat": 41.122532,
            "lng": 16.869150,
            "address": "Via Sparano da Bari",
        },
        "salandra": {
            "lat": 41.1148719,
            "lng": 16.8641120,
            "address": "Viale Antonio Salandra",
        },
        "ennio": {
            "lat": 41.111400,
            "lng": 16.860100,
            "address": "Viale Ennio (Policlinico)",
        },
    }

    for fallback_key, fallback_data in local_gis_database.items():
        if fallback_key in clean_input or fallback_key in address_query.lower():
            logger.info(
                f"[GoGreen GIS] Local fallback triggered for key: '{fallback_key}'"
            )
            # Ripristina l'informazione sul civico anche nell'output statico
            final_data = fallback_data.copy()
            if house_number:
                final_data["address"] = f"{final_data['address']}, {house_number}"
            return JsonResponse({"status": "success", "data": final_data})

    return JsonResponse(
        {
            "status": "error",
            "message": "Requested address or civic number not found within Bari urban boundaries.",
        },
        status=404,
    )


# =============================================================================
# API specifica solo per il servizio MAAS
# =============================================================================
def api_vehicles_get_availables(request, service_type):

    service_type = service_type.lower()

    if service_type == 'bus':
        try:
            connection = get_db_connection()

            with connection.cursor() as cursor:
                                            # Estrae esplicitamente Y (Lat) e X (Lng) da PostGIS
                cursor.execute("""
                    SELECT ST_Y(pos) as lat, ST_X(pos) as lng
                    FROM amtab_busstop
                    WHERE pos IS NOT NULL;
                """)
                rows = cursor.fetchall()

            coordinates = []
            for row in rows:
                if row[0] is not None and row[1] is not None:
                                            # Formato richiesto da Leaflet: [Latitudine, Longitudine]
                    coordinates.append([float(row[0]), float(row[1])])

            return JsonResponse({'status': 'success', 'data': coordinates})

        except Exception as e:
            return JsonResponse({'status': 'error', 'message': f"Database error: {str(e)}"}, status=500)

    if service_type not in VERTICAL_SERVICES:
        return JsonResponse({'status': 'error', 'message': 'Invalid service type'}, status=400)

    try:
        target_url = f"{VERTICAL_SERVICES[service_type]}/api/v1/vehicles/"

        #log_print(target_url)
        response = requests.get(target_url, timeout=10)

        #log_print(f"STATUS CODE RICEVUTO DA MICROSERVIZIO: {response.status_code}")
        #log_print(f"RISPOSTA DEL MICROSERVIZIO: {response.text}")

        if response.status_code != 200:
            return JsonResponse({'status': 'error', 'message': 'Microservice error'}, status=502)

        geojson_data = response.json()
        coordinates = []

        if geojson_data.get('type') == 'FeatureCollection':
            for feature in geojson_data.get('features', []):
                geometry = feature.get('geometry', {})
                geo_coords = geometry.get('coordinates', [])
                if len(geo_coords) == 2:
                                            # Inversione dell'ordine per Leaflet: da GeoJSON [lng, lat] a [lat, lng]
                    coordinates.append([geo_coords[1], geo_coords[0]])

        return JsonResponse({'status': 'success', 'data': coordinates})

    except requests.RequestException as e:
        return JsonResponse({'status': 'error', 'message': str(e)}, status=503)



# ==================================================================================
# API - Se il Servizio e' "Gogreen" calcola e restituie la ROUTE INTERMODALE
# altrimenti restistuisce il percorso MONOMODALE (solo Car, Bike o Scooter)
# ==================================================================================
def api_get_route(request):

    if settings.TENANT_NAME == 'gogreen' :
        return get_route_intermodal(request)
    else:
        return get_route(request)


# ==================================================================================
# Route MONOMODALE
# ==================================================================================
def get_route(request):

    """
    Calcola il percorso pedonale tra l'utente e il veicolo usando pgRouting (pgr_dijkstra)
    tramite connessione psycopg2 cruda e genera le istruzioni in lingua inglese.
    """
                                            # Recupero e validazione dei parametri di input (Fail-Fast)
    start_lat = request.GET.get('start_lat')
    start_lon = request.GET.get('start_lon')
    end_lat = request.GET.get('end_lat')
    end_lon = request.GET.get('end_lon')

    if not all([start_lat, start_lon, end_lat, end_lon]):
        return JsonResponse({'error': 'Missing input parameters'}, status=400)

    try:
        start_lat = float(start_lat)
        start_lon = float(start_lon)
        end_lat = float(end_lat)
        end_lon = float(end_lon)
    except ValueError:
        return JsonResponse({'error': 'Invalid coordinate format'}, status=400)

                                            # Apertura della connessione cruda tramite la tua funzione
    conn = None
    try:
        conn = get_db_connection()
        with conn.cursor() as cursor:
                                            # Ricerca dei nodi stradali vertex piu' vicini
                                            # (Uso di geom_vertex con operatore KNN <->)
            query_find_nodes = """
                SELECT 
                    (SELECT id FROM ways_vertices_pgr 
                     ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(%s, %s), 4326) LIMIT 1) as start_node,
                    (SELECT id FROM ways_vertices_pgr 
                     ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(%s, %s), 4326) LIMIT 1) as end_node;
            """
            cursor.execute(query_find_nodes, (start_lon, start_lat, end_lon, end_lat))
            nodes = cursor.fetchone()

            if not nodes or nodes[0] is None or nodes[1] is None:
                return JsonResponse({'error': 'Unable to snap positions to the road network'}, status=404)

            start_node, end_node = nodes[0], nodes[1]

                                            # Query pgrouting
            query_routing = """
                SELECT 
                    ST_X(ST_StartPoint(w.geom_way)) as lon,
                    ST_Y(ST_StartPoint(w.geom_way)) as lat,
                    w.osm_name as street_name,
                    w.length_m as segment_length
                FROM pgr_dijkstra(
                    'SELECT id, source, target, length_m as cost, length_m as reverse_cost FROM ways',
                    %s, %s, directed := false
                ) as path
                JOIN ways w ON path.edge = w.id
                ORDER BY path.seq;
            """
            cursor.execute(query_routing, (start_node, end_node))
            rows = cursor.fetchall()

            if not rows:
                return JsonResponse({'error': 'No routing path available between the selected points'}, status=404)

                                            # Elaborazione geometria e dettaglio strade
            coordinates_list = []
            streets_sequence = []
            total_distance = 0.0
            last_street = None

            for row in rows:
                lon, lat, street_name, segment_length = row[0], row[1], row[2], row[3]

                                            # Popoliamo l'array delle coordinate
                                            # per il disegno del VectorStyle blu in Mapsui
                coordinates_list.append({'lon': lon, 'lat': lat})

                if segment_length:
                    total_distance += float(segment_length)

                                            # Pulizia e deduplicazione dei nomi delle vie
                actual_name = street_name.strip() if (street_name and street_name.strip()) else "unnamed street"
                if actual_name != last_street:
                    streets_sequence.append(actual_name)
                    last_street = actual_name

                                            # Iniettiamo l'ultimO punto finale (destinazione)
                                            # per chiudere la linea sulla mappa al millimetro
            coordinates_list.append({'lon': end_lon, 'lat': end_lat})

            route_text = generate_route_instructions(streets_sequence, total_distance)

                                            # Output JSON strutturato per l'APP C# (RouteResponse)
            response_payload = {
                'coordinates': coordinates_list,
                #'voice_instructions': voice_text,
                'voice_instructions': route_text,
                'distance_meters': round(total_distance, 1)
            }

            return JsonResponse(response_payload)

    except Exception as ex:
        print(f"Django psycopg2 PostGIS Error: {str(ex)}")
        return JsonResponse({'error': f"Internal server routing error: {str(ex)}"}, status=500)


# ==================================================================================
# Route INTERMODALE
# ==================================================================================
def get_route_intermodal(request):
    tenant_name = getattr(settings, "TENANT_NAME", "default")
    if tenant_name != "gogreen":
        return JsonResponse(
            {"error": f"Orchestrator features disabled for tenant '{tenant_name}'"},
            status=403,
        )

    start_lat_raw = request.GET.get("start_lat")
    start_lon_raw = request.GET.get("start_lon")
    end_lat_raw = request.GET.get("end_lat")
    end_lon_raw = request.GET.get("end_lon")
    if not all([start_lat_raw, start_lon_raw, end_lat_raw, end_lon_raw]):
        return JsonResponse({"error": "Missing input parameters"}, status=400)

    try:
        start_lat = float(start_lat_raw)
        start_lon = float(start_lon_raw)
        end_lat = float(end_lat_raw)
        end_lon = float(end_lon_raw)
        buffer_meters = float(request.GET.get("buffer_meters", 300.0))
    except (ValueError, TypeError):
        return JsonResponse({"error": "Invalid numeric parameter format"}, status=400)

    transport_modes_raw = request.GET.get("transport_modes")
    if transport_modes_raw:
        try:
            modes = json.loads(transport_modes_raw)
        except json.JSONDecodeError:
            return JsonResponse({"error": "Invalid JSON format in transport_modes"}, status=400)
        allow_bus = bool(modes.get("bus", False))
        allow_cars = bool(modes.get("cars", modes.get("car", False)))
        allow_bikes = bool(modes.get("bikes", modes.get("bike", False)))
        allow_scooters = bool(modes.get("scooters", modes.get("scooter", False)))
    else:
        def _parse_bool(val, default=True):
            return default if val is None else str(val).strip().lower() in ("1", "true", "yes", "on")
        allow_bus = _parse_bool(request.GET.get("bus") or request.GET.get("allow_bus"), True)
        allow_cars = _parse_bool(request.GET.get("cars") or request.GET.get("car"), True)
        allow_bikes = _parse_bool(request.GET.get("bikes") or request.GET.get("bike"), True)
        allow_scooters = _parse_bool(request.GET.get("scooters") or request.GET.get("scooter"), True)

    def _fetch_fleet(service_key):
        base_url = VERTICAL_SERVICES.get(service_key)
        if not base_url:
            return ""
        try:
            resp = requests.get(f"{base_url}/api/v1/vehicles/", timeout=3.0)
            return resp.text if resp.status_code == 200 else ""
        except requests.RequestException:
            return ""

    scooters_geojson = _fetch_fleet("scooters") if allow_scooters else ""
    bikes_geojson = _fetch_fleet("bikes") if allow_bikes else ""
    cars_geojson = _fetch_fleet("cars") if allow_cars else ""

    try:
        result_payload = compute_intermodal_route(
            start_lat, start_lon, end_lat, end_lon,
            scooters_geojson, bikes_geojson, cars_geojson,
            allow_bus, buffer_meters,
        )
        if "error" in result_payload:
            return JsonResponse(result_payload, status=404)
        return JsonResponse(result_payload, status=200)
    except Exception as ex:
        logger.exception("[GoGreen Intermodal] Errore imprevisto")
        return JsonResponse({"error": f"Internal server routing error: {str(ex)}"}, status=500)



# ==================================================================================
# Prende la stringa SQL copiata PARI PARI da TDataBanker.cpp (anche con R"(...)"
# o virgolette C++ per riga, segnaposto Qt %1..%8 e format() %L/%s) e la adatta
# automaticamente per cursor.execute() di psycopg2 senza toccare nemmeno una virgola
# dell'SQL originale !
# ==================================================================================
# def adapt_cpp_sql_for_psycopg2(cpp_sql: str) -> str:
#     sql = cpp_sql.strip()
#                                             # Se copiata con raw string C++ R"( ... )" o R"sql( ... )sql"
#                                             # rimuove i delimitatori esterni
#     raw_match = re.match(r'^R"[^(]*\((.*)\)[^"]*"\s*;?$', sql, flags=re.DOTALL)
#     if raw_match:
#         sql = raw_match.group(1)
#     else:
#                                             # Se copiata come righe C++ racchiuse tra virgolette "..."
#         cleaned_lines = []
#         for line in sql.splitlines():
#             s = line.strip()
#             if s.startswith('"') and s.endswith('"'):
#                 s = s[1:-1]
#             cleaned_lines.append(s)
#         sql = "\n".join(cleaned_lines)
#                                             # Protegge tutti i '%' nativi di PostgreSQL format() (%L, %s, ecc.)
#                                             # raddoppiandoli in '%%'
#     sql = sql.replace("%", "%%")
#                                             # Sostituisce i segnaposto Qt ('%%7', '%%8' o %%1..%%8) con '%s' di psycopg2
#                                             # Nota: nel C++ %7 e %8 erano scritti '%7'::text e '%8'::jsonb; con %s di psycopg2
#                                             # non servono gli apici esterni perché psycopg2 li quota automaticamente!
#     for idx in range(1, 9):
#         sql = sql.replace(f"'%%{idx}'", "%s")
#         sql = sql.replace(f"%%{idx}", "%s")
#
#     return sql
#

# ==================================================================================
# SQL Adapater CPP/Python/SQL
# ==================================================================================
def adapt_cpp_sql_for_psycopg2(cpp_sql):
    sql = cpp_sql.strip()

    raw_match = re.match(r'^R"[^(]*\((.*)\)[^"]*"\s*;?$', sql, flags=re.DOTALL)
    if raw_match:
        sql = raw_match.group(1)
    else:
        cleaned_lines = []
        for line in sql.splitlines():
            s = line.strip()
            if s.startswith('"') and s.endswith('"'):
                s = s[1:-1]
            cleaned_lines.append(s)
        sql = "\n".join(cleaned_lines)

                                            # Protegge i segnaposto interni di format() (%s)
    sql = sql.replace("%", "%%")
                                            # Converte i segnaposto Qt (%1..%8) nei %s di psycopg2
    for idx in range(1, 9):
        sql = sql.replace(f"'%%{idx}'", "%s")
        sql = sql.replace(f"%%{idx}", "%s")

    return sql


def compute_intermodal_route(
    start_lat, start_lon, end_lat, end_lon,
    scooters_geojson="", bikes_geojson="", cars_geojson="",
    allow_bus=True, buffer_meters=300.0
):
    if not (-90.0 <= start_lat <= 90.0 and -90.0 <= end_lat <= 90.0 and
            -180.0 <= start_lon <= 180.0 and -180.0 <= end_lon <= 180.0):
        return {"error": "Invalid coordinate format"}

    conn = get_db_connection()
    if conn is None:
        return {"error": "Database PostGIS non aperto."}

    raw_vehicles = []
    synth_id = 1

    fleets = [
        (scooters_geojson, "SCOOTER", 1.0, 12.0),
        (bikes_geojson, "BIKE", 0.5, 9.0),
        (cars_geojson, "CAR", 2.0, 18.0),
    ]

    for geojson_str, veh_type, default_unlock, default_hourly in fleets:
        if not geojson_str or not geojson_str.strip():
            continue
        try:
            data = json.loads(geojson_str)
            features = data.get("features", [])
        except Exception:
            continue

        for feat in features:
            geom = feat.get("geometry", {})
            props = feat.get("properties", {})
            coords = geom.get("coordinates", [])

            if geom.get("type") == "Point" and len(coords) >= 2:
                if bool(props.get("is_available", True)):
                    plate = str(props.get("license_plate", "")).replace("'", "")
                    unlock_cost = float(props.get("unlock_cost") or default_unlock)
                    hourly_rate = float(props.get("hourly_rate") or default_hourly)

                    raw_vehicles.append({
                        "id": synth_id,
                        "type": veh_type,
                        "plate": plate,
                        "lon": float(coords[0]),
                        "lat": float(coords[1]),
                        "unlock_cost": unlock_cost,
                        "hourly_rate": hourly_rate,
                    })
                    synth_id += 1

    with conn.cursor() as cursor:
        cursor.execute("""
            SELECT
                (SELECT id FROM public.ways_vertices_pgr
                 ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(%s, %s), 4326) LIMIT 1),
                (SELECT id FROM public.ways_vertices_pgr
                 ORDER BY geom_vertex <-> ST_SetSRID(ST_Point(%s, %s), 4326) LIMIT 1);
        """, (start_lon, start_lat, end_lon, end_lat))

        nodes = cursor.fetchone()
        if not nodes or nodes[0] is None or nodes[1] is None:
            return {"error": "Impossibile agganciare le coordinate alla rete stradale."}

        start_node = int(nodes[0])
        end_node = int(nodes[1])

        cursor.execute("""
            SELECT ST_AsGeoJSON(
                CASE WHEN path.node = w.source THEN w.geom_way ELSE ST_Reverse(w.geom_way) END
            )
            FROM pgr_dijkstra(
                'SELECT id, source, target, length_m AS cost, length_m AS reverse_cost FROM public.ways',
                %s::bigint, %s::bigint, directed := false
            ) AS path
            JOIN public.ways w ON path.edge = w.id
            ORDER BY path.seq;
        """, (start_node, end_node))

        wkt_pts = []
        for row in cursor.fetchall():
            geo_s = row[0]
            if not geo_s:
                continue
            edge_data = json.loads(geo_s)
            for pt in edge_data.get("coordinates", []):
                if isinstance(pt, list) and len(pt) >= 2:
                    s = f"{float(pt[0]):.7f} {float(pt[1]):.7f}"
                    if not wkt_pts or wkt_pts[-1] != s:
                        wkt_pts.append(s)

        end_str = f"{end_lon:.7f} {end_lat:.7f}"
        if not wkt_pts or wkt_pts[-1] != end_str:
            wkt_pts.append(end_str)
        if len(wkt_pts) < 2:
            wkt_pts.insert(0, f"{start_lon:.7f} {start_lat:.7f}")

        base_line_wkt = "LINESTRING(" + ", ".join(wkt_pts) + ")"

        candidate_vehicles_json_str = "[]"
        if raw_vehicles and buffer_meters > 0.0:
            cursor.execute("""
                WITH corridor AS (
                    SELECT ST_GeogFromText(%s) AS geog,
                           ST_SetSRID(ST_MakePoint(%s, %s), 4326)::geography AS orig_geog
                )
                SELECT COALESCE(jsonb_agg(v), '[]'::jsonb)::text
                FROM jsonb_array_elements(%s::jsonb) AS v
                CROSS JOIN corridor c
                WHERE ST_DWithin(c.geog, ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326)::geography, %s)
                   OR ST_DWithin(c.orig_geog, ST_SetSRID(ST_MakePoint((v->>'lon')::float8, (v->>'lat')::float8), 4326)::geography, %s);
            """, (base_line_wkt, start_lon, start_lat, json.dumps(raw_vehicles), buffer_meters, max(buffer_meters, 400.0)))

            row_buf = cursor.fetchone()
            if row_buf and row_buf[0]:
                candidate_vehicles_json_str = row_buf[0]


    #  LA QUERY SQL ESATTA DAL VISUAL DEBUGGER IN C++
    strQuery = r"""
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
   )::text AS rentals_consuntivo_json,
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
 j.rentals_consuntivo_json,
 j.trip_totals_json
FROM steps_with_leg s
CROSS JOIN json_outputs j
ORDER BY s.seq;
)"

  
    """
    sql_intermodal = adapt_cpp_sql_for_psycopg2(strQuery)
    bus_buf_val = float(max(buffer_meters, 350.0))

    with conn.cursor() as cursor:
        cursor.execute(sql_intermodal, (
            start_lon,
            start_lat,
            end_lon,
            end_lat,
            bool(allow_bus),
            bus_buf_val,
            base_line_wkt,
            candidate_vehicles_json_str,
            bool(allow_bus),
            bus_buf_val,
            base_line_wkt,
            candidate_vehicles_json_str,
        ))
        rows = cursor.fetchall()

        # Estrae consuntivo mezzi e totali dalla query SQL (colonne 7 e 8)
        rentals_consuntivo = json.loads(rows[0][7]) if rows and rows[0][7] else {}
        trip_totals = json.loads(rows[0][8]) if rows and rows[0][8] else {}


    grouped_steps = []
    total_distance = 0.0
    total_cost_sec = 0.0

    for row in rows:
        mode = row[1]
        label = row[2]
        dist_val = float(row[3] or 0.0)
        cost_val = float(row[4] or 0.0)
        geo_str = row[5]

        total_distance += dist_val
        total_cost_sec += cost_val

        edge_coords = []
        if geo_str:
            geo_obj = json.loads(geo_str)
            edge_coords = geo_obj.get("coordinates", [])

        can_merge = (
            not mode.startswith("TRANSFER_")
            and len(grouped_steps) > 0
            and grouped_steps[-1]["mode"] == mode
            and grouped_steps[-1]["label"] == label
        )

        if can_merge:
            grouped_steps[-1]["distance"] += dist_val
            grouped_steps[-1]["duration_sec"] += cost_val
            for idx, pt in enumerate(edge_coords):
                if idx == 0 and grouped_steps[-1]["coords"] and grouped_steps[-1]["coords"][-1] == pt:
                    continue
                grouped_steps[-1]["coords"].append(pt)
        else:
            grouped_steps.append({
                "mode": mode,
                "label": label,
                "distance": dist_val,
                "duration_sec": cost_val,
                "coords": list(edge_coords),
            })

    if not grouped_steps:
        return {"error": "Nessun percorso intermodale trovato."}

    grouped_steps[-1]["coords"].append([end_lon, end_lat])

    steps_json_array = []
    global_coordinates_list = []
    voice_parts = []

    for i, st in enumerate(grouped_steps):
        dist_int = round(st["distance"])
        mode = st["mode"]
        label = st["label"]

        if mode == "WALK":
            instr = f"A piedi su {label} per {dist_int} metri."
        elif mode == "SCOOTER":
            instr = f"In monopattino su {label} per {dist_int} metri."
        elif mode == "BIKE":
            instr = f"In bicicletta su {label} per {dist_int} metri."
        elif mode == "CAR":
            instr = f"In auto su {label} per {dist_int} metri."
        else:
            instr = f"{label}."

        voice_parts.append(instr.rstrip("."))

        steps_json_array.append({
            "step_index": i,
            "mode": mode,
            "street_name": label,
            "distance_meters": round(st["distance"], 1),
            "duration_sec": round(st["duration_sec"], 1),
            "instruction": instr,
            "geometry": {
                "type": "LineString",
                "coordinates": st["coords"],
            },
        })

        for pt in st["coords"]:
            if isinstance(pt, list) and len(pt) >= 2:
                is_duplicate = (
                    len(global_coordinates_list) > 0
                    and global_coordinates_list[-1]["lon"] == pt[0]
                    and global_coordinates_list[-1]["lat"] == pt[1]
                )
                if not is_duplicate:
                    global_coordinates_list.append({"lon": pt[0], "lat": pt[1]})

    voice_text = ". ".join(voice_parts) + "." if voice_parts else ""

    return {
        "steps": steps_json_array,
        "coordinates": global_coordinates_list,
        "voice_instructions": voice_text,
        "distance_meters": round(total_distance, 1),
        "total_cost_sec": round(total_cost_sec, 1),
        "rentals_consuntivo": rentals_consuntivo,
        "trip_totals": trip_totals,
    }


# ==============================================================================
# Mappa la tipologia estratta dal grafo (CAR, BIKE, SCOOTER) alla chiave
# di VERTICAL_SERVICES.
# ==============================================================================
def _map_vehicle_type_to_service_key(vehicle_type):

    vtype = str(vehicle_type).strip().upper()
    if vtype == "CAR":
        return "cars"
    if vtype == "BIKE":
        return "bikes"
    if vtype == "SCOOTER":
        return "scooters"
    return None


# ==============================================================================
# Interroga il microservizio verticale via REST API per verificare che il veicolo
# identificato da 'plate' esista e sia ancora disponibile (is_available == True).
# ==============================================================================
def _check_vertical_vehicle_availability(base_url, plate):
    try:
        response = requests.get(f"{base_url}/api/v1/vehicles/", timeout=5.0)
        if response.status_code != 200:
            return None

        geojson_data = response.json()
        features = geojson_data.get("features", [])
        target_plate = plate.strip().upper()

        for feature in features:
            props = feature.get("properties", {})
            current_plate = str(props.get("license_plate", "")).strip().upper()
            if current_plate == target_plate:
                is_available = bool(props.get("is_available", False))
                real_id = feature.get("id") or props.get("pk") or props.get("id")
                if is_available and real_id is not None:
                    return {
                        "id": int(real_id),
                        "license_plate": current_plate,
                        "is_available": True,
                    }
                return None
    except Exception as ex:
        logger.error(f"[GoGreen Availability Check] Errore su {base_url} per targa {plate}: {ex}")
    return None


# =========================================================================================
# Invia all'utente l'email di conferma del Biglietto Unico GoGreen con il QR Code Master
# =========================================================================================
def _send_gogreen_master_ticket_email(user, ticket_id, total_amount, rented_items, bus_items, qr_bytes):
    if not user.email:
        return

    qr_base64 = base64.b64encode(qr_bytes).decode("utf-8")

    rows_html = ""
    for item in rented_items:
        rows_html += f"""
        <tr>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;"><strong>{item['type']}</strong></td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;">{item['license_plate']}</td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd; color: #0f766e; font-weight: bold;">{item['unlock_code']}</td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;">&euro; {item['amount_paid']:.2f}</td>
        </tr>
        """

    for bus in bus_items:
        rows_html += f"""
        <tr>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;"><strong>BUS AMTAB</strong></td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;">Linea {bus['line']} ({bus['board_stop']} &rarr; {bus['alight_stop']})</td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd; color: #2563eb; font-weight: bold;">{bus['ticket_code']}</td>
            <td style="padding: 8px; border-bottom: 1px solid #ddd;">&euro; {bus['price_eur']:.2f}</td>
        </tr>
        """
    html_body = f"""
    <!DOCTYPE html>
    <html>
    <body style="font-family: Arial, sans-serif; color: #333;">
        <h2>GoGreen MaaS - Biglietto Unico Intermodale</h2>
        <p>Gentile <strong>{user.username}</strong>, il pagamento simulato di <strong>&euro; {total_amount:.2f}</strong> &egrave; stato confermato.</p>
        <p>Codice Biglietto Unico: <strong>{ticket_id}</strong></p>

        <table style="width: 100%; max-width: 600px; border-collapse: collapse; margin: 16px 0;">
            <thead>
                <tr style="background-color: #212529; color: #fff;">
                    <th style="padding: 8px; text-align: left;">Mezzo</th>
                    <th style="padding: 8px; text-align: left;">Dettaglio / Targa</th>
                    <th style="padding: 8px; text-align: left;">Codice Sblocco</th>
                    <th style="padding: 8px; text-align: left;">Importo</th>
                </tr>
            </thead>
            <tbody>
                {rows_html}
            </tbody>
        </table>

        <div style="border: 2px dashed #10b981; padding: 16px; text-align: center; max-width: 320px;">
            <h4>QR CODE MASTER UNIFICATO</h4>
            <img src="data:image/png;base64,{qr_base64}" width="220" height="220" alt="GoGreen Master QR">
        </div>
    </body>
    </html>
    """

    subject = f"GoGreen MaaS - Biglietto Unico ({ticket_id})"
    text_body = f"Biglietto Unico GoGreen {ticket_id} - Totale pagato: EUR {total_amount:.2f}"

    email = EmailMultiAlternatives(subject, text_body, "noreply@gogreen-maas.it", [user.email])
    email.attach_alternative(html_body, "text/html")
    email.attach(f"gogreen_ticket_{ticket_id}.png", qr_bytes, "image/png")
    email.send(fail_silently=True)


# ==============================================================================
# Endpoint esclusivo del tenant 'gogreen':
# Verifica tenant e autenticazione utente.
# Riverifica via REST API la disponibilita' effettiva di tutti i veicoli coinvolti.
# Simula l'incasso ed esegue il noleggio delegato a nome 'gogreen' sui servizi verticali.
# Assembla tutti i codici di sblocco in un unico QR Code Master (Biglietto Unico).
# ==============================================================================
def api_gogreen_intermodal_rent(request):

    if getattr(settings, "TENANT_NAME", "default") != "gogreen":
        return JsonResponse({"status": "error", "message": "Endpoint riservato a GoGreen."}, status=403)

    if request.method != "POST":
        return JsonResponse({"status": "error", "message": "Metodo non consentito. Usare POST."}, status=405)

    if not request.user.is_authenticated:
        return JsonResponse({
            "status": "unauthenticated",
            "message": "Effettua il login su GoGreen prima di procedere al noleggio.",
            "login_url": "/accounts/login/?next=/maas/"
        }, status=401)

    try:
        payload = json.loads(request.body)
    except json.JSONDecodeError:
        return JsonResponse({"status": "error", "message": "Payload JSON non valido."}, status=400)

    consuntivo = payload.get("rentals_consuntivo") or {}
    vehicles_to_rent = consuntivo.get("vehicles_to_rent") or []
    bus_tickets = consuntivo.get("bus_tickets") or []

    if not vehicles_to_rent and not bus_tickets:
        return JsonResponse({
            "status": "error",
            "message": "Nessun mezzo a noleggio o biglietto bus presente nel percorso selezionato."
        }, status=400)

                                            # Pre-check disponibilità sui servizi verticali (prima del pagamento)
    verified_vehicles = []
    for item in vehicles_to_rent:
        veh_type = str(item.get("type", "")).upper()
        plate = str(item.get("plate", "")).strip()
        service_key = _map_vehicle_type_to_service_key(veh_type)

        if not service_key or service_key not in VERTICAL_SERVICES:
            return JsonResponse({"status": "error", "message": f"Tipologia non supportata: {veh_type}"}, status=400)

        base_url = VERTICAL_SERVICES[service_key]
        remote_vehicle = _check_vertical_vehicle_availability(base_url, plate)

        if remote_vehicle is None:
            return JsonResponse({
                "status": "unavailable",
                "message": f"Il mezzo {veh_type} targato {plate} non e' piu' disponibile. Ricalcola il percorso."
            }, status=409)

        raw_min = float(item.get("duration_min") or 15.0)
        verified_vehicles.append({
            "type": veh_type,
            "service_key": service_key,
            "base_url": base_url,
            "remote_vehicle_id": remote_vehicle["id"],
            "plate": remote_vehicle["license_plate"],
            "duration_minutes": max(15, int(round(raw_min))),
            "estimated_price": float(item.get("total_price_eur") or 0.0),
        })
                                            # Simulazione pagamento e noleggio delegato via REST-API ("gogreen")
    gogreen_tx_id = f"GG-{uuid.uuid4().hex[:10].upper()}"
    rented_results = []
    total_paid_eur = 0.0

    for v_req in verified_vehicles:
        rent_endpoint = f"{v_req['base_url']}/api/v1/vehicles/rent/"
        rent_payload = {
            "username": "gogreen",
            "vehicle_id": v_req["remote_vehicle_id"],
            "duration_minutes": v_req["duration_minutes"],
            "user_email": request.user.email,
        }

        try:
            resp = requests.post(rent_endpoint, json=rent_payload, timeout=10.0)
            resp_data = resp.json() if resp.content else {}
        except Exception as req_err:
            logger.error(f"[GoGreen Rent] Errore chiamata REST verso {rent_endpoint}: {req_err}")
            return JsonResponse({
                "status": "error",
                "message": f"Errore di comunicazione con il servizio {v_req['service_key']}."
            }, status=502)

        if resp.status_code not in (200, 201) or resp_data.get("status") != "success":
            err_msg = resp_data.get("message", "Errore dal microservizio verticale.")
            return JsonResponse({
                "status": "error",
                "message": f"Noleggio fallito per {v_req['type']} ({v_req['plate']}): {err_msg}"
            }, status=400)

        paid_piece = float(resp_data.get("amount_paid") or v_req["estimated_price"])
        total_paid_eur += paid_piece

        rented_results.append({
            "type": v_req["type"],
            "license_plate": resp_data.get("license_plate", v_req["plate"]),
            "unlock_code": resp_data.get("unlock_code"),
            "booking_id": resp_data.get("booking_id"),
            "duration_minutes": v_req["duration_minutes"],
            "amount_paid": round(paid_piece, 2),
        })

                                            # Gestione eventuali tratte Bus AMTAB incluse nel percorso
    issued_bus_tickets = []
    for bus in bus_tickets:
        bus_price = float(bus.get("ticket_price_eur") or 1.00)
        total_paid_eur += bus_price
        line_val = bus.get("line")
        line_str = ", ".join(line_val) if isinstance(line_val, list) else str(line_val or "AMTAB")
        board_val = bus.get("board_stop")
        board_str = board_val[0] if isinstance(board_val, list) and board_val else str(board_val or "Fermata")
        alight_val = bus.get("alight_stop")
        alight_str = alight_val[0] if isinstance(alight_val, list) and alight_val else str(alight_val or "Destinazione")

        issued_bus_tickets.append({
            "line": line_str,
            "board_stop": board_str,
            "alight_stop": alight_str,
            "ticket_code": f"BUS-{uuid.uuid4().hex[:6].upper()}",
            "price_eur": round(bus_price, 2),
        })

    total_paid_eur = round(total_paid_eur, 2)

                                                # Generazione QR Code Master unificato (Biglietto Unico)
    master_qr_payload = {
        "issuer": "GoGreen MaaS Bari",
        "ticket_id": gogreen_tx_id,
        "passenger": request.user.username,
        "total_paid_eur": total_paid_eur,
        "vehicles": [
            {"type": r["type"], "plate": r["license_plate"], "unlock_code": r["unlock_code"]}
            for r in rented_results
        ],
        "bus_tickets": [
            {"line": b["line"], "code": b["ticket_code"]}
            for b in issued_bus_tickets
        ],
    }

    qr_bytes = generate_rental_qr_bytes(json.dumps(master_qr_payload, ensure_ascii=False))
    master_qr_base64 = base64.b64encode(qr_bytes).decode("utf-8")

    try:
        _send_gogreen_master_ticket_email(
            request.user, gogreen_tx_id, total_paid_eur,
            rented_results, issued_bus_tickets, qr_bytes
        )
    except Exception as mail_err:
        logger.warning(f"[GoGreen Rent] Errore invio email riepilogo: {mail_err}")

    return JsonResponse({
        "status": "success",
        "ticket_id": gogreen_tx_id,
        "total_paid_eur": total_paid_eur,
        "rented_vehicles": rented_results,
        "bus_tickets": issued_bus_tickets,
        "master_qr_base64": master_qr_base64,
    }, status=201)
