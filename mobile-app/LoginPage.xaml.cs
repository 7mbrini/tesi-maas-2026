// Copyright (c) 2026 Francesco Settembrini

using System;
using System.IO;
using System.Net.Http;
using System.Net.Http.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Microsoft.Maui.Controls;

using static RentalsApp.Diagnostics; 

namespace RentalsApp;

public partial class LoginPage : ContentPage
{
    private readonly HttpClient _httpClient;
    //private const string ApiUrl = "http://localhost:8510/api/v1/api_user_login/";
    private static readonly string SessionFilePath = Path.Combine(FileSystem.AppDataDirectory, "user_session.txt");

    public LoginPage()
    {
        InitializeComponent();
        _httpClient = new HttpClient();
    }

    // === INTERCETTAZIONE OCCHIOLINO: MOSTRA / NASCONDE LA PASSWORD ===
    private void OnTogglePasswordClicked(object? sender, EventArgs e)
    {
        // Inverte lo stato logico della casella
        EntPassword.IsPassword = !EntPassword.IsPassword;

        // Cambiamo l'estetica dell'occhiolino per dare feedback visivo
        // Se è ancora una password mostra l'occhio aperto, altrimenti mostra un occhio sbarrato/semplice
        BtnTogglePassword.Text = EntPassword.IsPassword ? "👁" : "🔒";
    }

    private async void OnLoginSubmitClicked(object? sender, EventArgs e)
    {
        string username = EntUsername.Text?.Trim() ?? string.Empty;
        string password = EntPassword.Text ?? string.Empty;

        if (string.IsNullOrWhiteSpace(username) || string.IsNullOrWhiteSpace(password))
        {
            await DisplayAlertAsync("Validation Error", "Please fill in all fields.", "OK");
            return;
        }

                try
        {
            // === COMPOSIZIONE STRUTTURATA E MINUSCOLA PER DJANGO ===
            // Forziamo le chiavi in minuscolo esattamente come le vuole il server Python
            var stringContent = new StringContent(
                $"{{\"username\":\"{username}\",\"password\":\"{password}\"}}", 
                System.Text.Encoding.UTF8, 
                "application/json"
            );
            
            Diagnostics.PRINT($"[LOGIN] Invio credenziali minuscole a Django per verifica utente: {username}");
            
            // Usiamo PostAsync inviando il contenuto testuale blindato
            string ApiUrl = $"{CommDefs.BaseUrl}/user/login/";

            var response = await _httpClient.PostAsync(ApiUrl, stringContent);

            if (response.IsSuccessStatusCode)
            {
                var result = await response.Content.ReadFromJsonAsync<LoginResponse>();

                if (result != null && result.Status == "success")
                {
                    // === FINEZZA DI SICUREZZA: CROSS-CHECK DELLO USERNAME ===
                    if (!string.Equals(username, result.Username, StringComparison.OrdinalIgnoreCase))
                    {
                        Diagnostics.PRINT($"[ALLERTA SICUREZZA] Disallineamento: inserito '{username}', ricevuto '{result.Username}'!");
                        await DisplayAlertAsync("Security Error", "Session mismatch detected. Please retry.", "OK");
                        return;
                    }

                    Diagnostics.PRINT($"[LOGIN SUCCESSO] Django e client concordano sull'utente: {result.Username}");

                    // Popoliamo la centrale unica dei dati in memoria
                    CurrentAccount.Username = result.Username;
                    CurrentAccount.Password = password; 
                    CurrentAccount.IsValid = true;

                    // Scrittura nel percorso centralizzato locale per l'autologin
                    string sessionData = $"{CurrentAccount.Username}\n{CurrentAccount.Password}";
                    await File.WriteAllTextAsync(CurrentAccount.SessionFilePath, sessionData);

                    await DisplayAlertAsync("Welcome", $"Login successful! Welcome, {CurrentAccount.Username}.", "Let's Go");
                    
                    // Chiudiamo la form modale del login e torniamo alla mappa
                    await Navigation.PopModalAsync();
                }
                else
                {
                    await DisplayAlertAsync("Access Denied", "Invalid username or password.", "OK");
                }
            }
            else
            {
                // Leggiamo il messaggio di errore di Django per capire cosa non gli piace
                string errorContent = await response.Content.ReadAsStringAsync();
                Diagnostics.PRINT($"[ERRORE SERVER DJANGO]: Code {response.StatusCode} - {errorContent}");
                await DisplayAlertAsync("Access Denied", "User check failed on Django side.", "OK");
            }
        }

        catch (Exception ex)
        {
            Diagnostics.PRINT($"[ERRORE CRITICO LOGIN C#]: {ex.Message}");
            await DisplayAlertAsync("Connection Error", "Unable to reach the authentication server.", "OK");
        }
    }

    private async void OnCancelClicked(object? sender, EventArgs e)
    {
        await Navigation.PopModalAsync();
    }

    private async void OnRegisterNavigationClicked(object sender, EventArgs e)
    {
        // Apre la RegisterPage in modalità modale sopra la LoginPage
        await Navigation.PushModalAsync(new RegisterPage());
    }
}

public class LoginResponse
{
    [JsonPropertyName("status")]
    public string Status { get; set; } = string.Empty;

    [JsonPropertyName("username")]
    public string Username { get; set; } = string.Empty;
}
