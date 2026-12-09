#!/bin/bash
set -e

echo "Avvio della demo locale: RentalCars..."

export DJANGO_SECRET_KEY=$(openssl rand -base64 36)

docker compose -f docker-compose-rentalcars.yml -p "rentalcars-demo" up -d --build

echo ""
echo "Servizio avviato! Apri il browser su: http://localhost:8000"
