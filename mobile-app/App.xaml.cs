// Copyright (c) 2026 Francesco Settembrini

using Microsoft.Extensions.DependencyInjection;

namespace RentalsApp
{
    public partial class App : Application
    {
        public App()
        {
            InitializeComponent();
        }

        protected override Window CreateWindow(IActivationState? activationState)
        {
            var window = new Window(new AppShell());

#if WINDOWS
            // Agganciamo la logica di ridimensionamento al ciclo di vita nativo di .NET 10
            Microsoft.Maui.Handlers.WindowHandler.Mapper.AppendToMapping("SmartphoneSizing", (handler, view) =>
            {
                // Recuperiamo la finestra WinUI 3 nativa dall'handler di piattaforma
                var nativeWindow = handler.PlatformView;
                if (nativeWindow != null)
                    {
                        // Otteniamo l'handle di sistema (HWND) e l'AppWindow associata
                        IntPtr windowHandle = WinRT.Interop.WindowNative.GetWindowHandle(nativeWindow);
                        var windowId = Microsoft.UI.Win32Interop.GetWindowIdFromWindow(windowHandle);
                        var appWindow = Microsoft.UI.Windowing.AppWindow.GetFromWindowId(windowId);

                        if (appWindow != null)
                        {
                            // 1. Forza le dimensioni dello schermo smartphone richieste
                            int width = 480;
                            int height = 850;
                            appWindow.Resize(new Windows.Graphics.SizeInt32(width, height));

                            // 2. Recupera l'area di lavoro del monitor principale per il centraggio desktop
                            var displayArea = Microsoft.UI.Windowing.DisplayArea.GetFromWindowId(windowId, Microsoft.UI.Windowing.DisplayAreaFallback.Nearest);
                            if (displayArea != null)
                            {
                                int screenWidth = displayArea.WorkArea.Width;
                                int screenHeight = displayArea.WorkArea.Height;

                                // Calcola il punto di ancoraggio centrale
                                int centerX = (screenWidth - width) / 2;
                                int centerY = (screenHeight - height) / 2;

                                // Sposta la finestra al centro esatto dello schermo
                                appWindow.Move(new Windows.Graphics.PointInt32(centerX, centerY));
                            }

                            // 3. Blocca i controlli di massimizzazione e ridimensionamento manuale della finestra
                            var presenter = appWindow.Presenter as Microsoft.UI.Windowing.OverlappedPresenter;
                            if (presenter != null)
                            {
                                presenter.IsResizable = false;
                                presenter.IsMaximizable = false;
                            }
                        }
                    }
            });
#endif

            return window;
        }
    }
}
