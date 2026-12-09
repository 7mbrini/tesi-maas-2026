// Copyright (c) 2026 Francesco Settembrini

using Mapsui;
using Mapsui.Tiling;
using Mapsui.UI.Maui;
using Mapsui.Layers;
using Mapsui.Styles;
using Mapsui.Widgets; 
using Mapsui.Nts;
using Mapsui.Projections;
using Mapsui.Manipulations;
using Mapsui.Widgets.InfoWidgets; 
using NetTopologySuite.Geometries;
using MauiLocation = Microsoft.Maui.Devices.Sensors.Location;
using MauiPoint = Microsoft.Maui.Graphics.Point;
using static RentalsApp.Diagnostics; 

namespace RentalsApp;

public partial class MainPage : ContentPage
{
    private Window? m_DebugWindow;
    private MapControl? m_MapControl;
    private int m_MaxRadiusMeters = 500;
    private bool m_bIsCheckingLogin = false;
    private VehicleProperties? m_SelVehicle;
    private MapMarker? UserMarker;
    public BlinkerMarker? BlinkerMarker {get; private set;}
    private IDispatcherTimer? m_GpsTrackingTimer;
    private Route? m_CurrentActiveRoute;
    private CancellationTokenSource? m_TtsCancelTokenSource;
    private ImageStyle? m_RedCarStyle;
    private ImageStyle? m_BlueCarStyle;
    private VectorStyle? m_RouteStyle;


    private readonly SemaphoreSlim m_NetworkSemaphore = new(1, 1);
    private readonly WritableLayer m_UserLayer = new() { Name = "UserLayer", Style = null };
    private readonly WritableLayer m_CarsLayer = new() { Name = "CarsLayer", Style = null };
    private readonly WritableLayer m_RouteLayer = new() { Name = "RouteLayer", Style = null };
    private readonly WritableLayer m_BlinkerLayer = new()
    {
        Name = "BlinkerLayer",
        Style = new ImageStyle
        {
            Image = new Mapsui.Styles.Image { Source = CommDefs.BlinkerIcon },
            SymbolScale = 1.0,
            Offset = new Offset(0, 0)
        }
    };

    public MainPage()
    {
        InitializeComponent();

        this.Title = CommDefs.AppTitle;

        this.Loaded += OnPageLoaded;

        // Evento di fine lettura per aggiornare il testo del pulsante
        TtsService.Instance.OnSpeechFinished += StopSpeech;
    }

    private void InitializeMapStyles()
    {
        m_BlueCarStyle = new ImageStyle 
        { 
            Image = new Mapsui.Styles.Image { Source = CommDefs.BlueVehicleIcon },
            SymbolScale = 1.0
        };
        m_RedCarStyle = new ImageStyle 
        { 
            Image = new Mapsui.Styles.Image { Source = CommDefs.RedVehicleIcon },
            SymbolScale = 1.0
        };

        m_RouteStyle = new VectorStyle
        {
            Line = new Pen
            {
                Color = Mapsui.Styles.Color.FromArgb(255, 0, 102, 204),
                Width = 6,
                PenStyle = PenStyle.Solid,
                PenStrokeCap = PenStrokeCap.Round
            }
        };

        if (m_RouteLayer != null)
        {
            m_RouteLayer.Style = m_RouteStyle;
        }
    }

    private void InitializeGpsTimer()
    {
        m_GpsTrackingTimer = Dispatcher.CreateTimer();
        m_GpsTrackingTimer.Interval = TimeSpan.FromSeconds(5);
        m_GpsTrackingTimer.Tick += OnGpsTrackingTick;
        m_GpsTrackingTimer.Start();
    }
    private async Task CheckForPrerequisitesAsync()
    {
        try
        {
            PermissionStatus status = await Permissions.CheckStatusAsync<Permissions.LocationWhenInUse>();
            if (status != PermissionStatus.Granted)
            {
                status = await Permissions.RequestAsync<Permissions.LocationWhenInUse>();
            }
            if (status != PermissionStatus.Granted)
            {
                await DisplayAlertAsync("Permissions Missing", "The application does not have authorization to access your location.", "Close App");
                Application.Current?.Quit();
                return;
            }
            var request = new GeolocationRequest(GeolocationAccuracy.Medium, TimeSpan.FromSeconds(3));
            MauiLocation? location = await Geolocation.Default.GetLocationAsync(request);
        }
        catch (FeatureNotEnabledException)
        {
            await DisplayAlertAsync("GPS Disabled", "The GPS sensor is turned off. Please enable location services to use the app.", "Close App");
            Application.Current?.Quit();
            return;
        }
        catch (PermissionException)
        {
            await DisplayAlertAsync("Permissions Denied", "The application was denied access to your location hardware.", "Close App");
            Application.Current?.Quit();
            return;
        }
        catch (Exception)
        {
            await DisplayAlertAsync("Fatal Error", "An unexpected error occurred while initializing infrastructure services.", "Close App");
            Application.Current?.Quit();
            return;
        }
    }

