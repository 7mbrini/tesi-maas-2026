// Copyright (c) 2026 Francesco Settembrini

let map;
let markerFrom = null;
let markerTo = null;
let routeLayerGroup = L.layerGroup();
let lastComputedRoutePayload = null;

let layers = {
    bus: L.layerGroup(),
    cars: L.layerGroup(),
    bikes: L.layerGroup(),
    scooters: L.layerGroup()
};

const maasIcons = {
    bus: L.icon({ iconUrl: '/static/icons/bus.png', iconSize: [40,40], iconAnchor: [20,20], popupAnchor: [0, -20] }),
    cars: L.icon({ iconUrl: '/static/icons/cars.png', iconSize: [40,40], iconAnchor: [20,20], popupAnchor: [0, -20] }),
    bikes: L.icon({ iconUrl: '/static/icons/bikes.png', iconSize: [40,40], iconAnchor: [20,20], popupAnchor: [0, -20] }),
    scooters: L.icon({ iconUrl: '/static/icons/scooters.png', iconSize: [40,40], iconAnchor: [20,20], popupAnchor: [0, -20] })
};

const maasCanvasImages = {
    bus: new Image(),
    cars: new Image(),
    bikes: new Image(),
    scooters: new Image()
};

maasCanvasImages.bus.src = '/static/icons/bus.png';
maasCanvasImages.cars.src = '/static/icons/cars.png';
maasCanvasImages.bikes.src = '/static/icons/bikes.png';
maasCanvasImages.scooters.src = '/static/icons/scooters.png';

document.addEventListener("DOMContentLoaded", function () {
    initializeMap();
    setupEventListeners();
});
function initializeMap() {
    const defaultCenter = [41.1210, 16.8690];
    const defaultZoom = 14;

    map = L.map('mapId', {
        center: defaultCenter,
        zoom: defaultZoom,
        minZoom: 10,
        maxZoom: 20,
        preferCanvas: true
    });

    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
        minZoom: 10,
        maxNativeZoom: 19,
        maxZoom: 20,
        attribution: '&copy; OpenStreetMap contributors'
    }).addTo(map);

    Object.keys(layers).forEach(key => {
        layers[key].addTo(map);
    });
    routeLayerGroup.addTo(map);

    const svgIconFrom = createPinIcon("#3388FF");
    const svgIconTo = createPinIcon("#F97316");

    const coordsFrom = [41.118204, 16.869550];
    const coordsTo = [41.118204, 16.870500];

    markerFrom = L.marker(coordsFrom, { draggable: true, icon: svgIconFrom }).addTo(map).bindPopup('<b>From / Start</b>');
    markerTo = L.marker(coordsTo, { draggable: true, icon: svgIconTo }).addTo(map).bindPopup('<b>To / Destination</b>');

    document.getElementById('input-from').value = "Piazza Aldo Moro (Stazione Centrale), Bari";
    document.getElementById('input-to').value = "Piazza Aldo Moro (Stazione Centrale), Bari";
    markerFrom.on('dragend', function (e) {
        const coords = e.target.getLatLng();
        fetchReverseGeocode(coords.lat, coords.lng, 'input-from');
    });

    markerTo.on('dragend', function (e) {
        const coords = e.target.getLatLng();
        fetchReverseGeocode(coords.lat, coords.lng, 'input-to');
    });

    if (navigator.geolocation) {
        navigator.geolocation.getCurrentPosition(
            (position) => {
                const userCoords = [position.coords.latitude, position.coords.longitude];
                const svgIconUser = createPinIcon('#15803D');
                L.marker(userCoords, { icon: svgIconUser, zIndexOffset: -1000 })
                    .addTo(map)
                    .bindPopup('<b>You are Here</b>');
                relocateMarkers(userCoords);
            },
            (error) => {
                console.warn("[GPS] Impossibile recuperare la posizione:", error.message);
            },
            { enableHighAccuracy: true, timeout: 5000 }
        );
    }
}

function setupEventListeners() {
    setupLayerCheckbox('chk-bus', 'bus');
    setupLayerCheckbox('chk-cars', 'cars');
    setupLayerCheckbox('chk-bikes', 'bikes');
    setupLayerCheckbox('chk-scooters', 'scooters');

    setupAddressInputEnter('input-from', 'FROM');
    setupAddressInputEnter('input-to', 'TO');

    document.getElementById('btnFindRoute').addEventListener('click', getRoute);
}
function setupAddressInputEnter(inputId, type) {
    const input = document.getElementById(inputId);
    if (input) {
        input.addEventListener('keydown', async function (e) {
            if (e.key === 'Enter') {
                e.preventDefault();
                const addressString = this.value.trim();
                if (addressString === "") return;

                try {
                    const response = await fetch(`/api/v1/geocode/forward/?q=${encodeURIComponent(addressString)}`);
                    if (!response.ok) throw new Error(`API HTTP Error: ${response.status}`);
                    const result = await response.json();

                    if (result.status === 'success') {
                        const latLng = [result.data.lat, result.data.lng];
                        if (type === 'FROM') {
                            markerFrom.setLatLng(latLng);
                            if (!map.hasLayer(markerFrom)) markerFrom.addTo(map);
                        } else if (type === 'TO') {
                            markerTo.setLatLng(latLng);
                            if (!map.hasLayer(markerTo)) markerTo.addTo(map);
                        }
                        this.value = result.data.address;
                        map.panTo(latLng);
                    } else {
                        alert(result.message);
                    }
                } catch (error) {
                    console.error("[MaaS Geocoder] Failure:", error);
                    alert("Errore nel collegamento con l'orchestratore MaaS.");
                }
            }
        });
    }
}

