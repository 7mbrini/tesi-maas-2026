# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render, redirect, get_object_or_404
from django.contrib.admin.views.decorators import staff_member_required
from rest_framework import generics
from .models import Vehicle
from .forms import VehicleForm
from .serializers import VehicleDetailSerializer, VehicleLocationSerializer

from django.shortcuts import render, get_object_or_404, redirect
from django.contrib.admin.views.decorators import staff_member_required

from utils.logs import *


@staff_member_required
def admin_edit_vehicle(request, vehicle_id):
    vehicle = get_object_or_404(Vehicle, id=vehicle_id)

    if request.method == 'POST':
        form = VehicleForm(request.POST, request.FILES, instance=vehicle, user=request.user)
        if form.is_valid():
            form.save()
                                            # Ricarica la stessa pagina per mostrare i dati salvati
            return redirect('admin-edit-vehicle', vehicle_id=vehicle.id)
        else:
            log_print("Errori del form di editing dei veicoli", form.errors)
    else:
        form = VehicleForm(instance=vehicle, user=request.user)

    context = {'form': form, 'vehicle': vehicle}
    return render(request, 'vehicles/admin_edit_vehicle.html', context)


# API View: Complete details (standard DRF ListAPIView)
class VehicleDetailAPIView(generics.ListAPIView):
    queryset = Vehicle.objects.all()
    serializer_class = VehicleDetailSerializer


# API View : Geo locations (standard DRF ListAPIView, serializer handles GeoJSON)
class VehicleLocationAPIView(generics.ListAPIView):
    queryset = Vehicle.objects.all()
    serializer_class = VehicleLocationSerializer

