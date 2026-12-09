// Copyright (c) 2026 Francesco Settembrini

let map;
let mainForm;
let userMarker;
let vehicleMarkerGroup;

// Entry Point
document.addEventListener("DOMContentLoaded", function ()
{
    console.log("[MaaS] Inizializzazione form e mappa...");
    initializeForm();
    initializeMap();

    const jsonElement = document.getElementById('json-userPos');
    let hasSavedUserPos = false;

    if (jsonElement && jsonElement.textContent && jsonElement.textContent.trim() !== "") {
        hasSavedUserPos = true;
    }

    if (hasSavedUserPos) {
        updateUserMarker();
    } else {
        tentaGeolocalizzazioneGps();
    }

    updateVehicleMarkers();
});

// Form per la ricerca delle auto disponibili
function initializeForm()
{
    mainForm = document.getElementById('mainForm');
    if (mainForm)
    {
        mainForm.addEventListener('submit', function ()
        {
            const coords = userMarker.getLatLng();

            // Inietta le coordinate aggiornate nei campi hidden per Django/PostGIS
            document.getElementById('id_hidden_decimal_lat').value = coords.lat.toFixed(6);
            document.getElementById('id_hidden_decimal_lon').value = coords.lng.toFixed(6);
            document.getElementById('id_map_zoom').value = map.getZoom();

            const currentCenter = map.getCenter();
            document.getElementById('id_map_center').value = currentCenter.lat.toFixed(6) + ',' + currentCenter.lng.toFixed(6);
        });
    }
}

// Setup della mappa Leaflet
function initializeMap()
{
    let initialZoom = 15;
    let initialCoords = [41.12, 16.87];

    const elZoom = document.getElementById('id_map_zoom');
    const elCenter = document.getElementById('id_map_center');

    const savedZoom = (elZoom && elZoom.value) ? elZoom.value : "15";
    const savedCenter = (elCenter && elCenter.value) ? elCenter.value : "41.12,16.87";

    if (savedZoom && savedZoom !== "") {
        initialZoom = parseInt(savedZoom);
    }
    if (savedCenter && savedCenter !== "") {
        initialCoords = savedCenter.split(',').map(Number);
    }

    map = L.map('mapId', { center: initialCoords, zoom: initialZoom, minZoom: 10, maxZoom: 18 });

    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
        maxZoom: 18,
        attribution: '&copy; <a href="https://openstreetmap.org">OpenStreetMap</a> contributors',
        referrerPolicy: 'no-referrer-when-downgrade'
    }).addTo(map);

    userMarker = L.marker(initialCoords, { draggable: false }).addTo(map);
    userMarker.bindPopup("<b>Your Position</b>");

    userMarker.on('dragend', onMarkerDragEnd);

    vehicleMarkerGroup = L.layerGroup();
    map.addLayer(vehicleMarkerGroup);
}

// Gestione evento DRAGEND (Aggiornamento a rilascio avvenuto)
function onMarkerDragEnd(e)
{
    const currentCoords = e.target.getLatLng();
    //console.log(`[MaaS] PIN riposizionato con successo via Drag: ${currentCoords.lat}, ${currentCoords.lng}`);
}

// Aggiorna la posizione dell'utente sulla mappa basandosi sui dati di Django
function updateUserMarker()
{
    const jsonElement = document.getElementById('json-userPos');
    if (jsonElement && jsonElement.textContent) {
        try {
            const markerPos = JSON.parse(jsonElement.textContent);
            const lat = parseFloat(markerPos.lat);
            const lon = parseFloat(markerPos.lon);

            userMarker.setLatLng([lat, lon]);
        } catch (e) {
            console.error("Error parsing user position JSON:", e);
        }
    }
}


