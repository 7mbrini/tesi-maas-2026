# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render, redirect, get_object_or_404
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.urls import reverse
from django.db import transaction
from django.conf import settings
from django.http import HttpResponse, JsonResponse
from django.utils import timezone
from django.core.mail import EmailMultiAlternatives
import os
import json
import decimal
import io
import base64
import uuid
import qrcode
import requests
from xhtml2pdf import pisa

from utils.logs import log_print, log_clear
from rentals.models import Booking
from payments.models import PaymentTransaction
from vehicles.models import Vehicle
from .forms import PaymentInitiateForm, PaymentPayForm

GOGREEN_VERTICAL_SERVICES = {
    "cars": os.environ.get("RENTALCARS_URL", "http://rentalcars-web:8000"),
    "bikes": os.environ.get("RENTALBIKES_URL", "http://rentalbikes-web:8000"),
    "scooters": os.environ.get("RENTALSCOOTERS_URL", "http://rentalscooters-web:8000"),
}


def _is_gogreen_tenant():
    return getattr(settings, "TENANT_NAME", "default") == "gogreen"
def payment_initiate(request, vehicle_id):
    vehicle = get_object_or_404(Vehicle, id=vehicle_id)
    if request.method == 'POST':
        form = PaymentInitiateForm(request.POST)
        if form.is_valid():
            minutes = form.cleaned_data['rental_duration_minutes']
            total_hours = float(minutes) / 60.0
            unlock_cost = float(vehicle.unlock_cost)
            time_cost = float(vehicle.hourly_rate) * total_hours
            total_amount = unlock_cost + time_cost

            request.session['pending_amount'] = f"{total_amount:.2f}"
            request.session['unlock_cost_breakdown'] = f"{unlock_cost:.2f}"
            request.session['time_cost_breakdown'] = f"{time_cost:.2f}"
            request.session['rental_duration_minutes'] = minutes
            request.session['license_plate'] = vehicle.license_plate
            request.session['selected_vehicle_id'] = vehicle.id
            return redirect('payment_pay')
    else:
        form = PaymentInitiateForm()

    return render(request, 'payments/payment_initiate.html', {
        'form': form,
        'vehicle_plate': vehicle.license_plate,
    })


def payment_initiate_maas(request):
    """Salva in sessione il consuntivo intermodale di GoGreen e avvia il flusso di pagamento."""
    if not _is_gogreen_tenant() or request.method != 'POST':
        return JsonResponse({'status': 'error', 'message': 'Richiesta non valida.'}, status=400)

    try:
        payload = json.loads(request.body)
    except json.JSONDecodeError:
        return JsonResponse({'status': 'error', 'message': 'JSON non valido.'}, status=400)

    consuntivo = payload.get('rentals_consuntivo') or {}
    totals = payload.get('trip_totals') or {}
    fee = float(payload.get('gogreen_service_fee_eur') or 1.50)

    if not consuntivo.get('vehicles_to_rent') and not consuntivo.get('bus_tickets'):
        return JsonResponse({'status': 'error', 'message': 'Nessun mezzo da noleggiare nel percorso.'}, status=400)

    grand_total = float(totals.get('total_price_eur') or 0.0) + fee
    request.session['maas_consuntivo'] = consuntivo
    request.session['maas_trip_totals'] = totals
    request.session['maas_service_fee'] = f"{fee:.2f}"
    request.session['maas_route_geometry'] = payload.get('route_geometry') or {}
    request.session['pending_amount'] = f"{grand_total:.2f}"
    request.session.modified = True

    return JsonResponse({'status': 'ok', 'redirect_url': reverse('payment_pay')})




@login_required
def payment_pay(request):
    if _is_gogreen_tenant():
        return _gogreen_payment_pay(request)
    return _vertical_payment_pay(request)


@login_required
def payment_process(request):
    if _is_gogreen_tenant():
        return _gogreen_payment_process(request)
    return _vertical_payment_process(request)


@login_required
def payment_success(request, token):
    if _is_gogreen_tenant():
        return _gogreen_payment_success(request, token)
    return _vertical_payment_success(request, token)


