# Progettazione di un sistema MaaS per la mobilita green intermodale basato su architettura multi-tenant containerizzata e stack open-source
**Candidato:** Francesco Settembrini (Matr. 0312301111)  
**Corso di Studio:** Informatica per le Aziende Digitali (L-31) — Universita' Telematica UniPegaso (A.A. 2025/2026)  
**Copyright (C) 2026 Francesco Settembrini**

---

## Panoramica del Progetto

**GoGreen** e' un ecosistema prototipale **Mobility as a Service (MaaS)** progettato per l'area metropolitana di Bari, interamente realizzato con **tecnologie open-source**. La piattaforma supera la frammentazione tra trasporto pubblico locale (**AMTAB S.p.A.**) e operatori di micromobilita' elettrica condivisa in modalita' *free-floating* (**RentalCars**, **RentalBikes**, **RentalScooters**), offrendo un unico punto d'accesso digitale per la pianificazione intermodale, la prenotazione atomica e l'emissione del **Biglietto Unico** con QR Code.

### Principi Architetturali Chiave
* **Architettura Multi-Tenant Polimorfica ("Personalita' Camaleonte"):** una singola codebase Python/Django/GeoDjango assume dinamicamente identita' operativa, regole tariffarie e ruolo (provider verticale oppure orchestratore intermodale) tramite configurazione parametrica in container Docker isolati.
* **Single Source of Truth (SSOT):** l'intera business logic, il routing spaziale e la validazione transazionale risiedono sul server; i client web e mobile operano come puri *thin-client* di presentazione.
* **Routing Intermodale su Grafo Multi-Layer:** calcolo del cammino minimo multimodale eseguito nativamente in **PostgreSQL/PostGIS/pgRouting** (`pgr_dijkstra`) tramite Common Table Expressions (CTE), grafo a 5 piani modali sfalsati (pedonale, monopattini, e-bike, auto, bus AMTAB), filtro spaziale a corridoio (`ST_DWithin`) e funzione di costo generalizzato basata sul **Value of Time** (120 s/EUR).
* **Transazionalita' Atomica M2M:** orchestrazione REST/GeoJSON tra GoGreen e i provider verticali con lock pessimistici su database (`select_for_update`) per prevenire race condition e garantire la prenotazione simultanea dei mezzi.

---

## Le Tre Componenti Tecnologiche del Sistema

Il repository e' articolato in tre moduli principali sviluppati con linguaggi e stack specifici:

### 1. `mservices/` — Backend Microservizi e Portali Web (Python 3 / Django / GeoDjango)
* **Stack:** Python 3.12, Django, GeoDjango, Django REST Framework, PostgreSQL 16 + PostGIS + pgRouting, Redis 7, Leaflet.
* **Ruolo:** implementa i 3 Mobility Service Provider verticali (`rentalcars`, `rentalbikes`, `rentalscooters`) e l'orchestratore intermodale (`gogreen`). Espone API RESTful standard (JSON / GeoJSON RFC 7946), gestisce il geocoding ibrido a tre livelli, esegue il routing multimodale e coordina l'emissione del Biglietto Unico.

### 2. `mobile-app/` — Applicazione Mobile Multipiattaforma (C# / .NET MAUI)
* **Stack:** C#, Microsoft .NET MAUI, Mapsui, SkiaSharp (proiezione EPSG:3857).
* **Ruolo:** client nativo cross-platform (Android, iOS, Windows) basato su codebase unica configurabile sia per i singoli operatori sia per l'aggregatore GoGreen. Integra geolocalizzazione GPS, rendering vettoriale di flotte e percorsi GeoJSON, navigazione vocale Text-to-Speech (TTS) e portafoglio titoli digitali con QR Code.

### 3. `dev-tools/` — Visual Debugger 3D e Strumenti Topologici (C++17 / Qt / SGI Open Inventor)
* **Stack:** C++17, Qt, Coin3D / SGI Open Inventor, modello altimetrico DEM SRTM + texture OpenStreetMap.
* **Ruolo:** strumento desktop di diagnostica e validazione topologica del grafo multi-layer. Visualizza in 3D la stratificazione altimetrica dei piani modali (+15m pedonale, +20m monopattini, +25m bici, +30m auto, +35m bus AMTAB) e le rampe inclinate di interscambio per collaudare la query SQL CTE prima del deploy in produzione.

---

## Demo Live Online (Ambiente Cloud VPS)

L'intero ecosistema e' distribuito su VPS Linux con Docker Compose e reverse proxy HTTPS:

* **Versione Digitale Interattiva della Tesi:** https://maas-tesi.francescosettembrini.it* **Orchestratore MaaS GoGreen:** https://maas-gogreen.francescosettembrini.it* **Provider Verticali:** [RentalCars](https://maas-rentalcars.francescosettembrini.it) | [RentalBikes](https://maas-rentalbikes.francescosettembrini.it) | [RentalScooters](https://maas-rentalscooters.francescosettembrini.it)
* **Webmail Ispezione Ticket QR (Mailpit):** https://maas-mail.francescosettembrini.it* **App Mobile Android in Cloud (Redroid + scrcpy-web):** https://maas-android.francescosettembrini.it* **Visual Debugger 3D in Cloud (Wine + noVNC):** https://maas-win64.francescosettembrini.it Avvio Rapido Locale dell'Infrastruttura Backend (`mservices`)

Per riprodurre localmente l'ecosistema containerizzato (12 container Docker con database PostGIS pre-popolato con stradario OSM di Bari e rete AMTAB):

### Linux / macOS / WSL2 (Bash)

    cd mservices
    chmod +x *.sh
    ./tenants_run.sh -t all

### Windows (PowerShell)

    cd mservices
    powershell -ExecutionPolicy Bypass -File .\tenants_run.ps1 -t all

*(Nota: se si dispone di poca RAM, e' possibile avviare un singolo servizio verticale sostituendo `-t all` con `-t rentalcars`, `-t rentalbikes` o `-t rentalscooters`).*

* **Portale Aggregatore GoGreen:** `http://localhost:8540` (Verticali: `8510`, `8520`, `8530`)
* **Credenziali di Test (definite in `mservices/tenants.env`):** `admin` / `admin-maas` — `staff` / `staff-maas` — `user` / `user-maas`

Per la documentazione tecnica completa sugli script multi-tenant, porte PostGIS (`5510`–`5540`) e configurazione, consultare [`mservices/README.md`](./mservices/README.md).
