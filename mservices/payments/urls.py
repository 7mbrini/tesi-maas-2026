# Copyright (c) 2026 Francesco Settembrini

from django.urls import path
from . import views

urlpatterns = [
    path('initiate/<int:vehicle_id>/', views.payment_initiate, name='payment_initiate'),
    path('initiate-maas/', views.payment_initiate_maas, name='payment_initiate_maas'),
    path('pay/', views.payment_pay, name='payment_pay'),
    path('process/', views.payment_process, name='payment_process'),
    path('success/<str:token>/', views.payment_success, name='payment_success'),
    path('failure/', views.payment_failure, name='payment_failure'),
    path('download/<str:token>/<str:license_plate>/', views.download_ticket_pdf, name='download_ticket_pdf'),
]