@login_required
def download_ticket_pdf(request, token, license_plate):
    if _is_gogreen_tenant():
        return _gogreen_download_ticket_pdf(request, token, license_plate)
    return _vertical_download_ticket_pdf(request, token, license_plate)


@login_required
def payment_failure(request):
    return render(request, 'payments/payment_failure.html')
def _vertical_payment_pay(request):
    pending_amount = request.session.get('pending_amount', '0.00')
    if request.method == 'POST':
        form = PaymentPayForm(request.POST)
        if form.is_valid():
            request.session['pending_amount'] = pending_amount
            return redirect('payment_process')
    else:
        form = PaymentPayForm(initial={'amount': pending_amount})

    return render(request, 'payments/payment_pay.html', {
        'form': form,
        'is_gogreen': False,
        'unlock_cost': request.session.get('unlock_cost_breakdown', '0.00'),
        'time_cost': request.session.get('time_cost_breakdown', '0.00'),
        'duration_minutes': request.session.get('rental_duration_minutes', 0),
        'license_plate': request.session.get('license_plate', ''),
    })


def _vertical_payment_process(request):
    amount_str = request.session.get('pending_amount')
    duration_minutes = request.session.get('rental_duration_minutes', 60)
    vehicle_id = request.session.get('selected_vehicle_id')

    if not amount_str or not vehicle_id:
        messages.error(request, "No pending transaction or vehicle found.")
        return redirect('payment_initiate', vehicle_id=vehicle_id if vehicle_id else 1)

    try:
        amount_decimal = decimal.Decimal(amount_str)
        vehicle = get_object_or_404(Vehicle, id=vehicle_id)
        with transaction.atomic():
            new_booking = Booking.objects.create(
                user=request.user, vehicle=vehicle, status='reserved', duration_minutes=duration_minutes
            )
            PaymentTransaction.objects.create(
                rental=new_booking, user=request.user, amount=amount_decimal,
                status='completed', is_paid=True, gateway_transaction_id=str(uuid.uuid4())
            )
            vehicle.is_available = False
            vehicle.save()
        token = new_booking.check_code
        qr = qrcode.QRCode(version=1, box_size=10, border=4)
        qr.add_data(token)
        qr.make(fit=True)
        img = qr.make_image(fill_color="black", back_color="white")
        buffer = io.BytesIO()
        img.save(buffer, format="PNG")
        qr_bytes = buffer.getvalue()

        request.session['success_qr_base64'] = base64.b64encode(qr_bytes).decode('utf-8')
        license_plate = request.session.get('license_plate', vehicle.license_plate)

        try:
            send_confirmation_email(request.user, new_booking, token, license_plate, qr_bytes)
        except Exception as mail_err:
            print(f"[WEB] Errore non bloccante nell'invio della mail: {str(mail_err)}")

        request.session.pop('pending_amount', None)
        request.session.pop('rental_duration_minutes', None)
        request.session.pop('selected_vehicle_id', None)
        return redirect(reverse('payment_success', args=[token]))
    except decimal.InvalidOperation:
        messages.error(request, "Invalid amount format. Transaction failed.")
        return redirect('payment_failure')
    except Exception as e:
        messages.error(request, f"A database error occurred: {e}. Transaction failed.")
        return redirect('payment_failure')


def _vertical_payment_success(request, token):
    return render(request, 'payments/payment_success.html', {
        'is_gogreen': False,
        'token': token,
        'qr_base64': request.session.pop('success_qr_base64', None),
        'license_plate': request.session.pop('license_plate', ''),
    })


