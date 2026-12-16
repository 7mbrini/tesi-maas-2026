# Copyright (c) 2026 Francesco Settembrini

import os
import json


def load_personality():
    """
    Esegue il parsing sicuro della variabile d'ambiente MAAS_TENANT_CONFIG
    e restituisce un dizionario completo con i metadati del tenant.
    """
    # Valori di default (fallback)
    defaults = {
        'TENANT_NAME': 'default',
        'TENANT_TITLE': 'MaaS Rentals',
        'COMPANY_NAME': 'MaaS Systems',
        'COMPANY_ADDRESS': 'Bari, Italy',
        'COMPANY_PHONE': '+39 080 000 000',
        'VEHICLE_RED_SVG': 'default_red.svg',
        'VEHICLE_GREEN_SVG': 'default_green.svg',
        'CAROUSEL_PREFIX': 'default_',
        'TENANT_FAVICON': 'default_favicon.png',  # Fallback per la favicon
    }

    config_json = os.environ.get("MAAS_TENANT_CONFIG")

    print("\n=== [DEBUG TENANT] AVVIO FUNZIONE LOAD_PERSONALITY ===")

    if not config_json:
        print("-> Attenzione: MAAS_TENANT_CONFIG assente. Uso i default.")
        return defaults

    try:
        config_dict = json.loads(config_json)
        print("-> Esito: JSON camaleonte caricato con successo!")
        return {
            'TENANT_NAME': config_dict.get("app_name", defaults['TENANT_NAME']),
            'TENANT_TITLE': config_dict.get("app_title", defaults['TENANT_TITLE']),
            'COMPANY_NAME': config_dict.get("company_name", defaults['COMPANY_NAME']),
            'COMPANY_ADDRESS': config_dict.get("company_address", defaults['COMPANY_ADDRESS']),
            'COMPANY_PHONE': config_dict.get("company_phone", defaults['COMPANY_PHONE']),
            'VEHICLE_RED_SVG': config_dict.get("vehicle_red", defaults['VEHICLE_RED_SVG']),
            'VEHICLE_GREEN_SVG': config_dict.get("vehicle_green", defaults['VEHICLE_GREEN_SVG']),
            'CAROUSEL_PREFIX': config_dict.get("carousel_prefix", defaults['CAROUSEL_PREFIX']),
            'TENANT_FAVICON': f'{config_dict.get("carousel_prefix", defaults["CAROUSEL_PREFIX"])}favicon.png',
        }
    except json.JSONDecodeError:
        print("-> Errore: Stringa JSON corrotta. Uso i default.")
        return defaults
