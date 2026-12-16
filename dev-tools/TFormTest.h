// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QWidget>
#include "dem.h"


QT_BEGIN_NAMESPACE
namespace Ui { class TFormTest; }
QT_END_NAMESPACE

class SoSeparator;

namespace maas {

    class TFormTest;
    extern TFormTest *g_pFormTest;

    class TFormTest : public QWidget
    {
        Q_OBJECT

    public:
        explicit TFormTest(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
        ~TFormTest();

    private slots:
        void onDrawCones();
        void onDrawSpheres();
        void onClearAll();

        void onDrawJson();
        void onDrawGeoJson();

        void onLoadDem();

        void onDrawShapes();
        
        void onDrawLabels();
        void onDrawMarkers();
        void onDrawPinnedMarkers();

        void onGetCameraInfo();

    private:
        Ui::TFormTest* ui;

    private:

        void ClearAll();

        void DrawCones();
        void DrawTheSpheres();

        void DrawShapes();
        void DrawSvgIcons();

        void DrawLabels();
        void DrawMarkers();
        void DrawPinnedMarkers();

        void DrawSpheres();

        //void GetCameraInfo();

        void GeoJson();
        void GeoJsonCoin3D();
        std::string BuildGeoJson(int numLinePoints, int numPolySides);

        void LoadDemFromGLB();
        void LoadDemFromSRTM();

        void DrawAxes(float Length = 1.0);
        void GetCameraInfo();

        
        //SoSeparator* LoadDem(const QString& jsonMetadataPath, const QString& texturePath, TDem& demRef);
    };

} // maas
