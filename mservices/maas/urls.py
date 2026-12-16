# Copyright (c) 2026 Francesco Settembrini

from django.urls import path
from .views import maas_view

urlpatterns = [
    path('', maas_view, name='rentals'),
]

