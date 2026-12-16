# Copyright (c) 2026 Francesco Settembrini

from django.urls import path
from .views import tools_view, tools_create_test_db

urlpatterns = [
    path('', tools_view, name='tools'),
    path('create-test-db', tools_create_test_db, name='create-test-db'),
]