// Geolocalizzazione HTML5 Nativa con blocco del servizio in caso di fallimento
function tentaGeolocalizzazioneGps()
{
    if (navigator.geolocation)
    {
        console.log("[MaaS] Richiesta geolocalizzazione asincrona al browser...");
        navigator.geolocation.getCurrentPosition(
            function (position)
            {
                const latGps = position.coords.latitude;
                const lngGps = position.coords.longitude;

                console.log(`[MaaS] GPS agganciato: ${latGps}, ${lngGps}`);
                if (userMarker) {
                    userMarker.setLatLng([latGps, lngGps]);
                    map.setView([latGps, lngGps], 16);

                    // Sincronizziamo subito i campi hidden della form con la posizione reale
                    document.getElementById('id_hidden_decimal_lat').value = latGps.toFixed(6);
                    document.getElementById('id_hidden_decimal_lon').value = lngGps.toFixed(6);
                }
            },
            function (error)
            {
                // Blocco del servizio: GPS non attivo o negato
                alert("Errore: Il servizio richiede il GPS attivo per verificare la tua posizione. Attiva la geolocalizzazione e riprova.");
                window.location.href = "/"; // Reindirizzamento immediato alla homepage del portale
            },
            {
                enableHighAccuracy: true,
                timeout: 6000,
                maximumAge: 0
            }
        );
    }
    else
    {
        // Fallback se il browser non supporta la geolocalizzazione
        alert("Il tuo browser non supporta i servizi di geolocalizzazione necessari.");
        window.location.href = "/";
    }
}