    private async void OnGpsTrackingTick(object? sender, EventArgs e)
    {
        #if !WINDOWS
        try
        {
            var request = new GeolocationRequest(GeolocationAccuracy.Medium, TimeSpan.FromSeconds(2));
            MauiLocation? location = await Geolocation.Default.GetLocationAsync(request);
            if (location != null && UserMarker is not null)
            {
                UserMarker.SetPos(location.Latitude, location.Longitude);
            }
        }
        catch (Exception ex)
        {
            PRINT($"Realtime GPS Error: {ex.Message}");
        }
        #else
        UserMarker.SetPos(CommDefs.DefLat, CommDefs.DefLon);
        #endif
        await Redraw();
    }
    private async void OnPageLoaded(object? sender, EventArgs e)
    {
        this.Loaded -= OnPageLoaded;
        #if !WINDOWS
        await CheckForPrerequisitesAsync();
        #endif
        #if DEBUG && WINDOWS
        try
        {
            var mainWindow = this.Window;
            if (mainWindow != null)
            {
                var debugPage = new FormDebug();
                m_DebugWindow = new Window(debugPage)
                {
                    Title = "Diagnostics"
                };
                Application.Current?.OpenWindow(m_DebugWindow);
                m_DebugWindow.Width = mainWindow.Width;
                m_DebugWindow.Height = mainWindow.Height;
                m_DebugWindow.X = mainWindow.X + mainWindow.Width + 0;
                m_DebugWindow.Y = mainWindow.Y;
                mainWindow.Destroying += (s, args) => 
                {
                    if (m_DebugWindow != null)
                    {
                        Application.Current?.CloseWindow(m_DebugWindow);
                    }
                };
            }
        }
        catch (Exception exDebug)
        {
            PRINT($"Error: Unable to create FormDebug: {exDebug.Message}");
        }
        #endif
        try
        {
            LoggingWidget.ShowLoggingInMap = ActiveMode.No;
            m_MapControl = new MapControl
            {
                HorizontalOptions = LayoutOptions.Fill,
                VerticalOptions = LayoutOptions.Fill
            };
            if (m_MapControl.Map != null)
            {
                var performanceWidget = m_MapControl.Map.Widgets.OfType<PerformanceWidget>().FirstOrDefault();
                if (performanceWidget != null)
                {
                    performanceWidget.Enabled = false;
                }
            }
            m_MapControl.Map?.Layers.Add(OpenStreetMap.CreateTileLayer("MaaS_RentalsApp"));
            m_MapControl.Map?.Layers.Add(m_BlinkerLayer);
            m_MapControl.Map?.Layers.Add(m_CarsLayer);
            m_MapControl.Map?.Layers.Add(m_UserLayer);
            m_MapControl.Map?.Layers.Add(m_RouteLayer);
            GridMap.Children.Clear();
            GridMap.Children.Add(m_MapControl);
            double currentLat = CommDefs.DefLat;
            double currentLon = CommDefs.DefLon;
            #if !WINDOWS
            var request = new GeolocationRequest(GeolocationAccuracy.Medium, TimeSpan.FromSeconds(3));
            MauiLocation? location = await Geolocation.Default.GetLocationAsync(request);
            if (location != null && UserMarker is not null)
            {
                currentLat = location.Latitude;
                currentLon = location.Longitude;
            }
            #endif
            UserMarker = new MapMarker(m_UserLayer);
            BlinkerMarker = new BlinkerMarker(m_BlinkerLayer);
            UserMarker.SetPos(currentLat, currentLon);
            BlinkerMarker.SetPos(currentLat, currentLon);
            UserMarker.Enable(true);
            BlinkerMarker.Enable(false);
            m_MapControl.Map?.Info += OnMapTap;
            AutoLogin();
            InitializeMapStyles();
            InitializeGpsTimer();
            ResetView();
            BtnLogin.Clicked += OnLoginClicked;
            BtnHistory.Clicked += OnHistoryClicked;
            BtnResetView.Clicked += OnResetViewClicked;
            BtnHelp.Clicked += OnHelpClicked;
            BtnRouteDetails.Clicked += OnRouteDetailsClicked;

            BtnContextDetails.Clicked += OnBtnContextDetailsClicked;
            BtnContextRent.Clicked += OnBtnContextRentClicked;

            PkrRadius.SelectedIndexChanged += OnFilterChanged;
            PkrSeats.SelectedIndexChanged += OnFilterChanged;
            PkrDoors.SelectedIndexChanged += OnFilterChanged;
            PkrRadius.SelectedIndex = 0; 
            PkrSeats.SelectedIndex = 0; 
            PkrDoors.SelectedIndex = 0; 
            await Redraw();
        }
        catch (Exception ex)
        {
            PRINT($"Mapsui Error: {ex.Message}");
        }
    }