def send_confirmation_email(user, rental, token, license_plate, qr_bytes):
    subject = "Payment Confirmation - Unlock Ticket"
    qr_base64 = base64.b64encode(qr_bytes).decode('utf-8')
    tx = rental.transactions.first()
    amount_val = tx.amount if tx else "0.00"
    html_template = f"""<!DOCTYPE html><html><body style="font-family: Arial, sans-serif; color: #333;">
        <h3>Rentals Service Bari Corso Cavour 123</h3><h2>Thank you for your purchase, {user.username}!</h2>
        <p>Your payment of <strong>&euro;{amount_val}</strong> has been processed successfully.</p>
        <p>Vehicle: <strong>{license_plate}</strong> | Unlock Code: <strong>{token}</strong></p>
        <img src="data:image/png;base64,{qr_base64}" width="200" height="200" alt="QR Code">
    </body></html>"""
    text_content = f"Thank you {user.username}. Vehicle: {license_plate} | Unlock code: {token}"
    email = EmailMultiAlternatives(subject, text_content, 'noreply@yourdomain.com', [user.email])
    email.attach_alternative(html_template, "text/html")
    email.attach(f'ticket_{token}.png', qr_bytes, 'image/png')
    email.send(fail_silently=True)
def _vertical_download_ticket_pdf(request, token, license_plate):
    rental = get_object_or_404(Booking, check_code=token, user=request.user)
    tx = rental.transactions.first()
    amount_val = tx.amount if tx else "0.00"
    gateway_id = tx.gateway_transaction_id if tx else "N/A"

    qr = qrcode.QRCode(version=1, box_size=10, border=1)
    qr.add_data(token)
    qr.make(fit=True)
    img = qr.make_image(fill_color="black", back_color="white")
    qr_buffer = io.BytesIO()
    img.save(qr_buffer, format="PNG")
    qr_base64 = base64.b64encode(qr_buffer.getvalue()).decode('utf-8')
    current_timestamp = timezone.now().strftime("%d/%m/%Y %H:%M")

    pdf_template = f"""<!DOCTYPE html><html><head><style>@page {{ size: letter; margin: 15mm; }} body {{ font-family: Helvetica, Arial, sans-serif; color: #333; }}</style></head>
    <body><h2>Rentals Service Bari Corso Cavour 123</h2><h1>RECEIPT &amp; UNLOCK TICKET</h1>
    <p><strong>Date:</strong> {current_timestamp} | <strong>User:</strong> {request.user.username} ({request.user.email})</p>
    <p><strong>Total Amount:</strong> &euro; {amount_val} | <strong>Transaction ID:</strong> {gateway_id}</p>
    <p><strong>Vehicle License Plate:</strong> {license_plate} | <strong>Unlock Code:</strong> {rental.check_code}</p>
    <div style="text-align: center; margin-top: 20px;"><img src="data:image/png;base64,{qr_base64}" width="220" height="220" /></div>
    </body></html>"""

    response = HttpResponse(content_type='application/pdf')
    response['Content-Disposition'] = f'attachment; filename="ticket_{token}.pdf"'
    pisa_status = pisa.CreatePDF(pdf_template, dest=response)
    if pisa_status.err:
        return HttpResponse('An error occurred while generating your PDF ticket.', status=500)
    return response


# ==============================================================================
# FUNZIONI DEDICATE GOGREEN (ORCHESTRATORE INTERMODALE IN MEMORIA DI SESSIONE)
# ==============================================================================

def _gogreen_check_availability(base_url, plate):
    try:
        resp = requests.get(f"{base_url}/api/v1/vehicles/", timeout=5.0)
        if resp.status_code != 200:
            return None
        target = plate.strip().upper()
        for feat in resp.json().get("features", []):
            props = feat.get("properties", {})
            if str(props.get("license_plate", "")).strip().upper() == target:
                real_id = feat.get("id") or props.get("pk") or props.get("id")
                if bool(props.get("is_available", False)) and real_id is not None:
                    return {"id": int(real_id), "license_plate": target}
                return None
    except Exception:
        return None
    return None
