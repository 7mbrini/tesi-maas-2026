Write-Output "Arresto della demo locale: RentalCars..."

docker compose -f docker-compose-rentalcars.yml -p "rentalcars-demo" down

Write-Output "Demo arrestata e container rimossi correttamente."
