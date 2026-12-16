# Copyright (c) 2026 Francesco Settembrini

#
# from django.contrib.gis import forms
# from .models import Vehicle
#
# class VehicleForm(forms.ModelForm):
#     class Meta:
#         model = Vehicle
#         fields = ['id', 'license_plate', 'seats', 'hourly_rate', 'doors', 'image', 'range_km', 'is_out_of_service']
#         widgets = {
#             'license_plate': forms.TextInput(attrs={'class': 'form-control'}),
#             'seats': forms.NumberInput(attrs={'class': 'form-control', 'min': 2, 'max': 6}),
#             'hourly_rate': forms.NumberInput(attrs={'class': 'form-control', 'step': '0.01'}),
#             'doors': forms.Select(attrs={'class': 'form-select'}),
#             'range_km': forms.NumberInput(attrs={'class': 'form-control', 'min': 0}),
#             'is_out_of_service': forms.CheckboxInput(attrs={'class': 'form-check-input'}),
#         }
#
#         # Sostituiamo l'help_text del modello impostandolo a vuoto per questo form
#         help_texts = {
#             'is_out_of_service': '',
#         }


# (C) 2026 Francesco Settembrini

from django.contrib.gis import forms
from .models import Vehicle

class VehicleForm(forms.ModelForm):
    class Meta:
        model = Vehicle
        fields = ['id', 'license_plate', 'seats', 'hourly_rate', 'doors', 'image', 'range_km', 'is_out_of_service']
        widgets = {
            'license_plate': forms.TextInput(attrs={'class': 'form-control'}),
            'seats': forms.NumberInput(attrs={'class': 'form-control', 'min': 2, 'max': 6}),
            'hourly_rate': forms.NumberInput(attrs={'class': 'form-control', 'step': '0.01'}),
            'doors': forms.Select(attrs={'class': 'form-select'}),
            'range_km': forms.NumberInput(attrs={'class': 'form-control', 'min': 0}),
            'is_out_of_service': forms.CheckboxInput(attrs={'class': 'form-check-input'}),
        }

        # Sostituiamo l'help_text del modello impostandolo a vuoto per questo form
        help_texts = {
            'is_out_of_service': '',
        }

    def __init__(self, *args, **kwargs):
        # Estraiamo l'utente passato dalla vista (usiamo pop per non rompere il super)
        user = kwargs.pop('user', None)
        super().__init__(*args, **kwargs)

        # Se l'utente fa parte dello staff ma NON è l'admin supremo
        if user and user.is_staff and not user.is_superuser:
            # Cicliamo su tutti i campi presenti nella form
            for field_name, field in self.fields.items():
                # Blocchiamo tutto tranne la flag del fuori servizio
                if field_name != 'is_out_of_service':
                    field.disabled = True