def _gogreen_payment_pay(request):
    consuntivo = request.session.get('maas_consuntivo')
    pending_amount = request.session.get('pending_amount', '0.00')
    if not consuntivo:
        messages.error(request, "Nessun percorso intermodale in attesa di pagamento.")
        return redirect('maas_home')

    if request.method == 'POST':
        form = PaymentPayForm(request.POST)
        if form.is_valid():
            return redirect('payment_process')
    else:
        form = PaymentPayForm(initial={'amount': pending_amount})

    vehicles_ctx = [
        {
            'type': v.get('type', ''),
            'plate': v.get('plate', ''),
            'duration_min': v.get('duration_min', 15),
            'price_str': f"{float(v.get('total_price_eur') or 0.0):.2f}",
        }
        for v in consuntivo.get('vehicles_to_rent', [])
    ]
    buses_ctx = [
        {
            'line_str': ", ".join(b['line']) if isinstance(b.get('line'), list) else str(b.get('line', 'AMTAB')),
            'price_str': f"{float(b.get('ticket_price_eur') or 1.0):.2f}",
        }
        for b in consuntivo.get('bus_tickets', [])
    ]

    return render(request, 'payments/payment_pay.html', {
        'form': form,
        'is_gogreen': True,
        'maas_vehicles': vehicles_ctx,
        'maas_buses': buses_ctx,
        'gogreen_fee': request.session.get('maas_service_fee', '1.50'),
    })


def _gogreen_payment_process(request):
    consuntivo = request.session.get('maas_consuntivo')
    pending_amount = request.session.get('pending_amount', '0.00')
    if not consuntivo:
        messages.error(request, "Sessione di checkout scaduta.")
        return redirect('payment_failure')

    service_map = {"CAR": "cars", "BIKE": "bikes", "SCOOTER": "scooters"}
    verified = []
    for item in consuntivo.get('vehicles_to_rent', []):
        vtype = str(item.get('type', '')).upper()
        plate = str(item.get('plate', '')).strip()
        skey = service_map.get(vtype)
        base_url = GOGREEN_VERTICAL_SERVICES.get(skey)
        remote = _gogreen_check_availability(base_url, plate) if base_url else None
        if not remote:
            messages.error(request, f"Il mezzo {vtype} ({plate}) non e' piu' disponibile.")
            return redirect('payment_failure')
        verified.append({
            'type': vtype, 'base_url': base_url, 'remote_id': remote['id'],
            'plate': remote['license_plate'],
            'duration': max(15, int(round(float(item.get('duration_min') or 15)))),
            'price': float(item.get('total_price_eur') or 0.0),
        })

    rented_vehicles = []
    for v_req in verified:
        resp = requests.post(f"{v_req['base_url']}/api/v1/vehicles/rent/", json={
            'username': 'gogreen', 'vehicle_id': v_req['remote_id'],
            'duration_minutes': v_req['duration'], 'user_email': request.user.email,
        }, timeout=10.0)
        rdata = resp.json() if resp.content else {}
        if resp.status_code not in (200, 201) or rdata.get('status') != 'success':
            err_detail = rdata.get('message') or f"HTTP {resp.status_code}: {resp.text[:150]}"
            messages.error(request, f"Errore prenotazione {v_req['type']} ({v_req['plate']}): {err_detail}")
            return redirect('payment_failure')
        rented_vehicles.append({
            'type': v_req['type'], 'license_plate': rdata.get('license_plate', v_req['plate']),
            'unlock_code': rdata.get('unlock_code'),
            'amount_paid': f"{float(rdata.get('amount_paid') or v_req['price']):.2f}",
        })
    bus_tickets = [
        {
            'line': ", ".join(b['line']) if isinstance(b.get('line'), list) else str(b.get('line', 'AMTAB')),
            'ticket_code': f"BUS-{uuid.uuid4().hex[:6].upper()}",
            'price': f"{float(b.get('ticket_price_eur') or 1.0):.2f}",
        }
        for b in consuntivo.get('bus_tickets', [])
    ]

    ticket_id = f"GG-{uuid.uuid4().hex[:8].upper()}"
    master_payload = json.dumps({
        'issuer': 'GoGreen MaaS', 'ticket_id': ticket_id, 'user': request.user.username,
        'vehicles': [{'type': r['type'], 'plate': r['license_plate'], 'code': r['unlock_code']} for r in rented_vehicles],
        'buses': [{'line': b['line'], 'code': b['ticket_code']} for b in bus_tickets],
    }, ensure_ascii=False)

    qr = qrcode.QRCode(version=1, box_size=10, border=4)
    qr.add_data(master_payload)
    qr.make(fit=True)
    buf = io.BytesIO()
    qr.make_image(fill_color="black", back_color="white").save(buf, format="PNG")
    qr_b64 = base64.b64encode(buf.getvalue()).decode('utf-8')

    route_geometry = request.session.pop('maas_route_geometry', {})
    gogreen_fee = request.session.get('maas_service_fee', '1.50')
    full_maas_record = {
        'ticket_id': ticket_id, 'total_paid': pending_amount, 'gogreen_fee': gogreen_fee,
        'rented_vehicles': rented_vehicles, 'bus_tickets': bus_tickets,
        'steps': route_geometry.get('steps', []),
        'voice_instructions': route_geometry.get('voice_instructions', ''),
        'distance_meters': route_geometry.get('distance_meters', 0),
        'total_cost_sec': route_geometry.get('total_cost_sec', 0),
    }

    with transaction.atomic():
        gg_booking = Booking.objects.create(
            user=request.user, vehicle=None, status='reserved',
            duration_minutes=max(15, int(round(float(route_geometry.get('total_cost_sec', 900)) / 60.0))),
            maas_route_data=full_maas_record,
        )
        PaymentTransaction.objects.create(
            rental=gg_booking, user=request.user, amount=decimal.Decimal(pending_amount),
            status='completed', is_paid=True, gateway_transaction_id=ticket_id,
        )

    request.session['gogreen_ticket_data'] = {
        'token': ticket_id, 'qr_base64': qr_b64, 'total_paid': pending_amount,
        'rented_vehicles': rented_vehicles, 'bus_tickets': bus_tickets, 'gogreen_fee': gogreen_fee,
    }
    request.session.pop('maas_consuntivo', None)
    request.session.pop('pending_amount', None)
    return redirect(reverse('payment_success', args=[ticket_id]))



