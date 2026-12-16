# Copyright (c) 2026 Francesco Settembrini

# =============================================================================
# Django settings for RentalCars project.
# =============================================================================

import os
from pathlib import Path
from utils.logs import log_print

# Importazione ed esecuzione pulita della personalità del tenant
from utils.tenant_loader import load_personality


# Build paths inside the project like this: BASE_DIR / 'subdir'.
BASE_DIR = Path(__file__).resolve().parent.parent

# Debug Switch: True in sviluppo, False in deployment sul VPS
#DEBUG = os.environ.get('DJANGO_DEBUG') == 'True'
#DEBUG = True
DEBUG_FILE = BASE_DIR / 'debug.env'
DEBUG = DEBUG_FILE.exists()

# SECURITY WARNING: keep the secret key used in production secret!
SECRET_KEY = os.environ.get('DJANGO_SECRET_KEY', 'django-insecure-change-me-in-production')

# Hosts
ALLOWED_HOSTS = os.environ.get('DJANGO_ALLOWED_HOSTS', 'localhost,127.0.0.1').split(',')

ALLOWED_HOSTS += [
'rentalcars-web',  # Consente la chiamata interna Docker per questo specifico container
'rentalbikes-web',  # (Aggiungilo corrispondente nei rispettivi settings.py)
'rentalscooters-web',
'gogreen-web',
]


# =============================================================================
# CONFIGURAZIONE SMTP COMMUTABILE (LOCALE / VPS)
# =============================================================================
EMAIL_BACKEND = 'django.core.mail.backends.smtp.EmailBackend'
EMAIL_PORT = 1025
EMAIL_USE_TLS = False

if DEBUG:
    # Sviluppo in locale (Windows)
    EMAIL_HOST = 'host.docker.internal'
else:
    # Ambiente di produzione sul VPS (Linux Ubuntu)
    EMAIL_HOST = '172.17.0.1'

# Necessario quando Django è dietro un Proxy (Plesk/Nginx) per gestire HTTPS correttamente
if not DEBUG:
    SECURE_PROXY_SSL_HEADER = ('HTTP_X_FORWARDED_PROTO', 'https')
    USE_X_FORWARDED_HOST = True


INSTALLED_APPS = [
    'django.contrib.admin',
    'django.contrib.auth',
    'django.contrib.contenttypes',
    'django.contrib.sessions',
    'django.contrib.messages',
    'django.contrib.staticfiles',

    'django.contrib.gis',
    'rest_framework',
    'rest_framework_gis',

    'main',
    'vehicles',
    'rentals',
    'bookings',
    'accounts',
    'payments',
    'backoffice',
    'tools',
    'api',
    'utils',
    'maas',
]

MIDDLEWARE = [
    'django.middleware.security.SecurityMiddleware',
    'django.contrib.sessions.middleware.SessionMiddleware',
    'django.middleware.common.CommonMiddleware',
    'django.middleware.csrf.CsrfViewMiddleware',
    'django.contrib.auth.middleware.AuthenticationMiddleware',
    'django.contrib.messages.middleware.MessageMiddleware',
    'django.middleware.clickjacking.XFrameOptionsMiddleware',
]

# Iniezione dinamica di WhiteNoise esclusivamente in ambiente di produzione (Release VPS)
if not DEBUG:
    INSTALLED_APPS.insert(INSTALLED_APPS.index('django.contrib.staticfiles'), 'whitenoise.runserver_nostatic')
    MIDDLEWARE.insert(MIDDLEWARE.index('django.middleware.security.SecurityMiddleware') + 1, 'whitenoise.middleware.WhiteNoiseMiddleware')

DATABASES = {
    'default': {
        'ENGINE': 'django.contrib.gis.db.backends.postgis',
        'NAME': os.environ.get('DB_NAME', 'rentals'),  # CORRETTO: Ripristinato rentals
        'USER': os.environ.get('DB_USER', 'postgres'),
        'PASSWORD': os.environ.get('DB_PASSWORD', 'postgres'),
        'HOST': os.environ.get('DB_HOST', 'db'),
        'PORT': os.environ.get('DB_PORT', '5432'),
    }
}

AUTH_PASSWORD_VALIDATORS = [
    {'NAME': 'django.contrib.auth.password_validation.UserAttributeSimilarityValidator',},
    {'NAME': 'django.contrib.auth.password_validation.MinimumLengthValidator',},
    {'NAME': 'django.contrib.auth.password_validation.CommonPasswordValidator',},
    {'NAME': 'django.contrib.auth.password_validation.NumericPasswordValidator',},
]