async function fetchReverseGeocode(lat, lng, inputElementId) {
    try {
        const response = await fetch(`/api/v1/geocode/reverse/?lat=${lat}&lng=${lng}`);
        if (!response.ok) throw new Error(`Reverse API error: ${response.status}`);
        const result = await response.json();
        if (result.status === 'success') {
            document.getElementById(inputElementId).value = result.address;
        }
    } catch (error) {
        console.error("[MaaS Reverse] Failure:", error);
    }
}
function createPinIcon(fillColor) {
    return L.divIcon({
        className: 'custom-pin-icon',
        html: `
            <svg width="40" height="40" viewBox="0 -2 36 46" xmlns="http://www.w3.org/2000/svg">
                <ellipse cx="16" cy="40" rx="10" ry="3" fill="#000000" opacity="0.3" />
                <path d="M16 2 C9.5 2 4.5 7 4.5 15 c0 9.5 10.7 23.8 11.1 24.4 .2.3.5.4.4.4 s.2-.1.4-.4 C16.8 38.8 27.5 24.5 27.5 15 c0-8-5-13-11-13 zm0 18 c-2.8 0-5-2.2-5-5 s2.2-5 5-5 5 2.2 5 5-2.2 5-5 5z"
                      fill="${fillColor}" stroke="#ffffff" stroke-width="2" stroke-linejoin="round"/>
            </svg>
        `,
        iconSize: [40,40],
        iconAnchor: [20, 40]
    });
}

function relocateMarkers(userCoords) {
    const offsetRight = 0.0015;
    const offsetOverlap = 0.0004;
    const newCoordsFrom = [userCoords[0], userCoords[1] + offsetRight];
    const newCoordsTo = [userCoords[0] - offsetOverlap, userCoords[1] + offsetRight + offsetOverlap];

    markerFrom.setLatLng(newCoordsFrom);
    markerTo.setLatLng(newCoordsTo);

    fetchReverseGeocode(newCoordsFrom[0], newCoordsFrom[1], 'input-from');
    fetchReverseGeocode(newCoordsTo[0], newCoordsTo[1], 'input-to');
}

async function loadVehicles(serviceType) {
    try {
        const response = await fetch(`/api/v1/vehicles/available/${serviceType}/`);
        if (!response.ok) throw new Error(`HTTP error: ${response.status}`);
        const result = await response.json();

        if (result.status === 'success' && result.data) {
            layers[serviceType].clearLayers();
            const service = serviceType.toLowerCase();
            const imgElement = maasCanvasImages[service];
            result.data.forEach(coords => {
                if (coords && coords.length === 2) {
                    const canvasIconMarker = L.circleMarker(coords, {
                        radius: 16,
                        fillColor: 'transparent',
                        color: 'transparent',
                        renderer: map._renderer
                    });

                    canvasIconMarker.on('add', function () {
                        canvasIconMarker._updatePath = function () {
                            const p = map.latLngToLayerPoint(coords);
                            const ctx = map._renderer._ctx;
                            if (ctx && imgElement.complete) {
                                ctx.save();
                                ctx.drawImage(imgElement, p.x - 16, p.y - 16, 32, 32);
                                ctx.restore();
                            }
                        };
                    });

                    canvasIconMarker.bindPopup(`<b>Service:</b> ${serviceType.toUpperCase()}`);
                    layers[serviceType].addLayer(canvasIconMarker);
                }
            });
        }
    } catch (error) {
        console.error(`Fetch failure for ${serviceType}:`, error);
    }
}

function setupLayerCheckbox(checkboxId, layerKey) {
    const allowedServices = ['bus', 'cars', 'bikes', 'scooters'];
    if (!layerKey || !allowedServices.includes(layerKey.toLowerCase())) return;

    const element = document.getElementById(checkboxId);
    if (element) {
        element.addEventListener('change', function (event) {
            if (event.target.checked) {
                map.addLayer(layers[layerKey]);
                loadVehicles(layerKey);
            } else {
                map.removeLayer(layers[layerKey]);
                layers[layerKey].clearLayers();
            }
        });
    }
}

