# Copyright (c) 2026 Francesco Settembrini

import os
import random
from django.conf import settings
from django.shortcuts import render
from django.templatetags.static import static

from vehicles.models import Vehicle


# =============================================================================
# Renders the main landing page mit Dynamic Random Centralized Carousel
# =============================================================================
def home_view(request):
    prefix = getattr(settings, 'CAROUSEL_PREFIX', 'default_')

    # Pool unico e centralizzato di 12 didascalie generiche sulla mobilità sostenibile
    sustainable_captions = [
        # Le tue didascalie originali (mantenute intatte al 100%)
        "Drive Green, Drive Today.",
        "Electrify Your Journey.",
        "The Future of Mobility. Available Now.",
        "Silent Miles, Zero Emissions.",
        "Rent Electric. Change the Current.",

        "Clean Power for Your Daily Commute.",
        "Smart Choices for Sustainable Cities.",
        "Zero Fuel, Maximum Freedom.",
        "Your All-in-One Eco-Friendly Transit Hub.",
        "Shaping the Future of Urban Mobility.",
        "Connect, Transit, and Go Green.",
        "Unified Transit, Divided Carbon Footprint."
    ]

    # 1. Scansione del File System per trovare le immagini bitmap sul disco
    images_dir = os.path.join(settings.BASE_DIR, 'main', 'static', 'main', 'images')
    carousel_items = []

    if os.path.exists(images_dir):
        # Troviamo tutti i file fisici che iniziano con il prefisso corrente del tenant
        all_image_files = [
            f for f in os.listdir(images_dir)
            if f.startswith(prefix) and f.lower().endswith(('.jpg', '.jpeg', '.png'))
        ]

        if all_image_files:
            all_image_files.sort()  # Coerenza numerica (_01, _02...)

            # Stabiliamo quante immagini visualizzare: un numero random tra 3 e 6
            max_allowed = min(6, len(all_image_files))
            min_allowed = min(3, max_allowed)

            sample_size = random.randint(min_allowed, max_allowed)

            # Estraiamo le immagini dal set totale senza ripetizioni
            selected_images = random.sample(all_image_files, sample_size)
            selected_images.sort()  # Manteniamo l'ordine sequenziale per il carosello

            # Estraiamo un sottoinsieme di didascalie univoche dal pool centrale
            # pari al numero di immagini selezionate (così non ci sono doppioni nella stessa sessione)
            selected_captions = random.sample(sustainable_captions, sample_size)

            # 2. Accoppiamento atomico nel dizionario per il template
            for idx, filename in enumerate(selected_images):
                carousel_items.append({
                    'image_url': static(f"main/images/{filename}"),
                    'caption': selected_captions[idx]
                })

    # Fallback di sicurezza estrema se la cartella degli asset dovesse essere vuota
    if not carousel_items:
        carousel_items.append({
            'image_url': static("main/images/default_01.jpg"),
            'caption': "The Future of Mobility. Available Now."
        })

    context = {
        'carousel_items': carousel_items
    }

    return render(request, 'main/home.html', context)


# =============================================================================
# Policies View
# =============================================================================
def policies_view(request):
    return render(request,'main/policies.html')


# =============================================================================
# Renders a simple about page.
# (Template needs to be created in main/templates/main/about.html)
# =============================================================================
def about_view(request):
    return render(request, 'main/about.html')


# =============================================================================
# Renders a simple about page.
# (Template needs to be created in main/templates/main/about.html)
# =============================================================================
def contacts_view(request):
    return render(request, 'main/contacts.html')