TEMPLATES = [
    {
        'BACKEND': 'django.template.backends.django.DjangoTemplates',
        'DIRS': [os.path.join(BASE_DIR, 'templates')],
        'APP_DIRS': True,
        'OPTIONS': {
            'context_processors': [
                'django.template.context_processors.request',
                'django.contrib.auth.context_processors.auth',
                'django.contrib.messages.context_processors.messages',

                # Iniezione dinamica dei metadati del tenant
                'mservices.context_processors.tenant_context',
            ],
        },
    },
]

WSGI_APPLICATION = 'mservices.wsgi.application'

# Default Django
LANGUAGE_CODE = 'en-us'
TIME_ZONE = 'UTC'
USE_I18N = True
USE_L10N = True
USE_TZ = True


ROOT_URLCONF = 'mservices.urls'  # CORRETTO: Ripristinato rentals.urls centralizzato
LOGIN_REDIRECT_URL = '/bookings/'

# Static files (CSS, JavaScript, Images)
STATIC_URL = '/static/'

# Cartella dove collectstatic copierà i file
STATIC_ROOT = os.path.join(BASE_DIR, 'staticfiles')

# Cartella sorgente dei file statici
STATICFILES_DIRS = [
    os.path.join(BASE_DIR, 'static'),
]

# Attivo solo sulla VPS per massimizzare la ricerca degli asset compressi
WHITENOISE_USE_FINDERS = not DEBUG

# Media files configuration
MEDIA_URL = '/media/'
MEDIA_ROOT = os.path.join(BASE_DIR, 'media')

CSRF_TRUSTED_ORIGINS = os.environ.get(
    'DJANGO_CSRF_TRUSTED_ORIGINS',
    'http://localhost:8510,http://127.0.0.1:8510,http://localhost:8000'
).split(',')

CACHES = {
    "default": {
        "BACKEND": "django_redis.cache.RedisCache",
        #"LOCATION": "redis://redis:6379/1", # Punta al nome del servizio 'redis'
        "LOCATION": f"redis://{os.environ.get('REDIS_HOST', 'redis')}:6379/1",
        "OPTIONS": {
            "CLIENT_CLASS": "django_redis.client.DefaultClient",
        }
    }
}

# Storage statici
if not DEBUG:
    STORAGES = {
        "default": {
            "BACKEND": "django.core.files.storage.FileSystemStorage",
        },
        "staticfiles": {
            "BACKEND": "whitenoise.storage.CompressedStaticFilesStorage",
        },
    }
else:
    STORAGES = {
        "default": {
            "BACKEND": "django.core.files.storage.FileSystemStorage",
        },
        "staticfiles": {
            "BACKEND": "django.contrib.staticfiles.storage.StaticFilesStorage",
        },
    }

LOGGING = {
    'version': 1,
    'disable_existing_loggers': False,
    'formatters': {
        'verbose': {
            'format': '{levelname} {asctime} {module} {message}',
            'style': '{',
        },
    },
    'handlers': {
        'console': {
            'class': 'logging.StreamHandler',
            'formatter': 'verbose',
        },
    },
    'loggers': {
        'django': {
            'handlers': ['console'],
            'level': 'INFO',
        },
        'api': {
            'handlers': ['console'],
            'level': 'DEBUG',
            'propagate': True,
        },
    },
}

CSRF_COOKIE_SECURE = not DEBUG
SESSION_COOKIE_SECURE = not DEBUG

# Forza il browser a dichiarare l'origine delle richieste per le mappe OSM
SECURE_REFERRER_POLICY = "strict-origin-when-cross-origin"


from utils.logs import log_clear

if os.environ.get('RUN_MAIN') == 'true':
    try:
        log_clear()
    except Exception as log_err:
        print(f"[SETTINGS] Impossibile pulire i log all'avvio: {str(log_err)}")


# Spacchetta il dizionario impostando le variabili globali in linea (TENANT_NAME, COMPANY_NAME, ecc.)
globals().update(load_personality())


# if DEBUG:
#     log_print(f"Tenant attivo: {TENANT_NAME}")
#     log_print(f"Tenant icon: {TENANT_FAVICON}")
#     log_print(f"Vehicle green: {VEHICLE_GREEN_SVG}")
#     log_print(f"Vehicle red: {VEHICLE_RED_SVG}")


