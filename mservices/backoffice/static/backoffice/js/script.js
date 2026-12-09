// Copyright (c) 2026 Francesco Settembrini

// Funzione di ingegno: genera un wrapper L.divIcon ospitando l'immagine SVG del tenant ereditata da disco
function createTenantVehicleIcon(isAvailable) {
    // Selezione del file SVG corretto in base alla disponibilità del veicolo
    var iconUrl = isAvailable ? tenantVehicleGreenUrl : tenantVehicleRedUrl;

    //console.log(tenantVehicleGreenUrl);
    //console.log(tenantVehicleRedUrl);

    return L.divIcon({
        html: `
            <div class="marker-car-wrapper" style="width: 36px; height: 36px; display: flex;
                align-items: center; justify-content: center; transition: all 0.3s ease; background-color: transparent;">

                <img src="${iconUrl}" style="width: 32px; height: 32px; object-fit: contain;" />
            </div>
        `,
        className: 'custom-vehicle-marker',
        iconSize: [40,40],
        iconAnchor: [20,20],
        popupAnchor: [0, -20]
    });
}

document.addEventListener('DOMContentLoaded', function() {
    var markersMap = {};

    var fleetMap = L.map('fleet-map', {center: Array.of(41.123, 16.869), zoom: 14, scrollWheelZoom: true});

    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
        attribution: '&copy; OpenStreetMap'
    }).addTo(fleetMap);

    // Istanziazione delle due icone tramite la nuova funzione di wrapper
    var vehicleAvailableIcon = createTenantVehicleIcon(true);
    var vehicleUnavailableIcon = createTenantVehicleIcon(false);

    // Ciclo nativo JavaScript sulla lista in memoria generata da Django
    tenantVehiclesList.forEach(function(vehicle) {
        var currentIcon = vehicle.is_available ? vehicleAvailableIcon : vehicleUnavailableIcon;
        var marker = L.marker(Array.of(vehicle.location_y, vehicle.location_x), { icon: currentIcon }).addTo(fleetMap);

        // SPECIFICA: Associa SOLO la targa in grassetto nel popup minimale
        marker.bindPopup('<strong>' + vehicle.license_plate + '</strong>');

        // CHICCA: Al click sul marker popola l'input di ricerca ed esegue il filtraggio locale a sinistra
        marker.on('click', function() {
            if (inputSearch) {
                inputSearch.value = vehicle.license_plate;
                filterFleetLocal();
            }
        });

        markersMap[vehicle.license_plate.toUpperCase()] = marker;
    });

    var inputSearch = document.getElementById('search-plate');
    var errorFeedback = document.getElementById('targa-errore');
    var btnSearch = document.getElementById('btn-search');
    var btnReset = document.getElementById('btn-reset');

    function filterFleetLocal() {
        var queryValue = inputSearch.value.toUpperCase().trim();
        var cardItems = document.querySelectorAll('.vehicle-card-item');

        if (queryValue === '*' || queryValue === '') {
            errorFeedback.style.display = 'none';
            cardItems.forEach(card => card.style.display = 'block');
            Object.keys(markersMap).forEach(targa => fleetMap.addLayer(markersMap[targa]));
            fleetMap.setView(Array.of(41.123, 16.869), 14);
            return;
        }

        if (markersMap[queryValue]) {
            errorFeedback.style.display = 'none';

            cardItems.forEach(card => {
                card.style.display = (card.getAttribute('data-plate') === queryValue) ? 'block' : 'none';
            });

            Object.keys(markersMap).forEach(targa => {
                if (targa === queryValue) {
                    fleetMap.addLayer(markersMap[targa]);
                } else {
                    fleetMap.removeLayer(markersMap[targa]);
                }
            });

            var targetMarker = markersMap[queryValue];
            fleetMap.flyTo(targetMarker.getLatLng(), 17, { animate: true, duration: 1.2 });

            setTimeout(function() {
                targetMarker.openPopup();

                // Il selettore torna a funzionare al 100% perché il wrapper nel divIcon esiste nuovamente!
                var wrapper = targetMarker._icon.querySelector('.marker-car-wrapper');
                if (wrapper) {
                    wrapper.style.transform = "scale(1.4)";
                    wrapper.style.boxShadow = "0 0 20px #ffaa00";
                    wrapper.style.border = "2px solid #ffaa00";

                    setTimeout(() => {
                        wrapper.style.transform = "scale(1)";
                        wrapper.style.boxShadow = "0 3px 6px rgba(0,0,0,0.3)";
                        wrapper.style.border = "2px solid #ffffff";
                    }, 1500);
                }
            }, 1300);

        } else {
            errorFeedback.style.display = 'block';
        }
    }

    if (btnSearch) btnSearch.addEventListener('click', filterFleetLocal);

    if (inputSearch) {
        inputSearch.addEventListener('keypress', function(e) {
            if (e.key === 'Enter') filterFleetLocal();
        });
    }

    if (btnReset) {
        btnReset.addEventListener('click', function() {
            inputSearch.value = '*';
            fleetMap.closePopup();
            filterFleetLocal();
        });
    }
});