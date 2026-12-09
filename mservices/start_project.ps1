Write-Output "Avvio della demo locale: RentalCars..."

$Bytes = New-Object byte[] 36
[System.Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($Bytes)
$env:DJANGO_SECRET_KEY = [Convert]::ToBase64String($Bytes)

docker compose -f docker-compose-rentalcars.yml -p "rentalcars-demo" up -d --build

Write-Output ""
Write-Output "Servizio avviato! Apri il browser su: http://localhost:8000"
