# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render
from django.http import HttpResponse
from django.contrib.auth.decorators import login_required

@login_required
def bookings_view(request):
    return render(request, "bookings/bookings.html")


