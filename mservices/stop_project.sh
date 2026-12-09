#!/bin/bash
set -e

echo "Arresto della demo locale: RentalCars..."

docker compose -f docker-compose-rentalcars.yml -p "rentalcars-demo" down

echo "Demo arrestata e container rimossi correttamente."