function toggleRouteNarrator() {
    const descriptionBox = document.getElementById('route-description');
    if (!descriptionBox || !descriptionBox.value) return;

    if (window.speechSynthesis.speaking) {
        window.speechSynthesis.cancel();
        this.textContent = "Start Narrator";
        this.style.backgroundColor = "#10B981";
        return;
    }

    const utterance = new SpeechSynthesisUtterance(descriptionBox.value);
    utterance.lang = 'it-IT';
    //utterance.lang = 'en-US';
    utterance.rate = 1.0;

    this.textContent = "Stop Narrator";
    this.style.backgroundColor = "#EF4444";

    utterance.onend = () => {
        this.textContent = "Start Narrator";
        this.style.backgroundColor = "#10B981";
    };
    utterance.onerror = () => {
        this.textContent = "Start Narrator";
        this.style.backgroundColor = "#10B981";
    };

    window.speechSynthesis.speak(utterance);
}

function getStepStyle(mode) {
    if (mode === 'WALK') return { color: '#6b7280', weight: 5, dashArray: '8, 8' };
    if (mode === 'BUS') return { color: '#2563eb', weight: 6, dashArray: null };
    if (mode === 'SCOOTER') return { color: '#7c3aed', weight: 6, dashArray: null };
    if (mode === 'BIKE') return { color: '#16a34a', weight: 6, dashArray: null };
    if (mode === 'CAR') return { color: '#dc2626', weight: 6, dashArray: null };
    return { color: '#f97316', weight: 4, dashArray: '4, 4' };
}

function getRoute() {
    if (!map.hasLayer(markerFrom) || !map.hasLayer(markerTo)) {
        alert("Inserire e confermare sia l'indirizzo di partenza che di destinazione prima di procedere.");
        return;
    }

    const fromCoords = markerFrom.getLatLng();
    const toCoords = markerTo.getLatLng();

    const transportModes = {
        bus: document.getElementById('chk-bus') ? document.getElementById('chk-bus').checked : false,
        cars: document.getElementById('chk-cars') ? document.getElementById('chk-cars').checked : false,
        bikes: document.getElementById('chk-bikes') ? document.getElementById('chk-bikes').checked : false,
        scooters: document.getElementById('chk-scooters') ? document.getElementById('chk-scooters').checked : false
    };

    const queryParams = new URLSearchParams({
        start_lat: fromCoords.lat,
        start_lon: fromCoords.lng,
        end_lat: toCoords.lat,
        end_lon: toCoords.lng,
        transport_modes: JSON.stringify(transportModes)
    });

    fetch(`/api/v1/routes/calculate/?${queryParams.toString()}`)
        .then(function (response) {
            if (!response.ok) throw new Error(`Routing API status: ${response.status}`);
            return response.json();
        })
        .then(function (routeData) {
            if (routeData.error) {
                alert(routeData.error);
                return;
            }

            lastComputedRoutePayload = routeData;
            routeLayerGroup.clearLayers();
            const boundsPoints = [];
            const descriptionLines = [];
            const steps = routeData.steps || [];

            for (let i = 0; i < steps.length; i++) {
                const step = steps[i];
                const mode = step.mode || 'WALK';
                const style = getStepStyle(mode);
                const coords = (step.geometry && step.geometry.coordinates) ? step.geometry.coordinates : [];
                const latLngs = [];

                for (let j = 0; j < coords.length; j++) {
                    const pt = coords[j];
                    latLngs.push([pt[1], pt[0]]);
                    boundsPoints.push([pt[1], pt[0]]);
                }

                if (mode.startsWith('TRANSFER_')) {
                    if (latLngs.length > 0) {
                        L.circleMarker(latLngs[0], {
                            radius: 6, color: '#1f2937', fillColor: '#f59e0b', fillOpacity: 1, weight: 2
                        }).bindPopup(`<b>Transfer:</b> ${step.instruction}`).addTo(routeLayerGroup);
                    }
                } else if (latLngs.length >= 2) {
                    L.polyline(latLngs, {
                        color: style.color, weight: style.weight, opacity: 0.9, dashArray: style.dashArray
                    }).bindPopup(`<b>${mode}</b><br>${step.instruction}`).addTo(routeLayerGroup);
                }

                descriptionLines.push(`${i + 1}. ${step.instruction}`);
            }

            if (boundsPoints.length > 0) {
                map.fitBounds(boundsPoints, { padding: [40, 40] });
            }

            const totalKm = ((routeData.distance_meters || 0) / 1000).toFixed(2);
            const totalMin = Math.round((routeData.total_cost_sec || 0) / 60);
            const fullDescription = `Percorso intermodale (${totalKm} km - circa ${totalMin} min):\n\n` + descriptionLines.join('\n');
            //const fullDescription = `Intermodal route (${totalKm} km - approx. ${totalMin} min):\n\n` + descriptionLines.join('\n');

            const resultPanel = document.getElementById('route-result-panel');
            const descriptionBox = document.getElementById('route-description');
            const narrateButton = document.getElementById('btnNarrateRoute');

            if (resultPanel && descriptionBox) {
                descriptionBox.value = fullDescription;
                resultPanel.style.display = 'block';
            }
            if (narrateButton) {
                narrateButton.onclick = toggleRouteNarrator;
            }

            renderRentalSummary(routeData);
        })
        .catch(function (error) {
            console.error("[MaaS Routing] Error:", error);
            alert("Errore durante il calcolo del percorso intermodale.");
        });
}

