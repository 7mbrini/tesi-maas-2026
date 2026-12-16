# Copyright (c) 2026 Francesco Settembrini

from django.urls import path
from . import views

urlpatterns = [
    path('admin/vehicle/edit/<int:vehicle_id>/', views.admin_edit_vehicle, name='admin-edit-vehicle'),
    path('api/details/', views.VehicleDetailAPIView.as_view(), name='api-vehicle-details'),
    path('api/locations/', views.VehicleLocationAPIView.as_view(), name='api-vehicle-locations'),
]

