# Copyright (c) 2026 Francesco Settembrini

from django import forms
from django.conf import settings  # <--- Importiamo i settings per leggere il Tenant


class RentalsForm(forms.Form):
    # scelta per il numero di porte
    CHOICES_DOORS = (
        ('0', 'any'),
        ('3', '3'),
        ('5', '5'),
    )
    # scelta per il numero di posti
    CHOICES_SEATS = (
        ('0', 'any'),
        ('2', '2'),
        ('4', '4'),
        ('6', '6'),
    )

    SMALLINT_MAX = (1 << 15) - 1
    # scelta predefinita per il raggio di ricerca
    CHOICES_BUFFER = (
        (SMALLINT_MAX, 'no limits'),
        (100, '100 m'),
        (250, '250 m'),
        (500, '500 m'),
        (600, '600 m'),
        (750, '750 m'),
        (1000, '1000 m'),
        (1500, '1500 m'),
    )

    listbox_doors = forms.ChoiceField(
        choices=CHOICES_DOORS,
        label="doors ",
        widget=forms.Select()
    )

    listbox_seats = forms.ChoiceField(
        choices=CHOICES_SEATS,
        label="seats ",
        widget=forms.Select()
    )
    # buffer attorno alla posizione dell'utente
    buffer = forms.TypedChoiceField(
        choices=CHOICES_BUFFER,
        coerce=int,  # Converte automaticamente la stringa selezionata in un intero Python
        label='Search radius ',
        initial=500,
        required=True,
        widget=forms.Select(attrs={
            'class': 'form-control-sm',  # Mantiene la dimensione ridotta di Bootstrap
            'style': 'width: 110px;',  # Larghezza fissa adatta al testo "500 m"
        })
    )

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)

        # Recuperiamo il tenant iniettato da Docker, ripulito e in minuscolo
        tenant = str(getattr(settings, 'TENANT_NAME', 'default')).strip().lower()

        # Se il servizio NON riguarda le auto (quindi è rentalbikes o rentalscooters)
        # eliminiamo i selettori di porte e posti dalla form
        if tenant != 'rentalcars':
            self.fields.pop('listbox_doors', None)
            self.fields.pop('listbox_seats', None)