def _gogreen_payment_success(request, token):
    tdata = request.session.get('gogreen_ticket_data') or {}
    return render(request, 'payments/payment_success.html', {
        'is_gogreen': True, 'token': token, 'license_plate': 'UNIFIED-MAAS',
        'qr_base64': tdata.get('qr_base64'), 'rented_vehicles': tdata.get('rented_vehicles', []),
        'bus_tickets': tdata.get('bus_tickets', []),
    })


def _gogreen_download_ticket_pdf(request, token, license_plate):
    tdata = request.session.get('gogreen_ticket_data') or {}
    rows_html = "".join(
        f"<tr><td>{r['type']}</td><td>{r['license_plate']}</td><td><strong>{r['unlock_code']}</strong></td><td>&euro;{r['amount_paid']}</td></tr>"
        for r in tdata.get('rented_vehicles', [])
    ) + "".join(
        f"<tr><td>BUS AMTAB</td><td>Linea {b['line']}</td><td><strong>{b['ticket_code']}</strong></td><td>&euro;{b['price']}</td></tr>"
        for b in tdata.get('bus_tickets', [])
    )
    pdf_html = f"""<!DOCTYPE html><html><body style="font-family: Helvetica, Arial, sans-serif;">
    <h2>GoGreen MaaS Bari &ndash; Biglietto Unico Intermodale ({token})</h2>
    <p><strong>Passenger:</strong> {request.user.username} | <strong>Total Paid:</strong> &euro;{tdata.get('total_paid', '0.00')} (incl. &euro;{tdata.get('gogreen_fee', '1.50')} GoGreen Fee)</p>
    <table border="1" cellpadding="6" cellspacing="0" width="100%"><tr><th>Service</th><th>Plate / Line</th><th>Unlock Code</th><th>Price</th></tr>{rows_html}</table>
    <div style="text-align:center; margin-top:20px;"><img src="data:image/png;base64,{tdata.get('qr_base64', '')}" width="210" height="210" /></div>
    </body></html>"""
    resp = HttpResponse(content_type='application/pdf')
    resp['Content-Disposition'] = f'attachment; filename="gogreen_ticket_{token}.pdf"'
    pisa.CreatePDF(pdf_html, dest=resp)
    return resp
