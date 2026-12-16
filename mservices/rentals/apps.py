# Copyright (c) 2026 Francesco Settembrini

import os
from django.apps import AppConfig


class RentalsConfig(AppConfig):
    default_auto_field = 'django.db.models.BigAutoField'
    name = 'rentals'
    label = 'rentals'

    _thread_started = False

    def ready(self):
        if not RentalsConfig._thread_started:
            RentalsConfig._thread_started = True

            from rentals.async_monitors import launch_all_monitors
            launch_all_monitors()
            pass