    async private void AutoLogin()
    {
        bool isUserLogged = await CheckAndHandleLoginAsync();
        if (isUserLogged)
        {
            PRINT($"[STARTUP OK] Sessione ripristinata per: '{CurrentAccount.Username}'.");
        }
        BtnLogin.Text = CurrentAccount.IsValid ? CurrentAccount.Username : "Login";
    }

    private async void OnMapTap(object? sender, MapInfoEventArgs e)
    {
        if (m_MapControl != null && e.WorldPosition != null)
        {
            if (e.GestureType == GestureType.SingleTap)
            {
                foreach (var layerFeature in m_CarsLayer.GetFeatures())
                {
                    if (layerFeature is PointFeature car && car.Point != null)
                    {
                        double dx = car.Point.X - e.WorldPosition.X;
                        double dy = car.Point.Y - e.WorldPosition.Y;
                        double distance = Math.Sqrt(dx * dx + dy * dy);
                        double dynamicThreshold = CommDefs.SelRadiusPixels * m_MapControl.Map.Navigator.Viewport.Resolution;

                        if (distance < dynamicThreshold && car["properties"] is VehicleProperties vehicleProps)
                        {
                            m_SelVehicle = vehicleProps;
                            var userPos = UserMarker!.GetPos(); 
                            var (lon, lat) = SphericalMercator.ToLonLat(userPos.X, userPos.Y);
                            double startLat = lat;
                            double startLon = lon; 
                            var (vehicleLon, vehicleLat) = SphericalMercator.ToLonLat(car.Point.X, car.Point.Y);
                            m_CurrentActiveRoute = await DrawRouteAsync(startLat, startLon, vehicleLat, vehicleLon);

                            StopSpeech();
                            UpdateBlinking(vehicleLat, vehicleLon, false);

                            // Configura e attiva la pulsantiera laterale dello XAML
                            if (m_CurrentActiveRoute != null)
                            {
                                MainThread.BeginInvokeOnMainThread(() =>
                                {
                                    // Cambiamo dinamicamente il testo del pulsante ex-TTS per riflettere la nuova azione
                                    BtnRouteDetails.Text = "Route Details"; 
            
                                    PanelVehicleContext.IsVisible = true;
                                    BtnRouteDetails.IsVisible = true;
                                    BtnContextDetails.IsVisible = true;
                                    BtnContextRent.IsVisible = vehicleProps.Is_Available;
                                });
                            }
                            return;
                        }
                    }
                }
            }
        }
    }

    private async void OnFilterChanged(object? sender, EventArgs e)
    {
        if (PkrRadius.SelectedIndex == -1 || PkrSeats.SelectedIndex == -1 || PkrDoors.SelectedIndex == -1) return;
        m_MaxRadiusMeters = PkrRadius.SelectedIndex switch
        {
            0 => int.MaxValue,
            1 => 100, 
            2 => 250, 
            3 => 500, 
            4 => 750, 
            5 => 1000, 
            _ => 1500
        };
        await Redraw();
    }
    
