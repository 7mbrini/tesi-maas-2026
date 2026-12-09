// Copyright (c) 2026 Francesco Settembrini

using System;

namespace RentalsApp;

public enum RentalType
{
    Cars,
    Bikes,
    Scooters,
    GoGreen
}

public class AppPersonality
{
    public RentalType Type { get; set; }
    public string AppTitle { get; set; }
    public string BaseUrl { get; set; }
    public string PrimaryColorHex { get; set; }
    public string LoginTooltip { get; set; }
    public string BlueVehicleIcon { get; set; }
    public string RedVehicleIcon { get; set; }
}

// 1. LA CLASSE GLOBALE DELLE PERSONALITÀ (Configurate a monte)
public static class Personalities
{
    public static readonly AppPersonality Cars = new AppPersonality
    {
        Type = RentalType.Cars,
        AppTitle = "RentalCars",
        PrimaryColorHex = "#E30613",
        LoginTooltip = "Sign in to RentalCars",

        #if DEBUG && WINDOWS
                    BaseUrl = "http://localhost:8510/api/v1",
        #else
                BaseUrl = "https://maas-rentalcars.francescosettembrini.it/api/v1",
        #endif

        //BaseUrl = "https://maas-rentalcars.francescosettembrini.it/api/v1",

        BlueVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='-44 0 600 512' width='36' height='36'>" +
            "<path fill='#002fa7' d='M496 224h-18.3l-28.5-95.1c-8.9-29.6-36.3-50.1-67.2-50.1H129.9" +
            "c-30.9 0-58.3 20.5-67.2 50.1L34.3 224H16c-8.8 0-16 7.2-16 16v88c0 13.3 10.7 24 24 24h16" +
            "v56c0 13.3 10.7 24 24 24h40c13.3 0 24-10.7 24-24v-56h256v56c0 13.3 10.7 24 24 24h40" +
            "c13.3 0 24-10.7 24-24v-56h16c13.3 0 24-10.7 24-24v-88c0-8.8-7.2-16-16-16zm-361.3-113" +
            "c2.2-7.4 9.1-12.5 16.9-12.5h204.8c7.8 0 14.6 5.1 16.9 12.5L398.9 200H113.1l21.6-89z" +
            "M88 288c-13.3 0-24-10.7-24-24s10.7-24 24-24 24 10.7 24 24-10.7 24-24 24zm336 0" +
            "c-13.3 0-24-10.7-24-24s10.7-24 24-24 24 10.7 24 24-10.7 24-24 24zm44-48H44v-16h424v16z'/>" +
            "</svg>",

        RedVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='-44 0 600 512' width='36' height='36'>" +
            "<path fill='#e60000' d='M496 224h-18.3l-28.5-95.1c-8.9-29.6-36.3-50.1-67.2-50.1H129.9" +
            "c-30.9 0-58.3 20.5-67.2 50.1L34.3 224H16c-8.8 0-16 7.2-16 16v88c0 13.3 10.7 24 24 24h16" +
            "v56c0 13.3 10.7 24 24 24h40c13.3 0 24-10.7 24-24v-56h256v56c0 13.3 10.7 24 24 24h40" +
            "c13.3 0 24-10.7 24-24v-56h16c13.3 0 24-10.7 24-24v-88c0-8.8-7.2-16-16-16zm-361.3-113" +
            "c2.2-7.4 9.1-12.5 16.9-12.5h204.8c7.8 0 14.6 5.1 16.9 12.5L398.9 200H113.1l21.6-89z" +
            "M88 288c-13.3 0-24-10.7-24-24s10.7-24 24-24 24 10.7 24 24-10.7 24-24 24zm336 0" +
            "c-13.3 0-24-10.7-24-24s10.7-24 24-24 24 10.7 24 24-10.7 24-24 24zm44-48H44v-16h424v16z'/>" +
            "</svg>"
    };

    public static readonly AppPersonality Bikes = new AppPersonality
    {
        Type = RentalType.Bikes,
        AppTitle = "RentalBikes",
        PrimaryColorHex = "#009640",
        LoginTooltip = "Sign in to RentalBikes",
        
        #if DEBUG && WINDOWS
            BaseUrl = "http://localhost:8520/api/v1",
        #else
            BaseUrl = "https://maas-rentalbikes.francescosettembrini.it/api/v1",
        #endif

        BlueVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 640 512' width='36' height='36'>" +
            "<path fill='#002fa7' d='M624 448H16c-8.84 0-16 7.16-16 16v32c0 8.84 7.16 16 16 16h608" +
            "c8.84 0 16-7.16 16-16v-32c0-8.84-7.16-16-16-16zM208 304c0-35.3 28.7-64 64-64s64 28.7" +
            "64 64-28.7 64-64 64-64-28.7-64-64zm-48 0c0-61.9 50.1-112 112-112s112 50.1 112 112" +
            "-50.1 112-112 112-112-50.1-112-112zm368 0c0-35.3 28.7-64 64-64s64 28.7 64 64-28.7 64" +
            "-64 64-64-28.7-64-64zm-48 0c0-61.9 50.1-112 112-112s112 50.1 112 112-50.1 112-112 112" +
            "-112-50.1-112-112z'/>" +
            "</svg>",

        RedVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 640 512' width='36' height='36'>" +
            "<path fill='#e60000' d='M624 448H16c-8.84 0-16 7.16-16 16v32c0 8.84 7.16 16 16 16h608" +
            "c8.84 0 16-7.16 16-16v-32c0-8.84-7.16-16-16-16zM208 304c0-35.3 28.7-64 64-64s64 28.7" +
            "64 64-28.7 64-64 64-64-28.7-64-64zm-48 0c0-61.9 50.1-112 112-112s112 50.1 112 112" +
            "-50.1 112-112 112-112-50.1-112-112zm368 0c0-35.3 28.7-64 64-64s64 28.7 64 64-28.7 64" +
            "-64 64-64-28.7-64-64zm-48 0c0-61.9 50.1-112 112-112s112 50.1 112 112-50.1 112-112 112" +
            "-112-50.1-112-112z'/>" +
            "</svg>"
    };

