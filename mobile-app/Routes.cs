// Copyright (c) 2026 Francesco Settembrini

namespace RentalsApp;

public class RouteCoordinate
{
    public double Lat { get; set; }
    public double Lon { get; set; }
}

public class RouteResponse
{
    public List<RouteCoordinate> Coordinates { get; set; } = new();
    public string Voice_Instructions { get; set; } = string.Empty;
    public double Distance_Meters { get; set; }
}

public class Route
{
    public List<RouteCoordinate> Coordinates { get; set; } = new();
    public string VoiceInstructions { get; set; } = string.Empty;
    public double DistanceMeters { get; set; }

    // Helper per formattare la distanza in metri o chilometri
    public string GetFormattedDistance()
    {
        if (DistanceMeters < 1000)
            return $"{Math.Round(DistanceMeters)} m";
        
        return $"{Math.Round(DistanceMeters / 1000, 1)} km";
    }
}
