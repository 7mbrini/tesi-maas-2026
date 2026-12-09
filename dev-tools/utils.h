// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QDir>
#include <QStringList>
#include <QFileInfo>
#include <iostream>
#include <vector>
#include <string>
#include <QWidget>
#include <QWindow>
#include <QMargins>
#include <QPoint>
#include <QRect>
#include <algorithm>


#include <QWidget>
#include <QWindow>
#include <QApplication>
#include <QStyle>
#include <QMargins>
#include <QPoint>
#include <QRect>
#include <algorithm>
#include <random>
#include <Inventor/SbColor.h>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoMaterialBinding.h>
#include <Inventor/nodes/SoLineSet.h>

#include "dem.h"
#include "layers.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace maas {

	class TShape; // Forward declaration

	struct TTTSInfo
	{
		QString strText;          // Istruzione stradale (es. "Prosegui su Corso Cavour per 320 metri.")
		TShape* pShape = nullptr; // Puntatore all'entità grafica Coin3D creata sul layer
	};

	using TVecTTSInfo = QVector<TTTSInfo>;

	class TUtils
	{
		//static HWND g_hTaskDlg = nullptr;
		//static std::atomic<bool> g_shouldClose{ false };
#ifdef Q_OS_WIN
		inline static HWND m_hTaskDlg = nullptr;
		inline static std::atomic<bool> m_shouldClose{ false };
#endif
		public:
			typedef std::vector<SbVec3f> TVecSbVec3f;
			typedef std::vector<SbRotation> TVecSbRots;

		public:
			static void ShowWinWait(const wchar_t* msg);
			static void CloseWinWait();

			static double Random(double Range);
			static QColor RandomQtColor();
			static SbColor RandomSbColor();
			static SbVec3f RandomSbVec3f(float Range);

			static void RandomSbVec3f(const SbBox3f& Bounds, int nCount, TVecSbVec3f& Vecs);
			static void RandomSbRots(int nCount, TVecSbRots& Rots);

			static std::vector<std::string> GetAllSvgFiles(const std::string& folderPath);

			static SoSeparator* BuildAxes(float length);
			static SoSeparator* BuildFace(float size);
			static SoSeparator* BuildSphere(SbVec3f center, float radius);

			static void DrawNetworks(TLayer* pLayer, const std::string& geoJsonStr,
				double XOffset, double YOffset, float zOffset=0, float lineThickness = 0);

			static void DrawBusStops(TLayer* pLayer, const std::string& geoJsonStr,
				double XOffset, double YOffset, float zOffset,
				const QString& iconPath, float mastOffset, float markerSize,
				const SbColor& MastColor, float MastThickness);

			static void DrawVehicles(TLayer*, const std::string& geoJsonStr,
				double XOffset, double YOffset, float zOffset,
				const std::array<QString, 2>& glyphPaths, float mastOffset, float markerSize,
				const std::array<SbColor, 2>& mastColors, float mastThickness);

			static void TUtils::DrawVehiclesAPI(TLayer* pLayer, const std::string& geoJsonStr,
				double XOffset, double YOffset, float zOffset,
				const std::array<QString, 2>& glyphPaths, float mastOffset, float markerSize,
				const std::array<SbColor, 2>& mastColors, float mastThickness);


			static void DrawRoutes(TLayer* pLayer, const std::string& jsonStr,
				double XOffset, double YOffset, float zOffset,
				const SbColor& RouteColor, float RouteThickness);

			static void DrawRoutes(TLayer* pLayer, const std::string& jsonStr,
				TVecTTSInfo& outTTSInfo,
				double XOffset, double YOffset, float zOffset,
				const SbColor& RouteColor, float RouteThickness);

			static void DrawIntermodalRoute(
				TLayer* pLayer,
				const std::string& jsonStr,
				TVecTTSInfo& outTTSInfo,
				double XOffset,
				double YOffset,
				float baseZOffset,
				float baseThickness);

			// Versione 1: la più comoda con (widget, x, y, w, h)
			//static inline void setFrameGeometry(QWidget* widget, int x, int y, int width, int height)
			//{
			//	if (!widget) return;

			//	// 1. Legge i margini esatti del frame (barra del titolo + bordi)
			//	QMargins margins;
			//	if (widget->windowHandle()) {
			//		margins = widget->windowHandle()->frameMargins();
			//	}
			//	else {
			//		// Fallback se windowHandle non è ancora pronto
			//		QRect frame = widget->frameGeometry();
			//		QRect client = widget->geometry();
			//		margins = QMargins(
			//			client.left() - frame.left(),
			//			client.top() - frame.top(),
			//			frame.right() - client.right(),
			//			frame.bottom() - client.bottom()
			//		);
			//	}

			//	// 2. Calcola le dimensioni interne evitando valori negativi o zero
			//	int innerWidth = std::max(1, width - margins.left() - margins.right());
			//	int innerHeight = std::max(1, height - margins.top() - margins.bottom());

			//	// 3. Posiziona il frame esterno esattamente a (x, y) e ridimensiona l'interno
			//	widget->move(x, y);
			//	widget->resize(innerWidth, innerHeight);
			//}

			static inline void setFrameGeometry(QWidget* widget, int x, int y, int width, int height)
			{
				if (!widget) return;

				// 1. Sblocca eventuali vincoli minimi impostati dai layout interni
				//widget->setMinimumSize(0, 0);

				// 2. Assicura che il windowHandle esista anche prima di show()
				if (!widget->windowHandle()) {
					widget->winId();
				}

				QMargins margins = widget->windowHandle()->frameMargins();

				int innerWidth = std::max(1, width - margins.left() - margins.right());
				int innerHeight = std::max(1, height - margins.top() - margins.bottom());

				widget->move(x, y);
				widget->resize(innerWidth, innerHeight);
			}


			// Versione 2: con QPoint + larghezza e altezza
			static inline void setFrameGeometry(QWidget* widget, const QPoint& topLeft, int width, int height)
			{
				setFrameGeometry(widget, topLeft.x(), topLeft.y(), width, height);
			}

			// Versione 3: con QRect (esattamente come QWidget::setGeometry)
			static inline void setFrameGeometry(QWidget* widget, const QRect& outerRect)
			{
				setFrameGeometry(widget, outerRect.x(), outerRect.y(), outerRect.width(), outerRect.height());
			}

	};

} // namespace maas
