# Copyright (c) 2026 Francesco Settembrini

# HUB centralizzato dei monitor asincroni e paralleli

import time
import threading
from django.utils import timezone
from datetime import timedelta
from django.core.mail import EmailMultiAlternatives
from django.conf import settings
from django import db


def send_timeout_email(user, booking):
    # Invia una mail su Mailpit avvisando l'utente del ritardo e della perdita del denaro.
    subject = f"Reservation Expired - Rental ID {booking.id}"
    targa = booking.vehicle.license_plate if booking.vehicle else "N/A"

    html_content = f"""
    <!DOCTYPE html>
    <html>
    <head>
        <style>
            body {{ font-family: Arial, sans-serif; color: #333; line-height: 1.4; }}
            .container {{ padding: 20px; border: 1px solid #e2e8f0; max-width: 500px; }}
            .danger-text {{ color: #dc2626; font-weight: bold; }}
        </style>
    </head>
    <body>
        <div class="container">
            <h3>Rentals Service - Bari</h3>
            <h2>Dear {user.username},</h2>
            <p>We are sorry to inform you that your reservation for the vehicle <strong>{targa}</strong> (Rental ID: {booking.id}) has been <span class="danger-text">automatically cancelled</span>.</p>
            <p>According to our corporate policy, users must unlock the vehicle within <strong>30 minutes</strong> from the payment transaction. Since this time limit has been exceeded, you have lost the rental rights and the amount already paid cannot be refunded.</p>
            <p>The vehicle has been successfully locked and re-introduced into our fleet for other customers.</p>
            <br>
            <p>Best regards,<br><strong>Rentals Team</strong></p>
        </div>
    </body>
    </html>
    """
    text_content = f"Dear {user.username},\n\nYour reservation for vehicle {targa} has been cancelled for exceeding the 30-minute limit."

    email = EmailMultiAlternatives(subject, text_content, 'noreply@yourdomain.com', [user.email])
    email.attach_alternative(html_content, "text/html")
    email.send(fail_silently=True)
    print(f"   [EMAIL SENT] Notifica di annullamento recapitata a {user.email}")


def start_rentals_monitor():
    # Attesa iniziale per garantire che il database PostGIS sia pronto
    time.sleep(5)

    # Import locale interno per evitare l'errore AppRegistryNotReady all'avvio di Django
    from rentals.models import Booking

    while True:
        try:
            # PROTEZIONE THREAD STEP 1: Chiude i canali sporchi o obsoleti prima di interrogare PostGIS
            db.close_old_connections()

            now = timezone.now()

            # Stampa di presenza continua ad ogni ciclo di verifica
            #print(f"[{now.strftime('%H:%M:%S')}] [M2M HUB THREAD] Analisi flotta in corso...")

            # POLICY 1: Timeout sblocco (Annullamento dopo 30 minuti dal pagamento)
            soglia_prenotazione = now - timedelta(minutes=30)
            expired_reservations = Booking.objects.filter(status='reserved', timestamp__lt=soglia_prenotazione)

            for rental in expired_reservations:
                print(f"[{now.strftime('%H:%M:%S')}] RITARDO PRENOTAZIONE: Annullamento Rental ID {rental.id}.")

                rental.status = 'cancelled'
                rental.save()

                if rental.vehicle:
                    rental.vehicle.is_available = True
                    rental.vehicle.is_locked = True
                    rental.vehicle.save()

                if rental.user:
                    send_timeout_email(rental.user, rental)

            # POLICY 2: Fine tempo di guida (start_time + duration_minutes)
            active_rentals = Booking.objects.filter(status='active')

            for rental in active_rentals:
                # Calcolo manuale della scadenza basato sulla durata memorizzata in minuti
                if rental.start_time and (rental.start_time + timedelta(minutes=rental.duration_minutes) < now):
                    vehicle_plate = rental.vehicle.license_plate if rental.vehicle else "N/A"
                    print(f"[{now.strftime('%H:%M:%S')}] FINE CORSA: Tempo esaurito per Rental ID {rental.id} - Vehicle: {vehicle_plate}")

                    rental.status = 'completed'
                    rental.actual_end_time = now
                    rental.save()

                    if rental.vehicle:
                        rental.vehicle.is_locked = True
                        rental.vehicle.is_available = True
                        rental.vehicle.save()

        except Exception as e:
            print(f"[ERRORE THREAD BACKGROUND]: {str(e)}")

        finally:
            # PROTEZIONE THREAD STEP 2: Rilascia la connessione prima di andare in sleep
            db.close_old_connections()

        # Intervallo dinamico: 10 secondi in sviluppo (DEBUG), 60 secondi in produzione
        if settings.DEBUG:
            time.sleep(10)
        else:
            time.sleep(60)


# =============================================================================
# INIZIALIZZATORE DELL'HUB (Lancia tutti i monitor registrati)
# =============================================================================
def launch_all_monitors():
    print("=== [M2M HUB] Inizializzazione di tutti i monitor asincroni da async_monitors.py... ===")

    # Lancio del Monitor 1 (Gestione scadenze flotta e noleggi)
    rentals_thread = threading.Thread(target=start_rentals_monitor, daemon=True)
    rentals_thread.start()
