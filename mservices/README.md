# MaaS Microservices su Architettura Multi-Tenant
**Copyright (C) 2026 Francesco Settembrini**  
*Project Work — Tesi di Laurea, Universita' Telematica UniPegaso*

---

## Panoramica dell'Architettura

Questo modulo implementa il backend dell'ecosistema **Mobility as a Service (MaaS)** basato su un'architettura **multi-tenant a istanze isolate**.  
Un'unica codebase Django/GeoDjango assume dinamicamente identita', parametri operativi e flotta veicoli in base alla configurazione del singolo tenant (`TENANT_NAME`), orchestrando **12 container Docker** suddivisi in 4 istanze indipendenti (ciascuna con Python/Django, PostgreSQL 16 + PostGIS + pgRouting e Redis 7):

* **3 Mobility Service Provider (MSP) verticali:**
  * `rentalcars` — Car Sharing (`http://localhost:8510`)
  * `rentalbikes` — Bike Sharing (`http://localhost:8520`)
  * `rentalscooters` — Scooter Sharing (`http://localhost:8530`)
* **1 Servizio Aggregatore / Orchestratore MaaS:**
  * `gogreen` — Piattaforma integrata che interroga i servizi verticali via REST API (`http://localhost:8540`)

---

## Prerequisiti

* **Docker** e **Docker Compose** installati e avviati (daemon Docker attivo).
* Almeno **4 GB di RAM** disponibili per l'esecuzione simultanea di tutte e 4 le istanze (oppure circa **1–1.5 GB di RAM** per avviare un singolo servizio verticale).

---

## Avvio Rapido (Quick Start da Zero)

Posizionarsi nella directory `mservices` (dove risiedono `tenants.env`, `rentals.sql.gz` e gli script di gestione) e lanciare un unico comando.

### Avvio dell'intero ecosistema (tutti e 4 i tenant)

**Linux / macOS / WSL2 (Bash):**

    chmod +x *.sh
    ./tenants_run.sh -t all

**Windows (PowerShell):**

    powershell -ExecutionPolicy Bypass -File .\tenants_run.ps1 -t all

### Avvio di un singolo servizio verticale (es. `rentalcars`, consigliato se si ha poca RAM)

**Linux / macOS / WSL2 (Bash):**

    chmod +x *.sh
    ./tenants_run.sh -t rentalcars

**Windows (PowerShell):**

    powershell -ExecutionPolicy Bypass -File .\tenants_run.ps1 -t rentalcars

*(Nota: allo stesso modo e' possibile avviare singolarmente `rentalbikes`, `rentalscooters` o `gogreen`).*

### Cosa esegue automaticamente `tenants_run`
1. Pulizia di eventuali container e volumi precedenti per ripartire da uno stato iniziale pulito.
2. Costruzione delle immagini Docker e avvio dei servizi (`-db`, `-redis`, `-web`) per i tenant selezionati.
3. Ripristino della **base dati comune** (`rentals.sql.gz`) con stradario OSM di Bari, grafo pgRouting, rete GTFS AMTAB e utenti di sistema.
4. Popolamento delle **flotte specifiche** sulle tre bounding box di Bari per i servizi verticali, lasciando `gogreen` come aggregatore puro.

---

## Comandi di Gestione Multi-Tenant

Tutti gli script accettano il parametro `-t <tenant|all>` (dove `<tenant>` puo' essere `rentalcars`, `rentalbikes`, `rentalscooters` o `gogreen`):

* **Avvio completo da zero:** `./tenants_run.sh -t all` (Linux/WSL2) — `.\tenants_run.ps1 -t all` (Windows)
* **Solo avvio container (mantiene i dati):** `./tenants_start.sh -t all` — `.\tenants_start.ps1 -t all`
* **Reset e ricarica DB + flotte:** `./tenants_load_database.sh -t all` — `.\tenants_load_database.ps1 -t all`
* **Arresto servizi (aggiungere `-v` per rimuovere i volumi):** `./tenants_stop.sh -t all` — `.\tenants_stop.ps1 -t all`

---

## Mappa delle Porte e Servizi Attivi

* **`rentalcars`** (Provider Auto): Web `http://localhost:8510` — DB `localhost:5510` — Redis `localhost:6510`
* **`rentalbikes`** (Provider Bici): Web `http://localhost:8520` — DB `localhost:5520` — Redis `localhost:6520`
* **`rentalscooters`** (Provider Monopattini): Web `http://localhost:8530` — DB `localhost:5530` — Redis `localhost:6530`
* **`gogreen`** (**Orchestratore MaaS**): Web `http://localhost:8540` — DB `localhost:5540` — Redis `localhost:6540`

---

## Guida all'Uso e Credenziali

Al termine del setup aprire sul browser il portale aggregatore **GoGreen** (`http://localhost:8540`) oppure uno dei singoli servizi verticali (es. `http://localhost:8510` per `rentalcars`):

* **Simulazione Noleggio (`/rentals/`):** il marker blu rappresenta la posizione dell'utente (fare click sulla mappa o trascinare il marker). Selezionare le caratteristiche del veicolo e avviare la query; per i mezzi disponibili si puo' avviare il noleggio cliccando su **Rent Now** (la procedura di acquisto e' simulata e i dati della carta di credito sono fittizi).
* **Strumenti Diagnostici (`/tools/`):** gestione dei database di test e importazione dati geografici.

### Credenziali di Default (definite in `tenants.env`)

* **Amministratore Django:** username `admin` — password `admin-maas`
* **Staff Operativo:** username `staff` — password `staff-maas`
* **Utente Standard:** username `user` — password `user-maas`
* **Account M2M Hub:** username `gogreen` — password `gogreen-maas`

---

## Accesso Diretto ai Database PostGIS

Ogni container PostgreSQL/pgRouting espone il database `rentals` sulla porta dedicata (`5510`–`5540`) con le seguenti proprieta':

* **Database:** `rentals`
* **User:** `postgres`
* **Password:** `postgres`

Per ulteriori dettagli relativi al setup consultare i file `tenants.env`, `Dockerfile`, `docker-compose.yaml` e `settings.py`.