    private async Task FetchVehiclesAsync()
    {
        if (Array.Exists<object?>([m_CarsLayer, UserMarker], x => x is null)) return;
        if (!m_NetworkSemaphore.Wait(0)) return;
        var tmpList = new List<PointFeature>();
        try
        {
            string url = $"{CommDefs.BaseUrl}/vehicles/";
            using var client = new HttpClient();
            client.Timeout = TimeSpan.FromSeconds(10);
            var response = await client.GetAsync(url);
            if (response.IsSuccessStatusCode)
            {
                string jsonString = await response.Content.ReadAsStringAsync();
                var geoJson = System.Text.Json.JsonSerializer.Deserialize<GeoJsonCollection>(
                    jsonString, 
                    new System.Text.Json.JsonSerializerOptions { PropertyNameCaseInsensitive = true }
                );
                if (geoJson?.Features != null)
                {
                    foreach (var feature in geoJson.Features)
                    {
                        if (feature.Geometry?.Coordinates == null || feature.Geometry.Coordinates.Count < 2) continue;
                        if (PkrSeats.SelectedIndex > 0)
                        {
                            int requiredSeats = int.Parse((string)PkrSeats.SelectedItem);
                            if (feature.Properties.Seats < requiredSeats) continue;
                        }
                        if (PkrDoors.SelectedIndex > 0)
                        {
                            int requiredDoors = int.Parse((string)PkrDoors.SelectedItem);
                            if (feature.Properties.Doors < requiredDoors) continue;
                        }
                        double lon = feature.Geometry.Coordinates[0];
                        double lat = feature.Geometry.Coordinates[1];
                        var (carX, carY) = SphericalMercator.FromLonLat(lon, lat);
                        var carPoint = new MPoint(carX, carY);
                        double deltaX = carPoint.X - UserMarker!.GetPos().X;
                        double deltaY = carPoint.Y - UserMarker.GetPos().Y;
                        double distanceMeters = Math.Sqrt(deltaX * deltaX + deltaY * deltaY);
                        if (distanceMeters <= m_MaxRadiusMeters)
                        {
                            var carFeature = new PointFeature(carPoint);
                            feature.Properties.Id = feature.Id;
                            carFeature["properties"] = feature.Properties;
                            var carStyle = feature.Properties.Is_Available ? m_BlueCarStyle! : m_RedCarStyle!;
                            carFeature.Styles.Add(carStyle);
                            string licensePlate = feature.Properties.License_Plate ?? "N/A"; 
                            var labelStyle = new LabelStyle
                            {
                                Text = licensePlate,
                                Font = new Mapsui.Styles.Font { FontFamily = "sans-serif", Size = CommDefs.LabelSize, Bold = true },
                                ForeColor = Mapsui.Styles.Color.Black,
                                BackColor = new Mapsui.Styles.Brush(Mapsui.Styles.Color.White), 
                                BorderColor = Mapsui.Styles.Color.Black, 
                                BorderThickness = 1,
                                Offset = new Offset(0, 26), 
                                HorizontalAlignment = LabelStyle.HorizontalAlignmentEnum.Center,
                                MaxVisible = 5.0
                            };
                            carFeature.Styles.Add(labelStyle);
                            tmpList.Add(carFeature);
                        }
                    }
                }
            }
        }
        catch (Exception ex)
        {
            PRINT($"Network/Parsing Error: {ex.Message}");
        }
        finally
        {
            m_NetworkSemaphore.Release();
        }
        MainThread.BeginInvokeOnMainThread(() =>
        {
            m_CarsLayer!.Clear();
            foreach (var Vehicle in tmpList)
            {
                m_CarsLayer.Add(Vehicle);
            }
        });
    }

    private async void OnHelpClicked(object? sender, EventArgs e)
    {
        string strMsg = $"""
        • Tap on a vehicle for details.
        
        
        ------------------------------------
        {CommDefs.AppTitle.ToUpper()}
        (C) 2026 Francesco Settembrini
        www.francescosettembrini.it"
        """;
        
        await DisplayAlertAsync("Help", strMsg, "OK");
    }

    protected override async void OnAppearing()
    {
        base.OnAppearing();
        try
        {
            await Redraw();
        }
        catch (Exception ex)
        {
            PRINT($"[Exception:OnAppearing] {ex.Message}");
        }
    }
    private async Task<bool> CheckAndHandleLoginAsync()
    {
        m_bIsCheckingLogin = true;
        try
        {
            if (File.Exists(CurrentAccount.SessionFilePath))
            {
                string[] lines = await File.ReadAllLinesAsync(CurrentAccount.SessionFilePath);
                if (lines.Length >= 2 && !string.IsNullOrWhiteSpace(lines[0]) && !string.IsNullOrWhiteSpace(lines[1]))
                {
                    CurrentAccount.Username = lines[0].Trim();
                    CurrentAccount.Password = lines[1].Trim();
                    CurrentAccount.IsValid = true;
                    BtnLogin.Text = CurrentAccount.Username; 
                    m_bIsCheckingLogin = false;
                    return true;
                }
            }
            CurrentAccount.Clear();
            BtnLogin.Text = "Login";
            await DisplayAlertAsync("Authentication Required", "Please sign in to view available vehicles.", "Sign In");
            await Navigation.PushModalAsync(new LoginPage());
            m_bIsCheckingLogin = false;
            return false;
        }
        catch (Exception ex)
        {
            PRINT($"[ERRORE AUTOLOGIN C#]: {ex.Message}");
            m_bIsCheckingLogin = false;
            return false;
        }
    }

    private async void OnHistoryClicked(object? sender, EventArgs e)
    {
        if (!CurrentAccount.IsValid)
        {
            await DisplayAlertAsync("Denied", "You must be logged in to view your history.", "OK");
        }
        else
        {
            await Navigation.PushModalAsync(new BookingHistoryPage(this));
        }
    }

