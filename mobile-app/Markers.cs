// Copyright (c) 2026 Francesco Settembrini

using Mapsui;
using Mapsui.Layers;
using Mapsui.Projections;
using Mapsui.Styles;
using Microsoft.Maui.Controls;
using System;
using System.Linq;
using System.Diagnostics;

namespace RentalsApp;

public class MapMarker
{
    protected readonly WritableLayer m_MapLayer;
    protected bool m_IsEnabled = false;
    protected PointFeature? m_Feature;

    public PointFeature Feature => m_Feature ??= new PointFeature(new MPoint(0, 0));
    public bool IsEnabled => m_IsEnabled;

    public MapMarker(WritableLayer mapLayer)
    {
        m_MapLayer = mapLayer;
    }

    public MPoint GetPos()
    {
        return Feature.Point;
    }

    public virtual void Enable(bool status)
    {
        m_IsEnabled = status;
        m_MapLayer.Enabled = m_IsEnabled;
        Redraw();
    }

    public virtual void SetSize(double newSize)
    {
        foreach (var style in Feature.Styles.OfType<Mapsui.Styles.ImageStyle>())
        {
            style.SymbolScale = newSize;
        }
        m_MapLayer.DataHasChanged();
    }

    public virtual void SetPos(double lat, double lon)
    {
        var (x, y) = SphericalMercator.FromLonLat(lon, lat);

        if (m_Feature == null)
        {
            var userFeature = new PointFeature(new MPoint(x, y));
            var defaultPinStyle = Mapsui.Styles.ImageStyles.CreatePinStyle(Mapsui.Styles.Color.Green, null, 1.0);

            if (defaultPinStyle != null)
            {
                userFeature.Styles.Add(defaultPinStyle);
            }

            m_MapLayer.Add(userFeature);
            m_Feature = userFeature;
            Redraw();
            return;
        }

        Debug.Assert(m_Feature != null, "m_Feature cannot be null in SetPos");

        m_Feature.Point.X = x;
        m_Feature.Point.Y = y;
        
        m_Feature.Modified();
        Redraw();
    }

    public virtual void Redraw()
    {
        m_MapLayer.DataHasChanged();
    }
}

public class BlinkerMarker : MapMarker
{
    private readonly IDispatcherTimer m_AnimationTimer;
    private double m_GlyphScale = 1.0;
    private bool m_GlyphGrowing = true;

    public const string m_RadarSvgIcon =
        "svg-content://<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100' width='80' height='80'>" +
        "<circle cx='50' cy='50' r='48' fill='#006600' fill-opacity='0.8' stroke='none'/>" +
        "<circle cx='50' cy='50' r='40' fill='#00ff00' fill-opacity='0.3' stroke='#00ff00' stroke-width='2' stroke-opacity='0.8'/>" +
        "<circle cx='50' cy='50' r='15' fill='#00ff00' fill-opacity='0.7'/>" +
        "</svg>";

    public BlinkerMarker(WritableLayer mapLayer) : base(mapLayer)
    {
        m_AnimationTimer = Application.Current!.Dispatcher.CreateTimer();
        m_AnimationTimer.Interval = TimeSpan.FromMilliseconds(50);
        m_AnimationTimer.Tick += (s, e) => ProcessAnimationTick();
    }

    public override void Enable(bool status)
    {
        m_IsEnabled = status;
        m_MapLayer.Enabled = m_IsEnabled;

        if (status)
        {
            m_AnimationTimer.Start();
        }
        else
        {
            m_AnimationTimer.Stop();
        }
        Redraw();
    }

    public override void SetPos(double lat, double lon)
    {
        var (x, y) = SphericalMercator.FromLonLat(lon, lat);

        if (m_Feature == null)
        {
            var radarFeature = new PointFeature(new MPoint(x, y));
            var svgStyle = new Mapsui.Styles.ImageStyle
            {
                Image = new Mapsui.Styles.Image { Source = m_RadarSvgIcon },
                SymbolScale = 1.0,
                Opacity = 1.0f,
                Offset = new Mapsui.Styles.Offset(0, 0)
            };

            radarFeature.Styles.Add(svgStyle);
            m_MapLayer.Add(radarFeature);
            m_Feature = radarFeature;
            Redraw();
            return;
        }

        Debug.Assert(m_Feature != null, "m_Feature cannot be null in SetPos");

        m_Feature.Point.X = x;
        m_Feature.Point.Y = y;
        
        m_Feature.Modified();
        Redraw();
    }

    private void ProcessAnimationTick()
    {
        MainThread.BeginInvokeOnMainThread(() =>
        {
            if (!m_IsEnabled) return;

            var features = m_MapLayer.GetFeatures().ToList();
            if (features.Count == 0) return;

            if (m_GlyphGrowing)
            {
                m_GlyphScale += 0.05;
                if (m_GlyphScale >= 1.4) m_GlyphGrowing = false;
            }
            else
            {
                m_GlyphScale -= 0.05;
                if (m_GlyphScale <= 0.6) m_GlyphGrowing = true;
            }

            UpdateMarkerVisuals(m_GlyphScale);
        });
    }

    private void UpdateMarkerVisuals(double scale)
    {
        if (m_Feature?.Styles.FirstOrDefault() is Mapsui.Styles.ImageStyle svgStyle)
        {
            svgStyle.SymbolScale = scale;

            float opacity = (float)((1.4 - scale) / (1.4 - 0.6));
            svgStyle.Opacity = Math.Clamp(opacity, 0.1f, 1.0f);

            m_Feature.Modified();
            Redraw();
        }
    }
}
