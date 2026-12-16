// Copyright (c) 2026 Francesco Settembrini

using System;
using System.Collections.Generic;
using System.Text;

namespace RentalsApp;

public class GeoJsonCollection
{
    public string Type { get; set; } = string.Empty;
    public List<GeoJsonFeature> Features { get; set; } = new();
}

public class GeoJsonFeature
{
    public string Type { get; set; } = string.Empty;
    public int Id { get; set; }
    public VehicleProperties Properties { get; set; } = new();
    public VehicleGeometry Geometry { get; set; } = new();
}

public class VehicleProperties
{
    public int Id { get; set; } 

    public string License_Plate { get; set; } = string.Empty;
    public int Seats { get; set; }
    public string Hourly_Rate { get; set; } = string.Empty;
    public string Unlock_Cost { get; set; } = string.Empty;
    public int Doors { get; set; }
    public int Range_Km { get; set; }
    public bool Is_Available { get; set; }
public string? Image_Base64 { get; set; }
}

public class VehicleGeometry
{
    public string Type { get; set; } = string.Empty;
    public List<double> Coordinates { get; set; } = new();
}

