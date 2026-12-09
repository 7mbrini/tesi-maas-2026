// Copyright (c) 2026 Francesco Settembrini

using Microsoft.Extensions.Logging;
using SkiaSharp.Views.Maui.Controls.Hosting; // <-- Sblocca il rendering hardware della mappa su Windows

namespace RentalsApp
{
	public static class MauiProgram
	{
		public static MauiApp CreateMauiApp()
		{
			var builder = MauiApp.CreateBuilder();
			builder
				.UseMauiApp<App>()
				// Inizializza i contesti grafici nativi per visualizzare la mappa
				.UseSkiaSharp() 
				.ConfigureFonts(fonts =>
				{
					fonts.AddFont("OpenSans-Regular.ttf", "OpenSansRegular");
					fonts.AddFont("OpenSans-Semibold.ttf", "OpenSansSemibold");
				});

#if DEBUG
			builder.Logging.AddDebug();
#endif

			return builder.Build();
		}
	}
}
