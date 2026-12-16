// Copyright (c) 2026 Francesco Settembrini

using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.IO;
using System.Net.Http;
using System.Net.Http.Json;
using System.Runtime.CompilerServices;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Microsoft.Maui.Controls;

namespace RentalsApp;

public partial class BookingHistoryPage : ContentPage
{
    private readonly MainPage m_MainPage;
    private readonly HttpClient m_HttpClient;

    public ObservableCollection<BookingHistoryItemVisual> VisualBookings { get; set; } = new();

    public BookingHistoryPage(MainPage mainPage)
    {
        InitializeComponent();

        m_MainPage = mainPage;
        m_HttpClient = new HttpClient();
        CvBookings.ItemsSource = VisualBookings;
    }

    protected override async void OnAppearing()
    {
        base.OnAppearing();

        string strUsername = CurrentAccount.Username;

        if (!string.IsNullOrWhiteSpace(strUsername))
        {
            await LoadBookingHistoryAsync(strUsername);
        }
    }

    private async void OnLocateOnMapClicked(object? sender, EventArgs e)
    {
        if (sender is Button locateButton && !string.IsNullOrWhiteSpace(locateButton.AutomationId))
        {
            string targetPlate = locateButton.AutomationId;

            Diagnostics.PRINT($"[HISTORY API] Requesting real-time position for plate: '{targetPlate}'");

            string url = $"{CommDefs.BaseUrl}/vehicles/license-plate/{targetPlate}";

            Diagnostics.PRINT($"Base URL: {CommDefs.BaseUrl}");
            Diagnostics.PRINT($"Final Formatted URL: {url}");

            try
            {
                using var client = new HttpClient();
                client.Timeout = TimeSpan.FromSeconds(4);
                var response = await client.GetAsync(url);

                if (response.IsSuccessStatusCode)
                {
                    string jsonString = await response.Content.ReadAsStringAsync();
                    using var doc = System.Text.Json.JsonDocument.Parse(jsonString);
                    var root = doc.RootElement;

                    if (root.TryGetProperty("lon", out var lonProp) && root.TryGetProperty("lat", out var latProp))
                    {
                        m_MainPage.UpdateBlinking(latProp.GetDouble(), lonProp.GetDouble(), true);
    
                        await Navigation.PopModalAsync();
                    }
                }
            
                await this.DisplayAlertAsync("Vehicle Unavailable", "The selected vehicle is no longer active in the fleet.", "OK");
            }
            catch (Exception ex)
            {
                Diagnostics.PRINT($"[HISTORY HTTP ERROR EXCEPTION]: {ex.Message}");
                await this.DisplayAlertAsync("Error", "Unable to reach the server.", "OK");
            }
        }
    }

    private async Task LoadBookingHistoryAsync(string strUsername)
    {
        VisualBookings.Clear();

        try
        {
            string url = $"{CommDefs.BaseUrl}/booking-history/?username={strUsername}";
            var response = await m_HttpClient.GetFromJsonAsync<BookingHistoryResult>(url);

            if (response != null && response.Status == "success")
            {
                foreach (var item in response.Bookings)
                {
                    VisualBookings.Add(new BookingHistoryItemVisual(item));
                }
            }
            else
            {
                await DisplayAlertAsync("Notice", "No rentals found in your history.", "OK");
            }
        }
        catch (Exception ex)
        {
            Diagnostics.PRINT($"[ERRORE STORICO]: {ex.Message}");
            await DisplayAlertAsync("Connection Error", "Unable to fetch history from Server.", "OK");
        }
    }

