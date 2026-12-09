// Copyright (c) 2026 Francesco Settembrini

using static RentalsApp.Diagnostics;
using System;
using System.Globalization;
using System.Net.Http;
using System.Net.Http.Json;
using System.Threading.Tasks;
using Microsoft.Maui.Controls;

namespace RentalsApp;

public partial class RentalFormPage : ContentPage
{
    private readonly VehicleProperties _vehicle;
    private readonly HttpClient _httpClient;

    public RentalFormPage(VehicleProperties vehicle)
    {
        InitializeComponent();
        _vehicle = vehicle;
        _httpClient = new HttpClient();

        PRINT($"Unlock Cost: '{_vehicle.Unlock_Cost}' (Vehicle ID: {_vehicle.Id})");

        LblPlate.Text = $"License Plate: {_vehicle.License_Plate}";
        LblRate.Text = $"Base Rate: € {_vehicle.Hourly_Rate}/hour";
        LblUnlockCost.Text = $"Unlock Cost: € {_vehicle.Unlock_Cost}";
        LblRange.Text = $"Available Range: {_vehicle.Range_Km} km";

        EntMinutes.TextChanged += OnMinutesChanged;

        UpdateTotalCost();
    }

    private void UpdateTotalCost()
    {
        BtnConfirm.IsEnabled = false;

        if (string.IsNullOrWhiteSpace(EntMinutes.Text) || 
            !int.TryParse(EntMinutes.Text, out int minutes) || 
            minutes <= 0)
        {
            LblTotalCost.Text = "€ 0.00";
            return;
        }

        try
        {
            double hourlyRate = double.Parse(_vehicle.Hourly_Rate, CultureInfo.InvariantCulture);
            double unlockCost = double.Parse(_vehicle.Unlock_Cost, CultureInfo.InvariantCulture);

            double totalCost = unlockCost + ((hourlyRate / 60.0) * minutes);
            LblTotalCost.Text = $"€ {totalCost:F2}";
        
            BtnConfirm.IsEnabled = true;
        }
        catch
        {
            LblTotalCost.Text = "Calculation error";
        }
    }

    private void OnMinutesChanged(object? sender, TextChangedEventArgs e)
    {
        if (string.IsNullOrWhiteSpace(e.NewTextValue))
        {
            LblTotalCost.Text = "€ 0.00";
            BtnConfirm.IsEnabled = false;
            return; 
        }

        if (int.TryParse(e.NewTextValue, out int minutes) && minutes > 0)
        {
            UpdateTotalCost();
        }
        else
        {
            LblTotalCost.Text = "€ 0.00";
            BtnConfirm.IsEnabled = false;
        }
    }

private async void OnConfirmClicked(object? sender, EventArgs e)
{
    // Disabilitazione temporanea degli input per sicurezza
    BtnConfirm.IsEnabled = false;
    BtnCancel.IsEnabled = false;
    EntMinutes.IsEnabled = false;

    // Se il valore non è valido o è inferiore al minimo prestabilito
    if (!int.TryParse(EntMinutes.Text, out int minutes) || minutes < CommDefs.MinRentalDuration)
    {
        // Mostra il popup di errore in inglese
        await DisplayAlertAsync("Notice", $"Rent duration can't be less than {CommDefs.MinRentalDuration} minutes", "OK");
        
        // Reimposta il valore al minimo e aggiorna il costo
        EntMinutes.Text = CommDefs.MinRentalDuration.ToString();
        UpdateTotalCost();

        // Sblocca nuovamente l'interfaccia per consentire la correzione
        ResetFormInput();
        
        // PUNTO! Interrompe l'esecuzione e NON procede con il noleggio
        return;
    }

    // --- DA QUI IN POI PROCEDE SOLO SE LA DURATA È VALIDA E MAGGIORE O UGUALE AL MINIMO ---
    LoadingOverlay.IsVisible = true;
    AcIndicator.IsRunning = true;
    
    PRINT("=== FASE 1: ATTIVAZIONE TRANSAZIONE BANCARIA ===");
    PRINT($"Simulazione circuito bancario per {minutes} minuti di noleggio...");
    
    await Task.Delay(5000); 

    AcIndicator.IsRunning = false;
    LoadingOverlay.IsVisible = false;

    PRINT("=== FASE 2: REGISTRAZIONE SUL BACKEND DJANGO IN LOCALE ===");
    
    try
    {
        string endpointUrl = $"{CommDefs.BaseUrl}/vehicles/rent/"; 
        PRINT($"Incollo la richiesta POST a: {endpointUrl}");

        string jsonPuro = $"{{" +
                          $"\"username\":\"{CurrentAccount.Username}\"," +
                          $"\"vehicle_id\":{_vehicle.Id}," +
                          $"\"duration_minutes\":{minutes}" +
                          $"}}";

        PRINT($"Payload testuale spedito: {jsonPuro}");

        var content = new StringContent(jsonPuro, System.Text.Encoding.UTF8, "application/json");
        HttpResponseMessage response = await _httpClient.PostAsync(endpointUrl, content);

        if (response.IsSuccessStatusCode)
        {
            BookingResult? result = await response.Content.ReadFromJsonAsync<BookingResult>();
            
            string tokenSblocco = result?.Unlock_Code ?? "000000";
            double importoPagato = result?.Amount_Paid ?? 0.00;

            PRINT($"[SUCCESSO DJANGO] -> Prenotazione N. {result?.Booking_Id} Creata!");
            PRINT($"[TOKEN RILEVATO DAL MODELLO PYTHON]: {tokenSblocco}");
            PRINT($"[TRANSAZIONE GATEWAY]: {result?.Gateway_Transaction_Id}");

            string strReceipt =
                $"Your rental has been successfully registered!\n\n" +
                $"Booking ID: #{result?.Booking_Id}\n" +
                $"Vehicle Plate: {_vehicle.License_Plate}\n" +
                $"Duration: {minutes} minutes\n\n" +
                $"You can find your unlock code and QR-Code at any time inside the Rental History section.";

            await DisplayAlertAsync("Car Rental Confirmed", strReceipt, "OK");
            await Navigation.PopModalAsync();
        }
        else
        {
            string errorContent = await response.Content.ReadAsStringAsync();
            PRINT($"[API REJECTED]: {errorContent}");
            await DisplayAlertAsync("Rental Rejected", "The Django server refused the booking.", "OK");
            ResetFormInput();
        }
    }
    catch (Exception ex)
    {
        PRINT($"[ECCEZIONE DI CONNETTIVITÀ]: {ex.Message}");
        await DisplayAlertAsync("Connection Error", "Unable to communicate with local Django server.", "OK");
        ResetFormInput();
    }
}

    private void ResetFormInput()
    {
        BtnConfirm.IsEnabled = true;
        BtnCancel.IsEnabled = true;
        EntMinutes.IsEnabled = true;
    }

    private async void OnCancelClicked(object? sender, EventArgs e)
    {
        await Navigation.PopModalAsync();
    }
}

public class BookingResult
{
    [System.Text.Json.Serialization.JsonPropertyName("status")]
    public string Status { get; set; } = string.Empty;

    [System.Text.Json.Serialization.JsonPropertyName("booking_id")]
    public int Booking_Id { get; set; }

    [System.Text.Json.Serialization.JsonPropertyName("unlock_code")]
    public string Unlock_Code { get; set; } = string.Empty;

    [System.Text.Json.Serialization.JsonPropertyName("amount_paid")]
    public double Amount_Paid { get; set; }

    [System.Text.Json.Serialization.JsonPropertyName("gateway_transaction_id")]
    public string Gateway_Transaction_Id { get; set; } = string.Empty;
}
