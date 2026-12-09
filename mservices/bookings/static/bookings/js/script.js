// Copyright (c) 2026 Francesco Settembrini

let map;
let routePolyline = null;
let userMarker = null;
let destinationMarker = null;
let activeBookingsData = [];
let routeTextRegistry = {};
let currentBookingId = null;
let fleetLayerGroup = null;
let routingLayerGroup = null;

document.addEventListener("DOMContentLoaded", function () {
    initializeMap();
    fetchBookingHistory();
});

function initializeMap() {
    let bariCenter = [41.117143, 16.871871];
    map = L.map('mapId', {
        center: bariCenter,
        zoom: 14,
        minZoom: 10,
        maxZoom: 20
    });

    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
        maxZoom: 20,
        attribution: '&copy; OpenStreetMap contributors',
        referrerPolicy: 'no-referrer-when-downgrade'
    }).addTo(map);

    fleetLayerGroup = L.layerGroup().addTo(map);
    routingLayerGroup = L.layerGroup().addTo(map);

    fetchFullFleet();
}
function createCamaleonteIcon(colorSuffix, isBlinking = false) {
    const personality = window.currentPersonality || document.getElementById("current-personality-tag")?.value || "rentalcars";

    let iconPrefix = "car";
    if (personality === "rentalbikes") iconPrefix = "bike";
    if (personality === "rentalscooters") iconPrefix = "scooter";

    const iconPath = `/static/icons/${iconPrefix}_${colorSuffix}.svg`;
    const blinkingClass = isBlinking ? 'marker-blinking' : '';

    return L.icon({
        iconUrl: iconPath,
        iconSize: [40,40],
        iconAnchor: [20,20],
        popupAnchor: [0, -18],
        className: blinkingClass
    });
}

function fetchFullFleet() {
    if (window.currentPersonality === "gogreen") {
        fleetLayerGroup.clearLayers();
        return;
    }

    const url = '/api/v1/vehicles/';
    fetch(url)
        .then(response => response.json())
        .then(data => {
            fleetLayerGroup.clearLayers();
            const vehicles = data.vehicles || data.features || (Array.isArray(data) ? data : []);

            vehicles.forEach(v => {
                const lat = parseFloat(v.lat || v.location_y || (v.geometry ? v.geometry.coordinates[1] : 0));
                const lon = parseFloat(v.lon || v.location_x || (v.geometry ? v.geometry.coordinates[0] : 0));
                const props = v.properties || v;
                const plate = props.license_plate || "N/A";
                const isAvailable = props.is_available !== undefined ? props.is_available : true;

                if (lat && lon) {
                    const colorSuffix = isAvailable ? 'green' : 'red';
                    const currentIcon = createCamaleonteIcon(colorSuffix, false);
                    const vehicleMarker = L.marker([lat, lon], { icon: currentIcon });
                    vehicleMarker.bindPopup(`<b>Vehicle Info</b><br>Plate: ${plate}<br>Status: ${isAvailable ? "Available" : "Rented / Reserved"}`);
                    vehicleMarker.setZIndexOffset(0);
                    fleetLayerGroup.addLayer(vehicleMarker);
                }
            });
        })
        .catch(error => console.error("[MaaS Fleet] Error parsing fleet payload:", error));
}
function fetchBookingHistory() {
    const currentUsername = document.getElementById("current-username")?.value || "admin";
    const url = `/api/v1/booking-history/?username=${encodeURIComponent(currentUsername)}`;

    fetch(url)
        .then(response => response.json())
        .then(data => {
            if (data.status === "success" && data.bookings && data.bookings.length > 0) {
                activeBookingsData = data.bookings;
                renderBookingTiles(data.bookings);
            } else {
                showEmptyAlert();
            }
        })
        .catch(error => {
            console.error("[MaaS Error] Fetching booking history failed:", error);
            showEmptyAlert();
        });
}

