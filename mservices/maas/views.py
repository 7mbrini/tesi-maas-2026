# Copyright (c) 2026 Francesco Settembrini

from django.shortcuts import render

from django.http import HttpResponse

def maas_view(request):
    #return HttpResponse("rentals on maas")
    return render(request, "maas/maas.html")