function renderRentalSummary(routeData) {
    const summaryBox = document.getElementById('rental-summary-box');
    const summaryList = document.getElementById('rental-summary-list');
    const summaryTotal = document.getElementById('rental-summary-total');
    const btnRentNow = document.getElementById('btnRentNow');

    if (!summaryBox || !summaryList || !summaryTotal) return;

    const consuntivo = routeData.rentals_consuntivo || {};
    const totals = routeData.trip_totals || {};
    const vehicles = consuntivo.vehicles_to_rent || [];
    const buses = consuntivo.bus_tickets || [];

    if (vehicles.length === 0 && buses.length === 0) {
        summaryBox.style.display = 'none';
        return;
    }

    const serviceFee = typeof GOGREEN_SERVICE_FEE_EUR !== 'undefined' ? GOGREEN_SERVICE_FEE_EUR : 1.50;
    const grandTotal = Number(totals.total_price_eur || 0) + serviceFee;

    let htmlItems = '<ul style="padding-left: 16px; margin-bottom: 0;">';
    for (let i = 0; i < vehicles.length; i++) {
        const v = vehicles[i];
        htmlItems += `<li><b>${v.type}</b> (${v.plate}) &ndash; ${v.duration_min} min: <b>&euro; ${Number(v.total_price_eur).toFixed(2)}</b></li>`;
    }
    for (let i = 0; i < buses.length; i++) {
        const b = buses[i];
        const lineName = Array.isArray(b.line) ? b.line.join(', ') : b.line;
        htmlItems += `<li><b>BUS AMTAB</b> (Linea ${lineName}): <b>&euro; ${Number(b.ticket_price_eur).toFixed(2)}</b></li>`;
    }
    htmlItems += `<li><b>GoGreen Service Fee:</b> <b>&euro; ${serviceFee.toFixed(2)}</b></li>`;
    htmlItems += '</ul>';

    summaryList.innerHTML = htmlItems;
    summaryTotal.innerText = `Total Estimated Cost: € ${grandTotal.toFixed(2)}`;
    summaryBox.style.display = 'block';

    if (btnRentNow) {
        btnRentNow.disabled = false;
        btnRentNow.innerText = "Rent Now";
        btnRentNow.onclick = executeIntermodalRent;
    }
}

function executeIntermodalRent() {
    if (!lastComputedRoutePayload) {
        alert("Calcola prima un percorso intermodale.");
        return;
    }

    const btnRentNow = document.getElementById('btnRentNow');
    if (btnRentNow) {
        btnRentNow.disabled = true;
        btnRentNow.innerText = "Preparing checkout...";
    }

    const serviceFee = typeof GOGREEN_SERVICE_FEE_EUR !== 'undefined' ? GOGREEN_SERVICE_FEE_EUR : 1.50;

    fetch('/payments/initiate-maas/', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json',
            'X-CSRFToken': typeof CSRF_TOKEN !== 'undefined' ? CSRF_TOKEN : ''
        },
        body: JSON.stringify({
            rentals_consuntivo: lastComputedRoutePayload.rentals_consuntivo,
            trip_totals: lastComputedRoutePayload.trip_totals,
            gogreen_service_fee_eur: serviceFee,
            route_geometry: {
                steps: lastComputedRoutePayload.steps || [],
                voice_instructions: lastComputedRoutePayload.voice_instructions || "",
                distance_meters: lastComputedRoutePayload.distance_meters || 0,
                total_cost_sec: lastComputedRoutePayload.total_cost_sec || 0
            }
        })
    })
    .then(async function (response) {
        const data = await response.json();
        if (!response.ok || !data.redirect_url) {
            throw new Error(data.message || "Errore durante l'inizializzazione del pagamento.");
        }
        window.location.href = data.redirect_url;
    })
    .catch(function (error) {
        console.error("[GoGreen Checkout Error]", error);
        alert(error.message);
        if (btnRentNow) {
            btnRentNow.disabled = false;
            btnRentNow.innerText = "Rent Now";
        }
    });
}
