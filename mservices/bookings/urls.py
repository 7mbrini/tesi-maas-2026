# Copyright (c) 2026 Francesco Settembrini

from django.urls import path

from . import views

urlpatterns = [
    path('', views.bookings_view, name='bookings_view'),
]