    private async void OnLoginClicked(object? sender, EventArgs e)
    {
        await Navigation.PushModalAsync(new LoginPage());
    }

    public void UpdateBlinking(double carLat, double carLon, bool zoomToBox = true)
    {
        (double carX, double carY) = SphericalMercator.FromLonLat(carLon, carLat);
        var carPoint = new MPoint(carX, carY);
        if (zoomToBox && UserMarker != null && m_MapControl != null)
        {
            MPoint UserPos = UserMarker.GetPos();
            double minX = Math.Min(UserPos.X, carPoint.X);
            double minY = Math.Min(UserPos.Y, carPoint.Y);
            double maxX = Math.Max(UserPos.X, carPoint.X);
            double maxY = Math.Max(UserPos.Y, carPoint.Y);
            double safetyMargin = CommDefs.BlinkingBorder;
            var extentRect = new MRect(minX - safetyMargin, minY - safetyMargin, maxX + safetyMargin, maxY + safetyMargin);
            m_MapControl.Map.Navigator.ZoomToBox(extentRect, MBoxFit.Fit, 500L);
        }

        BlinkerMarker?.SetPos(carLat, carLon);
        BlinkerMarker?.Enable(true);

        Redraw();
    }

    public async Task Redraw(bool centerOnUser = false)
    {
        if (m_MapControl == null) return;
        BtnLogin.Text = CurrentAccount.IsValid ? CurrentAccount.Username : "Login";
        await FetchVehiclesAsync();
        if( centerOnUser ) m_MapControl?.Map.Navigator.CenterOn(UserMarker?.GetPos());
        m_UserLayer?.DataHasChanged();
        m_CarsLayer?.DataHasChanged();
        m_MapControl?.RefreshGraphics();
    }

    private async void OnResetViewClicked(object? sender, EventArgs e)
    {
        ResetView();
        await Redraw();
    }

    private void ResetView()
    {
        BlinkerMarker?.Enable(false);

        //TtsService.Instance.ResetSpeech();
        StopSpeech();

        m_MapControl.Map?.Navigator.CenterOn(UserMarker.GetPos());
        m_MapControl.Map?.Navigator.ZoomTo(CommDefs.StartZoom);

        if (m_RouteLayer != null)
        {
            m_RouteLayer.Clear();
            m_RouteLayer.DataHasChanged();
        }

        m_SelVehicle = null;

        if (PanelVehicleContext != null) PanelVehicleContext.IsVisible = false;
        //if (BtnRouteDetails != null) BtnRouteDetails.Text = "Route TTS\nPLAY";

        // Reset dello stato visivo del pannello di navigazione testuale fluttuante
        if (PanelNavigationText != null) PanelNavigationText.IsVisible = false;
        if (LblNavigationStep != null) LblNavigationStep.Text = "...";
    }

    private async Task<Route?> DrawRouteAsync(double startLat, double startLon, double endLat, double endLon)
    {
        if (m_RouteLayer == null) return null;
        m_RouteLayer.Clear();
        m_CurrentActiveRoute = null;
        string url = $"{CommDefs.BaseUrl}/routes/calculate/?start_lat={startLat}&start_lon={startLon}&end_lat={endLat}&end_lon={endLon}";
        try
        {
            using var client = new HttpClient();
            client.Timeout = TimeSpan.FromSeconds(10);
            var response = await client.GetAsync(url);
            if (response.IsSuccessStatusCode)
            {
                string jsonString = await response.Content.ReadAsStringAsync();
                var routeData = System.Text.Json.JsonSerializer.Deserialize<RouteResponse>(
                    jsonString, 
                    new System.Text.Json.JsonSerializerOptions { PropertyNameCaseInsensitive = true }
                );
                if (routeData?.Coordinates != null && routeData.Coordinates.Count > 1)
                {
                    var points = new List<MPoint>();
                    var routeInstance = new Route 
                    { 
                        VoiceInstructions = routeData.Voice_Instructions,
                        DistanceMeters = routeData.Distance_Meters
                    };
                    foreach (var coord in routeData.Coordinates)
                    {
                        var (x, y) = SphericalMercator.FromLonLat(coord.Lon, coord.Lat);
                        points.Add(new MPoint(x, y));
                        routeInstance.Coordinates.Add(new RouteCoordinate { Lat = coord.Lat, Lon = coord.Lon });
                    }
                    var routeFeature = new GeometryFeature
                    {
                        Geometry = new LineString(points.Select(p => new Coordinate(p.X, p.Y)).ToArray())
                    };
                    MainThread.BeginInvokeOnMainThread(() =>
                    {
                        m_RouteLayer.Clear();
                        m_RouteLayer.Add(routeFeature);
                        m_RouteLayer.DataHasChanged();
                        m_MapControl?.RefreshGraphics();
                    });
                    m_CurrentActiveRoute = routeInstance;
                    return m_CurrentActiveRoute;
                }
            }
        }
        catch (Exception ex)
        {
            PRINT($"Backend Routing Error: {ex.Message}");
        }
        return null;
    }

