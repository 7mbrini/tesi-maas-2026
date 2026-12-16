// Copyright (c) 2026 Francesco Settembrini

using Microsoft.Maui.Media;
using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace RentalsApp;

public class TtsService
{
    public static TtsService Instance { get; } = new();

    private CancellationTokenSource? m_CancelTokenSource;
    private bool m_IsSpeaking = false;

    // EVENTO TESI: Questo evento notifica alla UI quando la riproduzione è realmente conclusa
    public event Action? OnSpeechFinished;

    public bool IsSpeaking 
    { 
        get => m_IsSpeaking; 
        private set => m_IsSpeaking = value; 
    }

    private TtsService() { }

    public void ResetSpeech()
    {
        try
        {
            if (m_CancelTokenSource != null && !m_CancelTokenSource.IsCancellationRequested)
            {
                m_CancelTokenSource.Cancel();
                m_CancelTokenSource.Dispose();
                m_CancelTokenSource = null;
                System.Diagnostics.Debug.WriteLine("[TTS SERVICE] Playback forced to stop.");
            }
        }
        catch (Exception ex)
        {
            System.Diagnostics.Debug.WriteLine($"[TTS SERVICE] Error during Cancel: {ex.Message}");
        }
        finally
        {
            IsSpeaking = false;
        }
    }

    public async Task SpeakAsync(string text)
    {
        if (string.IsNullOrWhiteSpace(text)) return;

        if (IsSpeaking)
        {
            ResetSpeech();
            return;
        }

        try
        {
            m_CancelTokenSource = new CancellationTokenSource();
            IsSpeaking = true;

        //    var locales = await TextToSpeech.Default.GetLocalesAsync();
        //    string[] femaleNames = { "Zira", "Hazel", "Susan", "Google", "Samantha", "Victoria" };

        //    var englishLocale = locales.FirstOrDefault(l => 
        //        l.Language.StartsWith("en", StringComparison.OrdinalIgnoreCase) && 
        //        (femaleNames.Any(name => l.Name.Contains(name, StringComparison.OrdinalIgnoreCase)) || 
        //         l.Name.Contains("female", StringComparison.OrdinalIgnoreCase)));

        //    if (englishLocale == null)
        //    {
        //        englishLocale = locales.FirstOrDefault(l => l.Language.StartsWith("en", StringComparison.OrdinalIgnoreCase));
        //    }

        //    var speechOptions = new SpeechOptions { Pitch = 1.0f, Volume = 1.0f, Locale = englishLocale };

        //    string vocalText = System.Text.RegularExpressions.Regex.Replace(text, @"(?i)\b(then)\b", "... then");

        //    // Attende la fine della riproduzione totale del testo nativo
        //    await TextToSpeech.Default.SpeakAsync(vocalText, speechOptions, cancelToken: m_CancelTokenSource.Token);
        //

            var locales = await TextToSpeech.Default.GetLocalesAsync();

            // Nomi tipici delle voci femminili italiane su Windows (Elsa), Android (Google/it-it) e iOS (Alice/Federica)
            string[] femaleNames = { "Elsa", "Alice", "Federica", "Paola", "Google", "Silvia", "Carla" };

            var italianLocale = locales.FirstOrDefault(l => 
                l.Language.StartsWith("it", StringComparison.OrdinalIgnoreCase) && 
                (femaleNames.Any(name => l.Name.Contains(name, StringComparison.OrdinalIgnoreCase)) || 
                l.Name.Contains("female", StringComparison.OrdinalIgnoreCase)));

            if (italianLocale == null)
            {
                italianLocale = locales.FirstOrDefault(l => 
                    l.Language.StartsWith("it", StringComparison.OrdinalIgnoreCase));
            }

            var speechOptions = new SpeechOptions 
            { 
                Pitch = 1.0f, 
                Volume = 1.0f, 
                Locale = italianLocale 
            };

            // Aggiunge una naturale pausa prosodica prima dei connettivi di navigazione in italiano
            string vocalText = System.Text.RegularExpressions.Regex.Replace(
                text, 
                @"(?i)\b(poi|quindi|infine)\b", 
                "... $1"
            );

            // Attende la fine della riproduzione totale del testo nativo
            await TextToSpeech.Default.SpeakAsync(vocalText, speechOptions, cancelToken: m_CancelTokenSource.Token);
        
        }
        catch (TaskCanceledException)
        {
            System.Diagnostics.Debug.WriteLine("[TTS SERVICE] Task was cancelled smoothly.");
        }
        catch (Exception ex)
        {
            System.Diagnostics.Debug.WriteLine($"[TTS SERVICE] Error: {ex.Message}");
        }
        finally
        {
            IsSpeaking = false;
            // SCATTO AUTOMATICO: Sveglia la MainPage sul thread principale quando ha finito!
            MainThread.BeginInvokeOnMainThread(() =>
            {
                OnSpeechFinished?.Invoke();
            });
        }
    }
}
