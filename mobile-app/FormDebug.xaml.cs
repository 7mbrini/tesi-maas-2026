// Copyright (c) 2026 Francesco Settembrini

using System;
using System.Diagnostics;
using Microsoft.Maui.ApplicationModel;
using Microsoft.Maui.Controls;
using Microsoft.Maui.Graphics;

namespace RentalsApp;

public partial class FormDebug : ContentPage
{
    public static FormDebug? Instance { get; private set; }
    
    // 1. Sostituita la Label con un Editor avanzato per abilitare la selezione del testo
    internal readonly Editor TerminalEditor;
    internal readonly ScrollView _scrollView;

    public FormDebug()
    {
        Title = "Console di Diagnostica (DEBUG MODE)";
        BackgroundColor = Color.FromArgb("#1E1E1E");

        // 2. Configurazione dell'Editor interattivo (IsReadOnly permette il mouse/selezione)
        // Configurazione dell'Editor interattivo
        TerminalEditor = new Editor
        {
            FontFamily = "Consolas",
            FontSize = 12,
            TextColor = Color.FromArgb("#00FF00"),
            BackgroundColor = Color.FromArgb("#1E1E1E"),
            IsReadOnly = true, 
            AutoSize = EditorAutoSizeOption.TextChanges // <-- Sostituisci con EditorAutoSizeOption
        };

        // =====================================================================
        // MENU CONTESTUALE (TASTO DESTRO DEL MOUSE) 🖱️
        // =====================================================================
        var contextMenu = new MenuFlyout();

        var copyMenu = new MenuFlyoutItem { Text = "Copy" };
        copyMenu.Clicked += OnCopySelectedClicked;

        var copyAllMenu = new MenuFlyoutItem { Text = "Copy All" };
        copyAllMenu.Clicked += OnCopyAllClicked;

        contextMenu.Add(copyMenu);
        contextMenu.Add(copyAllMenu);

        // Agganciamo la tendina del tasto destro all'Editor
        FlyoutBase.SetContextFlyout(TerminalEditor, contextMenu);
        // =====================================================================

        _scrollView = new ScrollView 
        { 
            Content = TerminalEditor,
            VerticalScrollBarVisibility = ScrollBarVisibility.Always
        };

        var clearButton = new Button
        {
            Text = "Clear Logs",
            Margin = new Thickness(0, 10, 0, 0),
            BackgroundColor = Color.FromArgb("#333333"),
            TextColor = Colors.White
        };
        clearButton.Clicked += OnClearClicked;

        var grid = new Grid
        {
            Margin = new Thickness(20),
            RowDefinitions = new RowDefinitionCollection
            {
                new RowDefinition { Height = GridLength.Star },
                new RowDefinition { Height = GridLength.Auto }
            }
        };

        grid.Add(_scrollView, 0, 0);
        grid.Add(clearButton, 0, 1);

        Content = grid;
        Instance = this;
    }

    // EVENTO TASTO DX: Copia solo la porzione evidenziata dall'utente
    private async void OnCopySelectedClicked(object? sender, EventArgs e)
    {
#if WINDOWS
        // Estraiamo il testo attualmente evidenziato dalla TextBox nativa di Windows
        var platformEditor = TerminalEditor.Handler?.PlatformView as Microsoft.UI.Xaml.Controls.TextBox;
        if (platformEditor != null && !string.IsNullOrEmpty(platformEditor.SelectedText))
        {
            await Clipboard.Default.SetTextAsync(platformEditor.SelectedText);
        }
#endif
    }

    // EVENTO TASTO DX: Copia tutto il contenuto del log negli appunti
    private async void OnCopyAllClicked(object? sender, EventArgs e)
    {
        if (!string.IsNullOrEmpty(TerminalEditor.Text))
        {
            await Clipboard.Default.SetTextAsync(TerminalEditor.Text);
        }
    }

    // Svuota interamente il testo dell'Editor
    private void OnClearClicked(object? sender, EventArgs e)
    {
        TerminalEditor.Text = string.Empty;
    }
}

//public static class Diagnostics
//{
//    [Conditional("DEBUG")]
//    public static void PRINT(string message, Color? logColor = null)
//    {
//        if (FormDebug.Instance != null)
//        {
//            MainThread.BeginInvokeOnMainThread(() =>
//            {
//                // Uniamo il testo direttamente nella proprietà Text dell'Editor
//                string rigaLog = $"[{DateTime.Now:HH:mm:ss}] {message}{Environment.NewLine}";
//                FormDebug.Instance.TerminalEditor.Text += rigaLog;

//                FormDebug.Instance.Dispatcher.Dispatch(async () =>
//                {
//                    await FormDebug.Instance._scrollView.ScrollToAsync(FormDebug.Instance.TerminalEditor, ScrollToPosition.End, true);
//                });
//            });
//        }
//    }
//}

public static class Diagnostics
{
    [Conditional("DEBUG")]
    public static void PRINT(string message, Color? logColor = null)
    {
        // Stampa nativa standard nell'IDE (Sicura sia su Windows che su Android)
        System.Diagnostics.Debug.WriteLine($"[{DateTime.Now:HH:mm:ss}] {message}");

#if WINDOWS
        // Questo blocco viene compilato ed eseguito ESCLUSIVAMENTE su Windows
        if (FormDebug.Instance != null)
        {
            MainThread.BeginInvokeOnMainThread(() =>
            {
                string rigaLog = $"[{DateTime.Now:HH:mm:ss}] {message}{Environment.NewLine}";
                FormDebug.Instance.TerminalEditor.Text += rigaLog;

                FormDebug.Instance.Dispatcher.Dispatch(async () =>
                {
                    await FormDebug.Instance._scrollView.ScrollToAsync(FormDebug.Instance.TerminalEditor, ScrollToPosition.End, true);
                });
            });
        }
#endif
    }
}