    private void debug_DrawPolyline(double startLat, double startLon, double endLat, double endLon)
    {
        PRINT($"[DEBUG LAYER] Testing if layer is alive with dots and lines...");
        if (m_RouteLayer == null || m_MapControl == null) return;
        try
        {
            m_RouteLayer.Enabled = true;
            var (startX, startY) = SphericalMercator.FromLonLat(startLon, startLat);
            var (endX, endY) = SphericalMercator.FromLonLat(endLon, endLat);
            var startPoint = new Mapsui.MPoint(startX, startY);
            var endPoint = new Mapsui.MPoint(endX, endY);
            var featureA = new PointFeature(startPoint);
            var featureB = new PointFeature(endPoint);
            var startCoords = new NetTopologySuite.Geometries.Coordinate(startX, startY);
            var endCoords = new NetTopologySuite.Geometries.Coordinate(endX, endY);
            var geometryFactory = new NetTopologySuite.Geometries.GeometryFactory();
            var lineGeometry = geometryFactory.CreateLineString(new[] { startCoords, endCoords });
            var lineFeature = new GeometryFeature(lineGeometry);
            MainThread.BeginInvokeOnMainThread(() =>
            {
                m_RouteLayer.Clear();
                m_RouteLayer.Add(featureA);
                m_RouteLayer.Add(featureB);
                m_RouteLayer.Add(lineFeature);
                m_RouteLayer.DataHasChanged();
                m_MapControl.Refresh(); 
                m_MapControl.RefreshGraphics();
                PRINT("[DEBUG LAYER] Injected 2 Points and 1 Line into m_RouteLayer!");
            });
        }
        catch (Exception ex)
        {
            PRINT($"[DEBUG LAYER] CRASH: {ex.Message}");
        }
    }

private async void OnRouteDetailsClicked(object? sender, EventArgs e)
{
    if (m_CurrentActiveRoute != null)
    {
        // Richiama il metodo per generare e mostrare il popup grafico
        ShowRouteInfo(m_CurrentActiveRoute);
    }
}

private void ShowRouteInfo(Route route)
{
    if (route == null) return;

    MainThread.BeginInvokeOnMainThread(() =>
    {
        if (PanelNavigationText != null && LblNavigationStep != null)
        {
            LblNavigationStep.Text = $"{route.VoiceInstructions} ({route.GetFormattedDistance()})";

            if (PanelNavigationText.Content is ScrollView originalScrollView)
            {
                // Aumentata l'altezza complessiva del popup per dare respiro al layout
                PanelNavigationText.HeightRequest = 125;
                PanelNavigationText.Padding = new Thickness(15, 10, 15, 0);

                // Aumentato lo spazio massimo dedicato al testo
                originalScrollView.MaximumHeightRequest = 65; 
                originalScrollView.VerticalOptions = LayoutOptions.Start;
                PanelNavigationText.Content = null;

                var mainStack = new VerticalStackLayout
                {
                    Spacing = 6,
                    VerticalOptions = LayoutOptions.Fill
                };

                var actionButtonStack = new HorizontalStackLayout
                {
                    Spacing = 6,
                    HorizontalOptions = LayoutOptions.Fill,
                    VerticalOptions = LayoutOptions.End,
                    // Il margine inferiore negativo sposta i bottoni verso il fondo eliminando lo spazio vuoto "rubato"
                    Margin = new Thickness(0, 4, 0, -6)
                };

                // Pulsante PLAY (Altezza ottimizzata a 30px)
                var btnTtsPlay = new Button
                {
                    Text = "TTS Play",
                    BackgroundColor = Microsoft.Maui.Graphics.Color.FromArgb("#27AE60"), 
                    TextColor = Microsoft.Maui.Graphics.Colors.White,
                    FontSize = 10, 
                    FontAttributes = FontAttributes.Bold,
                    MinimumHeightRequest = 0, 
                    HeightRequest = 30,       
                    WidthRequest = 65,
                    CornerRadius = 5,
                    Padding = new Thickness(0)
                };
                btnTtsPlay.Clicked += (sender, args) =>
                {
                    if (!string.IsNullOrWhiteSpace(route.VoiceInstructions))
                    {
                        _ = TtsService.Instance.SpeakAsync(route.VoiceInstructions);
                    }
                };

                // Pulsante STOP (Altezza ottimizzata a 30px)
                var btnTtsStop = new Button
                {
                    Text = "TTS Stop",
                    BackgroundColor = Microsoft.Maui.Graphics.Color.FromArgb("#7F8C8D"), 
                    TextColor = Microsoft.Maui.Graphics.Colors.White,
                    FontSize = 10,
                    FontAttributes = FontAttributes.Bold,
                    MinimumHeightRequest = 0,
                    HeightRequest = 30,
                    WidthRequest = 65,
                    CornerRadius = 5,
                    Padding = new Thickness(0)
                };
                btnTtsStop.Clicked += (sender, args) =>
                {
                    StopSpeech();
                };

                // Pulsante CLOSE (Altezza ottimizzata a 30px)
                var btnClose = new Button
                {
                    Text = "Close",
                    BackgroundColor = Microsoft.Maui.Graphics.Color.FromArgb("#D35400"), 
                    TextColor = Microsoft.Maui.Graphics.Colors.White,
                    FontSize = 10,
                    FontAttributes = FontAttributes.Bold,
                    MinimumHeightRequest = 0,
                    HeightRequest = 30,
                    WidthRequest = 70,
                    CornerRadius = 5,
                    Padding = new Thickness(0),
                    Margin = new Thickness(60, 0, 0, 0) 
                };
                btnClose.Clicked += (sender, args) =>
                {
                    StopSpeech(); 
                    PanelNavigationText.IsVisible = false;
                };

                actionButtonStack.Children.Add(btnTtsPlay);
                actionButtonStack.Children.Add(btnTtsStop);
                actionButtonStack.Children.Add(btnClose);

                mainStack.Children.Add(originalScrollView);
                mainStack.Children.Add(actionButtonStack);

                PanelNavigationText.Content = mainStack;

                // Forzatura delle dimensioni nell'AbsoluteLayout della pagina a 125px totali
                AbsoluteLayout.SetLayoutBounds(PanelNavigationText, new Rect(0.5, 0.80, 0.94, 125));
            }

            PanelNavigationText.IsVisible = true;
        }
    });
}

