// Copyright (c) 2026 Francesco Settembrini

using System;
using Microsoft.Maui.Controls;

using static RentalsApp.Diagnostics; 

namespace RentalsApp;

public partial class RegisterPage : ContentPage
{
    public RegisterPage()
    {
        InitializeComponent();
    }

   // === FORZATURA VISIVA MINUSCOLO IN TEMPO REALE (A PROVA DI .NET 10) ===
    private void OnTextChangedToLower(object? sender, TextChangedEventArgs e)
    {
        if (sender is Entry entry && !string.IsNullOrEmpty(e.NewTextValue))
        {
            // Se l'utente digita una maiuscola, la convertiamo al volo in RAM
            string lowerText = e.NewTextValue.ToLowerInvariant();
            
            if (e.NewTextValue != lowerText)
            {
                entry.Text = lowerText; // Questo attiva il feedback visivo immediato sullo schermo!
            }
        }
    }

    // Mostra/ Nasconde la password digitata
    private void OnToggleNewPasswordClicked(object? sender, EventArgs e)
    {
        EntNewPassword.IsPassword = !EntNewPassword.IsPassword;
        BtnToggleNewPassword.Text = EntNewPassword.IsPassword ? "👁" : "🔒";
    }

    // Toggle chiaro/hide mode per il campo di conferma dela password
    private void OnToggleConfirmPasswordClicked(object? sender, EventArgs e)
    {
        EntConfirmPassword.IsPassword = !EntConfirmPassword.IsPassword;
        BtnToggleConfirmPassword.Text = EntConfirmPassword.IsPassword ? "👁" : "🔒";
    }

    private async void OnBackClicked(object sender, EventArgs e)
    {
        await Navigation.PopModalAsync();
    }

    async private void OnRegisterSubmitClicked(object sender, EventArgs e)
    {
        // Recupero e validazione dell'input 
        string username = EntNewUsername.Text?.Trim() ?? "";
        string email = EntNewEmail.Text?.Trim() ?? "";
        string password = EntNewPassword.Text ?? "";
        string confirm = EntConfirmPassword.Text ?? "";

        PRINT($"[OnRegisterSubmitClicked] User: {username} | Email: {email} | Pass: {password} | Confirm: {confirm}");

        if (string.IsNullOrWhiteSpace(username) || string.IsNullOrWhiteSpace(email) || string.IsNullOrWhiteSpace(password))
        {
            await DisplayAlert("Missing Data", "Please fill in all mandatory fields before registering.", "OK");
            return; // per l'async
        }

                                            // valdazione della mail
        if (!email.Contains("@") || !email.Contains("."))
        {
            PRINT("[OnRegisterSubmitClicked] Errore: Formato Email non valido!");
            await DisplayAlert("Invalid Email", "Please enter a valid email address.", "OK");
            return;
        }

                                            // validazione della password
        if (password != confirm)
        {
            PRINT("[OnRegisterSubmitClicked] Errore: Le password non corrispondono!");
            await DisplayAlert("Password Mismatch", "The password and confirmation password do not match. Please verify and retype.", "OK");
            return;
        }

        PRINT("[OnRegisterSubmitClicked] Validazione locale superata.");
        
                                                // Dati  validati, accesso al Backend Django
        BtnRegisterSubmit.IsEnabled = false;
        
        bool success = await InvokeRegisterApiAsync(username, email, password);
        
        BtnRegisterSubmit.IsEnabled = true;

        if (success)
        {
            await DisplayAlert("Success", "Account created successfully! You can now log in.", "OK");

                                            // Chiude la RegisterPage e torna alla LoginPage
            await Navigation.PopModalAsync(); 
        }
    }

    private async Task<bool> InvokeRegisterApiAsync(string username, string email, string password)
    {
        string url = $"{CommDefs.BaseUrl}/user/register/"; 

        try
        {
            using var client = new HttpClient();
            client.Timeout = TimeSpan.FromSeconds(10); // timeout per maggior sicurezza

                                            // Payload in formato JSON
            var registerPayload = new
            {
                username = username,
                email = email,
                password = password
            };

            string jsonString = System.Text.Json.JsonSerializer.Serialize(registerPayload);
            var content = new StringContent(jsonString, System.Text.Encoding.UTF8, "application/json");

            PRINT($"[API REGISTER] Invio POST a {url}...");
            var response = await client.PostAsync(url, content);

            if (response.IsSuccessStatusCode)
            {
                PRINT("[API REGISTER] Account creato con successo sul backend Django!");
                return true;
            }
            else
            {
                string errorResponse = await response.Content.ReadAsStringAsync();
                PRINT($"[API REGISTER ERRORE SERVER]: Stato {response.StatusCode} - {errorResponse}");
                
                await DisplayAlert("Registration Failed", $"Server message: {response.StatusCode}", "OK");
                return false;
            }
        }
        catch (Exception ex)
        {
            PRINT($"[API REGISTER ERRORE ECCEZIONE]: {ex.Message}");
            await DisplayAlert("Network Error", $"Unable to contact the registration server. Please try again later.", "OK");
            return false;
        }
    }
}
