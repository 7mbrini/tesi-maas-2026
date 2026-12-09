# Copyright (c) 2026 Francesco Settembrini

from django.urls import path

from . import views

urlpatterns = [
    path('', views.home_view, name='home'),
    path('about/', views.about_view, name='about'),
    path('policies/', views.policies_view, name='policies'),
    path('contacts/', views.contacts_view, name='contacts'),
]