    private async void OnTileTapped(object? sender, TappedEventArgs e)
    {
        if (e.Parameter is BookingHistoryItemVisual tappedTile)
        {
            // 1. Invertiamo lo stato (apre o chiude la Tile con l'effetto fading)
            tappedTile.IsExpanded = !tappedTile.IsExpanded;

            // 2. Se l'utente ha APERTO la Tile, chiudiamo tutte le altre e scrolliamo in cima
            if (tappedTile.IsExpanded)
            {
                // Ciclo per chiudere tutte le altre tiles attualmente aperte
                foreach (var booking in VisualBookings)
                {
                    if (booking != tappedTile && booking.IsExpanded)
                    {
                        booking.IsExpanded = false;
                    }
                }

                // Attendiamo una frazione di secondo (150ms) per dare tempo a MAUI 
                // di calcolare la nuova altezza della piastra espansa
                await Task.Delay(150);

                // Spostiamo l'elemento in cima alla CollectionView in modo fluido (Animate: true)
                CvBookings.ScrollTo(
                    item: tappedTile, 
                    group: null, 
                    position: ScrollToPosition.Start, 
                    animate: true
                );
            }
        }
    }

    private async void OnCloseClicked(object? sender, EventArgs e)
    {
        Diagnostics.PRINT("[NAVIGAZIONE] Chiusura dello storico e ritorno alla mappa.");
    
                                                // Rimuove la pagina modale
                                                // facendola scivolare verso il basso
        await Navigation.PopModalAsync();
    }

}


// === MODELLO VISUALE PER L'ESPANSIONE DELLE TILES ===
public class BookingHistoryItemVisual : INotifyPropertyChanged
{
    public BookingHistoryItem Item { get; set; }
    
    private bool _isExpanded;
    public bool IsExpanded
    {
        get => _isExpanded;
        set
        {
            _isExpanded = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(ArrowIndicator));
        }
    }

    public string ArrowIndicator => IsExpanded ? "▲" : "▼";

    public ImageSource? QrImageSource
    {
        get
        {
            if (string.IsNullOrWhiteSpace(Item.QrCodeBase64)) return null;
            try
            {
                byte[] imageBytes = Convert.FromBase64String(Item.QrCodeBase64);
                return ImageSource.FromStream(() => new MemoryStream(imageBytes));
            }
            catch
            {
                return null;
            }
        }
    }

    public BookingHistoryItemVisual(BookingHistoryItem item)
    {
        Item = item;
        _isExpanded = false;

        try
        {
            if (DateTime.TryParse($"{item.Date} {item.Time}", out DateTime utcDateTime))
            {
                var utcKindTime = DateTime.SpecifyKind(utcDateTime, DateTimeKind.Utc);
                DateTime localDateTime = utcKindTime.ToLocalTime();

                Item.Date = localDateTime.ToString("yyyy-MM-dd");
                Item.Time = localDateTime.ToString("HH:mm:ss");
            }
        }
        catch (Exception ex)
        {
            Diagnostics.PRINT($"[ERRORE LOCALIZZAZIONE ORA]: {ex.Message}");
        }
    }


    public event PropertyChangedEventHandler? PropertyChanged;
    protected void OnPropertyChanged([CallerMemberName] string propertyName = "") 
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
}

// === MODELLI DATI PER IL PARSING DEL JSON DI DJANGO ===
public class BookingHistoryResult
{
    [JsonPropertyName("status")]
    public string Status { get; set; } = string.Empty;

    [JsonPropertyName("bookings")]
    public List<BookingHistoryItem> Bookings { get; set; } = new();
}

public class BookingHistoryItem
{
    [JsonPropertyName("booking_id")]
    public int BookingId { get; set; }

    [JsonPropertyName("date")]
    public string Date { get; set; } = string.Empty;

    [JsonPropertyName("time")]
    public string Time { get; set; } = string.Empty;

    [JsonPropertyName("license_plate")]
    public string LicensePlate { get; set; } = string.Empty;

    [JsonPropertyName("unlock_code")]
    public string UnlockCode { get; set; } = string.Empty;

    [JsonPropertyName("qr_code_base64")]
    public string QrCodeBase64 { get; set; } = string.Empty;
}