    public static readonly AppPersonality Scooters = new AppPersonality
    {
        Type = RentalType.Scooters,
        AppTitle = "RentalScooters",
        PrimaryColorHex = "#0087B3",
        LoginTooltip = "Sign in to RentalScooters",
        
        #if DEBUG && WINDOWS
            BaseUrl = "http://localhost:8530/api/v1",
        #else
            BaseUrl = "https://maas-rentalscooters.francescosettembrini.it/api/v1",
        #endif

        BlueVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 512 512' width='36' height='36'>" +
            "<path fill='#002fa7' d='M496 384H16c-8.8 0-16 7.2-16 16v48c0 8.8 7.2 16 16 16h480" +
            "c8.8 0 16-7.2 16-16v-48c0-8.8-7.2-16-16-16zM112 224c0-26.5-21.5-48-48-48s-48 21.5" +
            "-48 48 21.5 48 48 48 48-21.5 48-48zm288 0c0-26.5-21.5-48-48-48s-48 21.5-48 48" +
            "21.5 48 48 48 48-21.5 48-48z'/>" +
            "</svg>",

        RedVehicleIcon = 
            "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 512 512' width='36' height='36'>" +
            "<path fill='#e60000' d='M496 384H16c-8.8 0-16 7.2-16 16v48c0 8.8 7.2 16 16 16h480" +
            "c8.8 0 16-7.2 16-16v-48c0-8.8-7.2-16-16-16zM112 224c0-26.5-21.5-48-48-48s-48 21.5" +
            "-48 48 21.5 48 48 48 48-21.5 48-48zm288 0c0-26.5-21.5-48-48-48s-48 21.5-48 48" +
            "21.5 48 48 48 48-21.5 48-48z'/>" +
            "</svg>"
    };

    public static readonly AppPersonality GoGreen = new AppPersonality
    {
        Type = RentalType.GoGreen,
        AppTitle = "GoGreen",
        PrimaryColorHex = "#87D300",
        LoginTooltip = "Sign in to GoGreen",
        
        #if DEBUG && WINDOWS
            BaseUrl = "http://localhost:8540/api/v1",
        #else
            BaseUrl = "https://maas-gogreen.francescosettembrini.it/api/v1",
        #endif

        BlueVehicleIcon = "", 
        RedVehicleIcon = ""
    };
}

// 2. IL CONTENITORE DELLE COSTANTI GLOBALI ED INFRASTRUTTURA
public static class CommDefs
{
    // ==============================================================================
    // L'UNICO SELETTORE A VISTA DA MODIFICARE PER CAMBIARE LA SALSA DELL'APP
    // ==============================================================================
    public static readonly AppPersonality Current = Personalities.Cars;
    // public static readonly AppPersonality Current = Personalities.Bikes;
    // public static readonly AppPersonality Current = Personalities.Scooters;
    // public static readonly AppPersonality Current = Personalities.GoGreen;
    // ==============================================================================

    // ==============================================================================
    // ALIAS POLIMORFICI AD ALTA COMPATIBILITÀ (EVITANO DI MODIFICARE IL VECCHIO CODICE)
    // ==============================================================================
    public static readonly string BaseUrl         = Current.BaseUrl;
    public static readonly string AppTitle        = Current.AppTitle;
    public static readonly string LoginTooltip    = Current.LoginTooltip;
    public static readonly string BlueVehicleIcon = Current.BlueVehicleIcon;
    public static readonly string RedVehicleIcon  = Current.RedVehicleIcon;
    // ==============================================================================

    // Il blinker lampeggiante rimane agnostico e verde standard per tutti
    public const string BlinkerIcon =
        "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100' width='80' height='80'>" +
        "<circle cx='50' cy='50' r='40' fill='#00ff00' fill-opacity='0.3' stroke='#00ff00' stroke-width='2' stroke-opacity='0.8'/>" +
        "<circle cx='50' cy='50' r='15' fill='#00ff00' fill-opacity='0.7'/>" +
        "</svg>";

    // Costanti geometriche cartografiche immutabili di Mapsui
    public const double StartZoom = 5.0;
    public const double SelRadiusPixels = 25.0;
    public const int LabelSize = 15;
    public const double DefLat = 41.1171, DefLon = 16.8718; // Bari Centro
    public const double BlinkingBorder = 500.0;
    public const int MinRentalDuration = 5;
}