// Disegna le icone dei veicoli disponibili leggendo i file SVG dedicati in base al TENANT_NAME corrente
function updateVehicleMarkers()
{
    const jsonElement = document.getElementById('json-selVehicles');
    const scrollPanel = document.getElementById('vehicle-detail-scroll-panel');
    const tenantElement = document.getElementById('json-tenantName');

    if (jsonElement && jsonElement.textContent)
    {
       try {
            vehicleMarkerGroup.clearLayers();
            const selectedVehicles = JSON.parse(jsonElement.textContent);

            // CORREZIONE LOGICA: Estrae il testo puro del tenant dal DOM eliminando i metadati e le virgolette di Django
            let tenantName = 'rentalcars';
            if (tenantElement && tenantElement.textContent) {
                tenantName = tenantElement.textContent.replace(/['"]/g, '').trim().toLowerCase();
            }

            console.log("[MaaS Camaleonte] Tenant sincronizzato dal DOM:", tenantName);

            // Mappa il file d'icona verde corretto basandosi sulla directory globale di Django
            let iconFilename = "car_green.svg";
            if (tenantName === "rentalbikes") {
                iconFilename = "bike_green.svg";
            } else if (tenantName === "rentalscooters") {
                iconFilename = "scooter_green.svg";
            }

            // Configurazione dell'icona nativa Leaflet tramite puntamento al file statico
            const vehicleIcon = L.icon({
                iconUrl: `/static/icons/${iconFilename}`,
                iconSize: [40,40],
                iconAnchor: [20,20],
                popupAnchor: [0, -20]
            });

            selectedVehicles.forEach((vehicle, index) => {
                const marker = L.marker([vehicle.lat, vehicle.lon], { icon: vehicleIcon }).addTo(vehicleMarkerGroup);

                // Associa il click per generare in modo asincrono la card all'interno dello scroller
                marker.on('click', function() {
                    if (!scrollPanel) return;

                    const currentPlate = vehicle.license_plate || 'Unknown';
                    const hourlyRate = vehicle.hourly_rate || '0.00';
                    const vehicleId = vehicle.id;
                    const batteryPercentage = vehicle.battery_percentage !== undefined ? vehicle.battery_percentage : 100;
                    const availableRange = vehicle.available_range_km !== undefined ? vehicle.available_range_km : 0;
                    const distanceMeters = vehicle.distance_meters !== undefined ? parseFloat(vehicle.distance_meters).toFixed(0) : '0';

                    // Rileva dinamicamente la tipologia per mostrare o nascondere porte/posti (Solo per Auto)
                    const isCar = currentPlate.toUpperCase().startsWith('BAC');

                    let physicalSpecs = '';
                    if (isCar) {
                        const doors = vehicle.doors !== undefined ? vehicle.doors : '-';
                        const seats = vehicle.seats !== undefined ? vehicle.seats : '-';
                        physicalSpecs = `Doors: ${doors} &bull; Seats: ${seats}<br>`;
                    }

                    const imgElementId = `img-preview-${vehicleId}`;
                    const emptyGif = "data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7";

                    // Iniezione del layout compatto orizzontale dentro lo scroller nativo
                    scrollPanel.innerHTML = `
                        <div class="vehicle-mini-vehicled shadow-sm border-bottom border-primary border-2 text-start p-3" style="height: auto !important; width: 100%; display: block !important;">
                            <div style="display: flex; gap: 15px; align-items: center; margin-bottom: 12px; width: 100%;">

                                <!-- Blocco Immagine Sinistro Compresso -->
                                <div style="width: 35%; height: 85px; display: flex; align-items: center; justify-content: center; background-color: #ffffff; border: 1px solid #dee2e6; border-radius: 4px; flex-shrink: 0;">
                                    <img id="${imgElementId}" src="${emptyGif}" alt="${currentPlate}" style="max-width: 100%; max-height: 100%; object-fit: contain; border-radius: 4px; display: none;">
                                    <div id="spinner-${vehicleId}" style="font-size: 0.75rem; color: #6c757d; text-align: center; padding: 2px;">Loading...</div>
                                </div>

                                <!-- Blocco Specifiche Destro -->
                                <div style="width: 65%; display: flex; flex-direction: column; justify-content: center;">
                                    <div style="display: flex; justify-content: space-between; align-items: center; margin-bottom: 4px; width: 100%;">
                                        <span style="font-weight: bold; color: #212529; font-size: 1.15rem; letter-spacing: 0.5px;">${currentPlate}</span>
                                        <span class="badge bg-light text-success border px-2 py-1 fw-bold" style="font-size: 0.8rem;">${hourlyRate} €/h</span>
                                    </div>
                                    <p class="extra-small text-muted mb-0" style="font-size: 0.9rem; line-height: 1.35; margin: 0;">
                                        ${physicalSpecs}
                                        Maximum Range: ${availableRange} km<br>
                                        <i class="bi bi-geo-alt"></i> Walking Distance: ${distanceMeters} m
                                    </p>
                                </div>
                            </div>

                            <!-- Bottone di sblocco a tutta larghezza verso l'app payments di Django -->
                                <a href="/payments/initiate/${vehicleId}/"
                                    class="btn btn-primary text-white w-100 py-2 fw-bold text-uppercase"
                                    style="font-size: 0.85rem; letter-spacing: 0.5px; display: block; text-align: center;">
                                    Rent Now
                                </a>
                        </div>
                    `;

                    // stringa per l'SVG "No Image"
                    const noImageSvg = "data:image/svg+xml;charset=utf-8," +
                        "%3Csvg xmlns='http://www.w3.org/2000/svg' width='80' height='50'%3E" +
                        "%3Crect width='80' height='50' fill='%23eee'/%3E" +
                        "%3Ctext x='50%25' y='50%25' dominant-baseline='middle' text-anchor='middle' " +
                        "font-family='sans-serif' font-size='6' fill='%23aaa'%3E" +
                        "No Image" +
                        "%3C/text%3E" +
                        "%3C/svg%3E";

                    // Chiamata asincrona Base64 per caricare la bitmap dell'anteprima
                    fetch(`/api/v1/vehicles/license-plate/${currentPlate}/`)
                        .then(response => {
                            if (!response.ok) throw new Error('API server status error');
                            return response.json();
                        })
                        .then(data => {
                            const imgTarget = document.getElementById(imgElementId);
                            const spinnerTarget = document.getElementById(`spinner-${vehicleId}`);

                            if (imgTarget && data && data.image_base64 && data.image_base64.trim() !== "") {
                                imgTarget.src = `data:image/jpeg;base64,${data.image_base64}`;
                                imgTarget.style.display = 'block';
                                if (spinnerTarget) spinnerTarget.style.display = 'none';
                            } else if (imgTarget) {
                                // Fallback se non ci sono foto registrate a DB
                                imgTarget.src = noImageSvg;
                                imgTarget.style.display = 'block';
                                if (spinnerTarget) spinnerTarget.style.display = 'none';
                            }
                        })
                        .catch(err => {
                            console.warn(`[MaaS] Impossibile caricare immagine asincrona per ${currentPlate}:`, err);
                            const imgTarget = document.getElementById(imgElementId);
                            const spinnerTarget = document.getElementById(`spinner-${vehicleId}`);
                            if (imgTarget) {
                                // Fallback protetto in caso di errore di rete o di eccezione API
                                imgTarget.src = noImageSvg;
                                imgTarget.style.display = 'block';
                                if (spinnerTarget) spinnerTarget.style.display = 'none';
                            }
                        });
                });

                if (index === 0) {
                    marker.fire('click');
                }
            });
        } catch (e) {
            console.error("Error parsing vehicles JSON:", e);
        }
    } else {
        console.log("Nessun dato JSON 'json-selVehicles' trovato nel DOM o l'elemento è vuoto.");
        if (scrollPanel) scrollPanel.innerHTML = '';
    }
}

