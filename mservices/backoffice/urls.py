# Copyright (c) 2026 Francesco Settembrini

from django.urls import path

from . import views

urlpatterns = [
    path('', views.backoffice_view, name='backoffice'),
]