function renderBookingTiles(bookings) {
    const container = document.getElementById("bookings-accordion");
    if (!container) return;
    container.innerHTML = "";

    bookings.forEach((b) => {
        const collapseId = `collapse-${b.booking_id}`;
        const headerId = `heading-${b.booking_id}`;
        const qrImageTag = b.qr_code_base64
            ? `<img src="data:image/png;base64,${b.qr_code_base64}" width="160" height="160" style="object-fit: contain;"/>`
            : `<div class="text-muted small py-4">QR-Code Scanner Missing</div>`;

        let codesSectionHtml = `
            <div class="mb-3">
                <div class="small text-secondary fw-bold mb-1" style="font-size: 10px;">KEYPAD ACTIVATION CODE</div>
                <div class="activation-border d-inline-block mx-auto">${b.unlock_code}</div>
            </div>`;
        let btnLabel = "Locate on Map";
        if (b.is_gogreen && b.maas_route_data) {
            const mdata = b.maas_route_data;
            let itemsHtml = '';
            (mdata.rented_vehicles || []).forEach(v => {
                itemsHtml += `<div class="d-flex justify-content-between border-bottom py-1"><span><b>${v.type}</b> [${v.license_plate}]</span><span class="text-success fw-bold">${v.unlock_code}</span></div>`;
            });
            (mdata.bus_tickets || []).forEach(bus => {
                itemsHtml += `<div class="d-flex justify-content-between border-bottom py-1"><span><b>BUS</b> (Linea ${bus.line})</span><span class="text-primary fw-bold">${bus.ticket_code}</span></div>`;
            });
            codesSectionHtml = `
                <div class="mb-2 text-start small bg-light p-2 rounded border">
                    <div class="fw-bold text-secondary mb-1" style="font-size: 10px;">UNLOCK CODES &amp; BUS TICKETS</div>
                    ${itemsHtml || '<div class="text-muted">Unified Ticket</div>'}
                </div>`;
            btnLabel = "Show Intermodal Route on Map";
        }

        const tile = document.createElement("div");
        tile.className = "card booking-tile mb-3 shadow-sm";
        tile.innerHTML = `
            <div class="booking-header" id="${headerId}" data-bs-toggle="collapse" data-bs-target="#${collapseId}" aria-expanded="false" aria-controls="${collapseId}">
                <div class="row align-items-center">
                    <div class="col-auto">
                        <div style="background-color: #E6F4F1; width: 40px; height: 40px; border-radius: 20px; display: flex; align-items: center; justify-content: center;">
                            <span style="color: #0F766E; font-weight: bold;">#</span>
                        </div>
                    </div>
                    <div class="col text-start">
                        <div class="fw-bold text-secondary" style="font-size: 12px;">ID: ${b.booking_id} <span style="color: #0F766E;">${b.license_plate}</span></div>
                        <div class="text-muted small" style="font-size: 12px;">${b.date} ${b.time}</div>
                    </div>
                    <div class="col-auto text-end font-weight-bold" style="color: #0F766E; font-size: 14px;">▼</div>
                </div>
            </div>
            <div id="${collapseId}" class="collapse" aria-labelledby="${headerId}" data-bs-parent="#bookings-accordion">
                <div class="card-body border-top p-3 text-center">
                    ${codesSectionHtml}
                    <div class="mb-3">
                        <div class="small text-secondary fw-bold mb-2" style="font-size: 10px;">SCAN QR-CODE ON READER</div>
                        <div class="qr-container border shadow-sm mx-auto">${qrImageTag}</div>
                    </div>
                    <button class="btn text-white w-100 py-2 fw-bold shadow-sm mt-2" style="background-color: #0F766E; border-radius: 8px; font-size: 12px;" onclick="locateOnMap(${b.booking_id})">${btnLabel}</button>
                </div>
            </div>`;
        container.appendChild(tile);
    });
}

function resetNarratorButton() {
    const btn = document.getElementById("btnBookingsNarrator");
    if (btn) {
        btn.innerText = "Start Narrator";
        btn.classList.remove("btn-danger");
        btn.classList.add("btn-success");
    }
}

function stopBookingsNarrator() {
    if ('speechSynthesis' in window) {
        window.speechSynthesis.cancel();
    }
    resetNarratorButton();
}

function toggleBookingsNarrator() {
    if (!('speechSynthesis' in window)) return;

    if (window.speechSynthesis.speaking) {
        stopBookingsNarrator();
        return;
    }

    if (currentBookingId === null || !routeTextRegistry[currentBookingId]) {
        alert("Please select a booking card and show its route on the map first.");
        return;
    }

    const utterance = new SpeechSynthesisUtterance(routeTextRegistry[currentBookingId]);
    //utterance.lang = window.currentPersonality === 'gogreen' ? 'it-IT' : 'en-US';
    utterance.lang = 'it-IT';
    utterance.rate = 1.0;

    const btn = document.getElementById("btnBookingsNarrator");
    if (btn) {
        btn.innerText = "Stop Narrator";
        btn.classList.remove("btn-success");
        btn.classList.add("btn-danger");
    }

    utterance.onend = resetNarratorButton;
    utterance.onerror = resetNarratorButton;

    window.speechSynthesis.speak(utterance);
}

