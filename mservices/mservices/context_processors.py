# Copyright (c) 2026 Francesco Settembrini

from django.conf import settings

def tenant_context(request):
    """
    Inietta automaticamente i metadati camaleonte del tenant corrente
    all'interno del contesto globale di tutti i template HTML.
    """
    return {
        'TENANT_NAME': getattr(settings, 'TENANT_NAME', 'default'),
        'TENANT_TITLE': getattr(settings, 'TENANT_TITLE', 'MaaS Rentals'),
        'COMPANY_NAME': getattr(settings, 'COMPANY_NAME', 'MaaS Systems'),
        'COMPANY_ADDRESS': getattr(settings, 'COMPANY_ADDRESS', 'Bari, Italy'),
        'COMPANY_PHONE': getattr(settings, 'COMPANY_PHONE', '+39 080 000 000'),
        'VEHICLE_RED_SVG': getattr(settings, 'VEHICLE_RED_SVG', 'default_red.svg'),
        'VEHICLE_GREEN_SVG': getattr(settings, 'VEHICLE_GREEN_SVG', 'default_green.svg'),
        'CAROUSEL_PREFIX': getattr(settings, 'CAROUSEL_PREFIX', 'default_'),
        'TENANT_FAVICON': getattr(settings, 'TENANT_FAVICON', 'default_favicon.png'),
    }