    private void ResetSpeech()
    {
        try
        {
            if (m_TtsCancelTokenSource != null && !m_TtsCancelTokenSource.IsCancellationRequested)
            {
                m_TtsCancelTokenSource.Cancel();
                m_TtsCancelTokenSource.Dispose();
                m_TtsCancelTokenSource = null;
                PRINT("[TTS] Speech interrupted successfully.");
            }
        }
        catch (Exception ex)
        {
            PRINT($"[TTS] Error during Cancel: {ex.Message}");
        }
    }

    private void StopSpeech()
    {
        TtsService.Instance.ResetSpeech();

        //if (BtnRouteDetails != null)
        //{
        //    BtnRouteDetails.Text = "Route TTS\nPLAY";
        //}
    }

    private async void OnBtnContextDetailsClicked(object? sender, EventArgs e)
    {
        StopSpeech();

        if (m_SelVehicle == null || string.IsNullOrWhiteSpace(m_SelVehicle.License_Plate)) return;

        BtnContextDetails.IsEnabled = false;

        try
        {
            // Chiamata REST al backend Django
            string cleanPlate = m_SelVehicle.License_Plate.Trim();
            string url = $"{CommDefs.BaseUrl}/vehicles/license-plate/{cleanPlate}/";

            using var client = new HttpClient();
            client.Timeout = TimeSpan.FromSeconds(8);
        
            var response = await client.GetAsync(url);
            if (response.IsSuccessStatusCode)
            {
                string jsonResponse = await response.Content.ReadAsStringAsync();
            
                // Deserializzazione centralizzata sul modello VehicleProperties
                var detail = System.Text.Json.JsonSerializer.Deserialize<VehicleProperties>(
                    jsonResponse, 
                    new System.Text.Json.JsonSerializerOptions { PropertyNameCaseInsensitive = true }
                );

                if (detail != null)
                {
                    // Conversione dello stream di byte Base64 per l'immagine nativa MAUI
                    ImageSource? carImageSource = null;
                    if (!string.IsNullOrWhiteSpace(detail.Image_Base64))
                    {
                        byte[] imageBytes = Convert.FromBase64String(detail.Image_Base64);
                        carImageSource = ImageSource.FromStream(() => new MemoryStream(imageBytes));
                    }

                    // COSTRUZIONE POPUP GRAFICO INLINE (COMPATIBILE .NET 10)
                    var popupBorder = new Border
                    {
                        BackgroundColor = Microsoft.Maui.Graphics.Colors.White,
                        Stroke = Microsoft.Maui.Graphics.Color.FromArgb("#BDC3C7"),
                        StrokeThickness = 1,
                        Padding = new Thickness(15),
                        WidthRequest = 280,
                        HeightRequest = 340,
                        ZIndex = 999 
                    };
                    popupBorder.StrokeShape = new Microsoft.Maui.Controls.Shapes.RoundRectangle { CornerRadius = 15 };

                    // Impostazione geometrica del popup tramite metodi statici obbligatori in .NET 10
                    AbsoluteLayout.SetLayoutBounds(popupBorder, new Rect(0.5, 0.35, 280, 340));
                    AbsoluteLayout.SetLayoutFlags(popupBorder, Microsoft.Maui.Layouts.AbsoluteLayoutFlags.PositionProportional);

                    var contentStack = new VerticalStackLayout { Spacing = 8, VerticalOptions = LayoutOptions.Center };

                    var imgVehicle = new Microsoft.Maui.Controls.Image { HeightRequest = 110, Aspect = Aspect.AspectFit, Source = carImageSource };
                
                    var lblTitle = new Label { Text = $"Vehicle Details", FontAttributes = FontAttributes.Bold, FontSize = 16, HorizontalOptions = LayoutOptions.Center, TextColor = Microsoft.Maui.Graphics.Color.FromArgb("#2C3E50") };
                    var lblPlate = new Label { Text = $"Plate: {detail.License_Plate}", FontSize = 13, HorizontalOptions = LayoutOptions.Center };
                    var lblSeats = new Label { Text = $"Seats: {detail.Seats}  |  Doors: {detail.Doors}", FontSize = 13, HorizontalOptions = LayoutOptions.Center };
                    var lblRate = new Label { Text = $"Rate: {detail.Hourly_Rate} €/h", FontSize = 13, HorizontalOptions = LayoutOptions.Center, FontAttributes = FontAttributes.Bold };
                    var lblRange = new Label { Text = $"Range: {detail.Range_Km} km", FontSize = 13, HorizontalOptions = LayoutOptions.Center };
                
                    var btnClosePopup = new Button { Text = "Close", BackgroundColor = Microsoft.Maui.Graphics.Color.FromArgb("#2980B9"), TextColor = Microsoft.Maui.Graphics.Colors.White, HeightRequest = 40, CornerRadius = 8, Margin = new Thickness(0, 10, 0, 0) };
                
                    btnClosePopup.Clicked += (s, args) => 
                    {
                        var absoluteLayout = this.Content as AbsoluteLayout;
                        absoluteLayout?.Children.Remove(popupBorder);
                    };

                    contentStack.Children.Add(imgVehicle);
                    contentStack.Children.Add(lblTitle);
                    contentStack.Children.Add(lblPlate);
                    contentStack.Children.Add(lblSeats);
                    contentStack.Children.Add(lblRate);
                    contentStack.Children.Add(lblRange);
                    contentStack.Children.Add(btnClosePopup);
                    popupBorder.Content = contentStack;

                    var mainLayout = this.Content as AbsoluteLayout;
                    mainLayout?.Children.Add(popupBorder);
                }
            }
            else
            {
                await DisplayAlert("Error", $"Unable to fetch data. Code: {response.StatusCode}", "OK");
            }
        }
        catch (Exception ex)
        {
            PRINT($"[DETAILS POPUP EXCEPTION] {ex.Message}");
            await DisplayAlert("System Error", "Error generating the visual specs profile.", "OK");
        }
        finally
        {
            BtnContextDetails.IsEnabled = true;
        }
    }


    private async void OnBtnContextRentClicked(object? sender, EventArgs e)
    {
        StopSpeech();

        if (m_SelVehicle == null) return;

        if (!m_SelVehicle.Is_Available)
        {
            await DisplayAlert("Unavailable", "This vehicle is already rented by another user.", "OK");
            return;
        }

        string strMsg = $"License Plate: {m_SelVehicle.License_Plate}\n" +
                        $"Rate: € {m_SelVehicle.Hourly_Rate}/hr\n" +
                        $"Range: {m_SelVehicle.Range_Km} km\n\n" +
                        "Would you like to rent this vehicle?";

        bool wantToRent = await DisplayAlert("Vehicle Rental", strMsg, "Rent Now", "Cancel");

        if (wantToRent)
        {
            var rentalForm = new RentalFormPage(m_SelVehicle);
            await Navigation.PushModalAsync(rentalForm);

            BtnContextRent.IsVisible = false;
        }
    }

}