function showEmptyAlert() {
    const container = document.getElementById("bookings-accordion");
    if (container) {
        container.innerHTML = `<div class="alert alert-warning p-2 small text-center">No active rentals found.</div>`;
    }
}

function drawFallbackRoute(uLat, uLon, vLat, vLon, plate, bookingId) {
    const safeULat = isNaN(parseFloat(uLat)) ? 41.112675 : parseFloat(uLat);
    const safeULon = isNaN(parseFloat(uLon)) ? 16.860950 : parseFloat(uLon);
    const safeVLat = isNaN(parseFloat(vLat)) ? 41.117143 : parseFloat(vLat);
    const safeVLon = isNaN(parseFloat(vLon)) ? 16.871871 : parseFloat(vLon);

    userMarker = L.marker([safeULat, safeULon]).addTo(routingLayerGroup);
    userMarker.setZIndexOffset(1000);

    const fallbackBlinkingIcon = createCamaleonteIcon('red', true);
    destinationMarker = L.marker([safeVLat, safeVLon], { icon: fallbackBlinkingIcon }).addTo(routingLayerGroup);
    destinationMarker.setZIndexOffset(2000);

    routePolyline = L.polyline([[safeULat, safeULon], [safeVLat, safeVLon]], {
        color: '#800020',
        weight: 5,
        dashArray: '8, 8'
    }).addTo(routingLayerGroup);

    map.fitBounds(routePolyline.getBounds(), { padding: [50, 50] });
}
function getIntermodalStepStyle(mode) {
    if (mode === 'WALK') return { color: '#6b7280', weight: 5, dashArray: '8, 8' };
    if (mode === 'BUS') return { color: '#2563eb', weight: 6, dashArray: null };
    if (mode === 'SCOOTER') return { color: '#7c3aed', weight: 6, dashArray: null };
    if (mode === 'BIKE') return { color: '#16a34a', weight: 6, dashArray: null };
    if (mode === 'CAR') return { color: '#dc2626', weight: 6, dashArray: null };
    return { color: '#f97316', weight: 4, dashArray: '4, 4' };
}


