# Copyright (c) 2026 Francesco Settembrini

"""
URL configuration for rentalvehicles project.
"""

from django.contrib import admin
from django.urls import path, include, re_path
from django.conf import settings
from django.conf.urls.static import static
from django.views.static import serve

urlpatterns = [
    #path('admin/', admin.site.urls),

    path('', include('main.urls')),       # Home Page
    path('vehicles/', include('vehicles.urls')),   # Vehicle management and API
    path('accounts/', include('accounts.urls')), # Accounts manageent
    path('payments/', include('payments.urls')), # Payents management
    #path('tools/', include('tools.urls')),  # Tools for test database
    path('api/v1/', include('api.urls')), # django rest framework api

    #path('maas_service/', include('maas_service.urls')) if personality == 'gogreen'
    #else path('rentals_service/', include('rentals_service.urls')),
    #path('rentals/', include('rentals.urls')),
    path('bookings/', include('bookings.urls')),
    path('backoffice/', include('backoffice.urls')),
]

# Rotta /admin/ inibita in modalità DEBUG (attiva solo se DEBUG = False)
# (Se invece vuoi inibirla sul VPS quando DEBUG = False, cambia in: if settings.DEBUG:)
if settings.DEBUG:
    urlpatterns.insert(0, path('admin/', admin.site.urls))

# GoGreen non ha un suo parco veicoli ma GESTISCE quelli dgli altri servizi
#if settings.TENANT_NAME != "gogreen":
#    urlpatterns += path('tools/', include('tools.urls')),  # Tools for test database
if settings.TENANT_NAME != "gogreen":
    urlpatterns += [
        path('tools/', include('tools.urls')),
    ]

# Disaccoppiamento delle API in base al ruolo del container (Polimorfismo di rete)
if settings.TENANT_NAME == "gogreen":
    urlpatterns += [
        path('rentals/', include('maas.urls')),
    ]
else:
    urlpatterns += [
        path('rentals/', include('rentals.urls')),
    ]


# --- MODIFICA 3: Gestione MEDIA e STATIC sia in Debug che in Produzione ---
if settings.DEBUG:
    # In locale (Docker Desktop), Django serve tutto automaticamente
    urlpatterns += static(settings.MEDIA_URL, document_root=settings.MEDIA_ROOT)
    urlpatterns += static(settings.STATIC_URL, document_root=settings.STATIC_ROOT)
else:
    # Sul VPS (Produzione), forziamo Django a servire i file MEDIA (immagini auto)
    # WhiteNoise gestisce gli STATIC, ma questa regola serve per i MEDIA
    urlpatterns += [
        re_path(r'^media/(?P<path>.*)$', serve, {'document_root': settings.MEDIA_ROOT}),
    ]
