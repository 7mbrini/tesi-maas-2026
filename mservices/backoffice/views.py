# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render

from utils.logs import log_clear, log_print

from vehicles.models import Vehicle


# =============================================================================
# Renders the main landing page, listing usable vehicles from the 'vehicles' app.
# =============================================================================
def backoffice_view(request):
                                            # Il filtro legge dinamicamente
                                            # la costante dal modello Vehicle
    vehicles_list = Vehicle.objects.filter(
        battery_percentage__gt=Vehicle.MIN_BATTERY_LEVEL
    ).order_by('hourly_rate')


    log_clear()
    log_print(f'vehicles count: {vehicles_list.count()}')

    context = {'vehicles_list': vehicles_list}
    return render(request, 'backoffice/backoffice.html', context)