function locateIntermodalRouteOnMap(booking) {
    const mdata = booking.maas_route_data || {};
    const steps = mdata.steps || [];
    const boundsPoints = [];
    const lines = [];

    steps.forEach((step, idx) => {
        const mode = step.mode || 'WALK';
        const style = getIntermodalStepStyle(mode);
        const coords = (step.geometry && step.geometry.coordinates) ? step.geometry.coordinates : [];
        const latLngs = coords.map(pt => [pt[1], pt[0]]);
        latLngs.forEach(p => boundsPoints.push(p));

        if (mode.startsWith('TRANSFER_') && latLngs.length > 0) {
            L.circleMarker(latLngs[0], { radius: 6, color: '#1f2937', fillColor: '#f59e0b', fillOpacity: 1, weight: 2 })
                .bindPopup(`<b>Transfer:</b> ${step.instruction}`).addTo(routingLayerGroup);
        } else if (latLngs.length >= 2) {
            L.polyline(latLngs, { color: style.color, weight: style.weight, opacity: 0.9, dashArray: style.dashArray })
                .bindPopup(`<b>${mode}</b><br>${step.instruction}`).addTo(routingLayerGroup);
        }
        lines.push(`${idx + 1}. ${step.instruction}`);
    });

    if (boundsPoints.length > 0) {
        L.marker(boundsPoints[0]).addTo(routingLayerGroup).bindPopup("<b>Start</b>");
        L.marker(boundsPoints[boundsPoints.length - 1]).addTo(routingLayerGroup).bindPopup("<b>Destination</b>");
        map.fitBounds(boundsPoints, { padding: [45, 45] });
    }

    const guidanceText = lines.length > 0 ? lines.join(" ") : (mdata.voice_instructions || "Intermodal route loaded.");
    routeTextRegistry[booking.booking_id] = guidanceText;
    document.getElementById("routing-text").innerText = guidanceText;
    stopBookingsNarrator();
}
function locateOnMap(bookingId) {
    const booking = activeBookingsData.find(b => b.booking_id === bookingId);
    if (!booking) return;

    currentBookingId = bookingId;
    routingLayerGroup.clearLayers();
    stopBookingsNarrator();

    if (window.vehicleBlinkingInterval) {
        clearInterval(window.vehicleBlinkingInterval);
    }

    if (booking.is_gogreen) {
        locateIntermodalRouteOnMap(booking);
        return;
    }

    const targetPlate = booking.license_plate ? booking.license_plate.trim().replace(/["']/g, "") : "";
    if (!targetPlate) {
        alert("Error: License plate missing from this booking record.");
        return;
    }

    fetch(`/api/v1/vehicles/license-plate/${encodeURIComponent(targetPlate)}/`)
        .then(response => {
            if (!response.ok) throw new Error(`Vehicle API status: ${response.status}`);
            return response.json();
        })
        .then(vehicleData => {
            const vLat = parseFloat(vehicleData?.lat);
            const vLon = parseFloat(vehicleData?.lon);
            if (isNaN(vLat) || isNaN(vLon)) throw new Error(`Vehicle ${targetPlate} spatial coordinates are unavailable.`);
            if (!navigator.geolocation) throw new Error("Geolocation is not supported by this browser.");

            navigator.geolocation.getCurrentPosition(
                function (position) {
                    const uLat = parseFloat(position.coords.latitude);
                    const uLon = parseFloat(position.coords.longitude);

                    fetch(`/api/v1/routes/calculate/?start_lat=${uLat}&start_lon=${uLon}&end_lat=${vLat}&end_lon=${vLon}`)
                        .then(response => {
                            if (!response.ok) throw new Error(`Routing API status: ${response.status}`);
                            return response.json();
                        })
                        .then(routeData => {
                            if (routeData.error) throw new Error(routeData.error);

                            userMarker = L.marker([uLat, uLon]).addTo(routingLayerGroup).bindPopup("<b>Your Position</b>").openPopup();
                            userMarker.setZIndexOffset(1000);

                            const reservedIcon = createCamaleonteIcon('red', false);
                            destinationMarker = L.marker([vLat, vLon], { icon: reservedIcon }).addTo(routingLayerGroup);
                            destinationMarker.bindPopup(`<div style="text-align:center;"><b>Your Reserved Vehicle:</b><br><span style="font-size:18px;color:#0f766e;">${targetPlate}</span></div>`);
                            destinationMarker.setZIndexOffset(3000);
                            destinationMarker.openPopup();

                            if (destinationMarker._icon) destinationMarker._icon.classList.add('marker-blinking');
                            window.vehicleBlinkingInterval = setInterval(() => {
                                if (destinationMarker && destinationMarker._icon) {
                                    const isHidden = destinationMarker._icon.style.visibility === 'hidden';
                                    destinationMarker._icon.style.opacity = isHidden ? '1.0' : '0.0';
                                    destinationMarker._icon.style.visibility = isHidden ? 'visible' : 'hidden';
                                }
                            }, 400);

                            const coordinatesPath = (routeData.coordinates && routeData.coordinates.length > 0)
                                ? routeData.coordinates.map(p => [parseFloat(p.lat), parseFloat(p.lon)])
                                : [[uLat, uLon], [vLat, vLon]];

                            if (routePolyline) routingLayerGroup.removeLayer(routePolyline);
                            routePolyline = L.polyline(coordinatesPath, { color: '#800020', weight: 6, opacity: 0.9 }).addTo(routingLayerGroup);
                            map.fitBounds(L.latLngBounds([uLat, uLon], [vLat, vLon]), { padding: [50, 50] });

                            const instructions = routeData.voice_instructions || `Path computed towards vehicle ${targetPlate}.`;
                            routeTextRegistry[bookingId] = instructions;
                            document.getElementById("routing-text").innerText = instructions;
                        })
                        .catch(error => {
                            console.error("[Routing Pipeline Error]", error);
                            drawFallbackRoute(uLat, uLon, vLat, vLon, targetPlate, bookingId);
                        });
                },
                function () {
                    alert("GPS Emulation Error: Unable to catch your current position.");
                }
            );
        })
        .catch(error => {
            console.error("[Vehicle Tracking Pipeline Error]", error);
            alert(`Unable to track vehicle coordinates for plate: ${targetPlate}`);
        });
}
