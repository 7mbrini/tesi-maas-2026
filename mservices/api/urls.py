# Copyright (c) 2026 Francesco Settembrini

from django.urls import path
from django.urls import re_path
from . import views

urlpatterns = [
    # Core resources: Vehicles
    path('vehicles/', views.api_vehicles_get_all, name='api_vehicles_get_all'),
    path('vehicles/available/<str:service_type>/', views.api_vehicles_get_availables,
         name='api_vehicles_get_availables'),

    # Filtering queries
    path('vehicles/license-plate/<str:license_plate>/', views.api_vehicles_get_by_license_plate,
         name='api_vehicles_get_by_license_plate'),
    path('vehicles/seats/<int:seats>/', views.api_vehicles_get_by_seats, name='api_vehicles_get_by_seats'),
    path('vehicles/doors/<int:doors>/', views.api_vehicles_get_by_doors, name='api_vehicles_get_by_doors'),
    path('vehicles/range-km/<int:range>/', views.api_vehicles_get_by_range_km, name='api_vehicles_get_by_range'),
    re_path(r'vehicles/nearest-pos/(?P<latitude>[0-9.]+)/(?P<longitude>[0-9.]+)/(?P<radius>[0-9.]+)/$',
            views.api_vehicles_get_by_nearest_pos, name='api_vehicles_get_by_nearest_pos'),

    # Operations
    path('vehicles/unlock/', views.api_vehicle_unlock, name='api_vehicle_unlock'),
    path('vehicles/rent/', views.api_vehicle_rent, name='api_vehicle_rent'),

    # Accounts & Bookings
    path('booking-history/', views.api_booking_history, name='api_booking_history'),
    path('user/login/', views.api_user_login, name='api_user_login'),
    path('user/register/', views.api_register_account, name='api_register_account'),

    # MaaS GoGreen Orchestrator Core Services
    path('routes/calculate/', views.api_get_route, name='api_get_route'),
    path('maas/rent/', views.api_gogreen_intermodal_rent, name='api_gogreen_intermodal_rent'),
    path('geocode/forward/', views.api_geocode, name='api_geocode'),
    path('geocode/reverse/', views.api_reverse_geocode, name='api_reverse_geocode'),
]
