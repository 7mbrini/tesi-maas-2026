// Copyright (c) 2026 Francesco Settembrini

using System;
using System.IO;
using Microsoft.Maui.Storage;

namespace RentalsApp;

public static class CurrentAccount
{
    public static string Username { get; set; } = string.Empty;
    public static string Password { get; set; } = string.Empty;
    public static bool IsValid { get; set; } = false;

    // CENTRALIZZATO: Il percorso del file di sessione vive qui ed è accessibile da tutte le pagine!
    public static string SessionFilePath => Path.Combine(FileSystem.AppDataDirectory, "user_session.txt");

    public static void Clear()
    {
        Username = string.Empty;
        Password = string.Empty;
        IsValid = false;
        
        // Se in futuro vorrai fare il Logout reale, ti basterà fare:
        // if (File.Exists(SessionFilePath)) File.Delete(SessionFilePath);
    }
}
