// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QString>
#include <QColor>

#include <vector>
#include <string_view> 

#include <Inventor/SbColor.h>
#include <Inventor/SbVec3f.h>

#include <Inventor/nodes/SoText2.h>
#include <Inventor/nodes/SoTranslation.h>
#include <Inventor/nodes/SoFont.h>
#include <Inventor/nodes/SoBaseColor.h>

#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoSwitch.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoTexture2.h>
#include <Inventor/VRMLnodes/SoVRMLBillboard.h>
#include <Inventor/nodes/SoBlinker.h>
#include <Inventor/sensors/SoTimerSensor.h>
#include <Inventor/sensors/SoSensor.h>
#include <Inventor/nodes/SoFaceSet.h>
#include <Inventor/nodes/SoText3.h>
#include <Inventor/SbViewportRegion.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoFont.h>
#include <Inventor/nodes/SoText3.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoFaceSet.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoTranslation.h>
#include <Inventor/nodes/SoLightModel.h>
#include <Inventor/VRMLnodes/SoVRMLBillboard.h>
#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/SbViewportRegion.h>

#include <Inventor/nodes/SoCallback.h>
#include <Inventor/nodes/SoScale.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/elements/SoViewVolumeElement.h>
#include <Inventor/elements/SoViewportRegionElement.h>
#include <Inventor/elements/SoModelMatrixElement.h>

#include <QString>
#include <QStringList>
#include <cassert>

#include "fontregistry.h"

#include "feature_tags.h"


#define DEF_BLINKRATE 1.0f // Hz


namespace maas {

	class TShape;

	enum class ShapeType {
		shape,
		label,
		sphere,
		line,
		polyline,
		axes,
		marker,
		pinnedmarker,
	};

	constexpr std::string_view to_string(ShapeType type) {
		switch (type) {
		case ShapeType::shape:			return "shape";
		case ShapeType::label:			return "label";
		case ShapeType::sphere:			return "sphere";
		case ShapeType::line:			return "line";
		case ShapeType::polyline:		return "polyline";
		case ShapeType::axes:			return "axes";
		case ShapeType::marker:			return "marker";
		case ShapeType::pinnedmarker:	return "pinnedmarker";
		}
		return "unknown"; // Sicurezza nel caso di valori corrotti o non gestiti
	}

	typedef std::vector<SbVec3f> TVecPts;
	typedef std::vector<TShape*> TVecPtrShapes;

	
	class TShape
	{
		public:
			explicit TShape(SoSeparator* pRootParent);
			virtual ~TShape();

			virtual ShapeType getTypeId() const = 0;

			void SetUserData(TUserTag *pUserData);
			TUserTag* GetUserData() { return m_pUserData; }
			void ClearUserData();

			TShape(const TShape&) = delete;
			TShape& operator=(const TShape&) = delete;

			virtual void ShowLabel(bool bShow) {};

			SbColor GetColor();
			virtual void SetColor(const SbColor& Color);

			SbVec3f GetPos();
			virtual void SetPos(const SbVec3f& Pos);

			virtual void Show(bool bShow);


			SoTransform* GetXf() const { assert(m_pXf); return m_pXf; }
			SoMaterial* GetMaterial() const { assert(m_pMat); return m_pMat; }
			SoDrawStyle* GetDrawStyle() const { assert(m_pStyle); return m_pStyle; }


			virtual void SetBlinking(bool bBlink);
			virtual void SetBlinkRate(float rate);
			bool IsBlinking() const { return m_bIsBlinking; }
			float GetBlinkRate() const { return m_fBlinkRate; }

			const SoSeparator* GetRoot() const { assert(m_pRoot); return m_pRoot; }
			const SoSeparator* GetBaseRoot() const { assert(m_pBaseRoot); return m_pBaseRoot; }

		protected:
			QString m_strId;
			QString m_strName;
			TUserTag *m_pUserData;

			SoMaterial* m_pMat;
			SoTransform* m_pXf;
			SoSwitch *m_pSwitch;
			//SoBlinker *m_pBlinker;
			SoTimerSensor *m_pBlinkTimer = nullptr;
			bool  m_bIsBlinking = false;
			bool  m_bBlinkState = true;
			float m_fBlinkRate = DEF_BLINKRATE;
			SoDrawStyle *m_pStyle;
			SoSeparator* m_pRootParent, *m_pBaseRoot, *m_pRoot;

			static void OnBlinkTimerCallback(void* data, SoSensor* sensor);

			void BuildTheShape(SoSeparator *pRoot);
	};

	//class TLabel : public TShape
	//{
	//	public:
	//		TLabel(SoSeparator* pRootParent,
	//			const SbVec3f& position = SbVec3f(0.0f, 0.0f, 0.0f),
	//			const QString& strLabel = QString());

	//		virtual ~TLabel() = default;

	//		static ShapeType getClassTypeId() { return ShapeType::label; }
	//		ShapeType getTypeId() const override { return getClassTypeId(); }


	//		void SetText(const QString& strText)
	//		{
	//			if (strText.contains('\n'))
	//			{
	//				SetText(strText.split('\n'));
	//			}
	//			else
	//			{
	//				m_pText2D->string.set1Value(0, strText.toUtf8().constData());

	//				if (m_pText2D->string.getNum() > 1)
	//				{
	//					m_pText2D->string.deleteValues(1, -1);
	//				}
	//			}
	//		}

	//		void SetText(const QStringList& strListLines)
	//		{
	//			m_pText2D->string.deleteValues(0, -1);

	//			for (int i = 0; i < strListLines.size(); ++i)
	//			{
	//				m_pText2D->string.set1Value(i, strListLines[i].toUtf8().constData());
	//			}
	//		}

	//		void SetFontSize(float size)
	//		{
	//			m_pFont->size.setValue(size);
	//		}

	//		void SetFontName(const QString& strFontName)
	//		{
	//			m_pFont->name.setValue(strFontName.toUtf8().constData());
	//		}

	//		void SetSpacing(float spacing)
	//		{
	//			m_pText2D->spacing.setValue(spacing);
	//		}

	//	private:
	//		SoSeparator* m_pLocalSep;
	//		//SoTranslation* m_pTranslation;
	//		SoFont* m_pFont;
	//		//SoBaseColor* m_pColor;
	//		SoText2* m_pText2D;
	//};

	class TLabel : public TShape
	{
	public:
		TLabel(SoSeparator* pRootParent,
			const SbVec3f& position = SbVec3f(0.0f, 0.0f, 0.0f),
			const QString& strLabel = QString());

		virtual ~TLabel() = default;

		static ShapeType getClassTypeId() { return ShapeType::label; }
		ShapeType getTypeId() const override { return getClassTypeId(); }

		void SetText(const QString& strText);
		void SetText(const QStringList& strListLines);

		void SetFontSize(float size)
		{
			m_pFont->size.setValue(size);
			UpdateBackground();
		}

		void SetFontName(const QString& strFontName)
		{
			assert(m_pFont);

			//m_pFont->name.setValue(strFontName.toUtf8().constData());
			m_pFont->name.setValue(TFontRegistry::resolve(strFontName.toUtf8().constData()));

			UpdateBackground();
		}

		void SetSpacing(float spacing)
		{
			m_pText3D->spacing.setValue(spacing);
			UpdateBackground();
		}

		void SetBackgroundColor(const SbColor& color)
		{
			m_pBgColor->rgb.setValue(color);
		}

		void SetTextColor(const SbColor& color)
		{
			m_pTextColor->rgb.setValue(color);
		}

		// --- Gestione dimensione fissa a schermo (Screen-Space) ---
		void SetFixedScreenSize(bool bFixed)
		{
			if (m_pModeSwitch)
				m_pModeSwitch->whichChild = bFixed ? 1 : 0;
		}

		bool IsFixedScreenSize() const
		{
			return m_pModeSwitch && (m_pModeSwitch->whichChild.getValue() == 1);
		}

		void SetScreenPixelSize(float pixelSize)
		{
			m_Size = pixelSize;
		}

		float GetScreenPixelSize() const
		{
			return m_Size;
		}

	private:
		SoSeparator* m_pLocalSep;
		SoSwitch* m_pModeSwitch;
		SoVRMLBillboard* m_pBillboard;
		SoCallback* m_pTransformCallback;

		SoBaseColor* m_pBgColor;
		SoCoordinate3* m_pBgCoords;
		SoFaceSet* m_pBgFaceSet;

		SoSeparator* m_pTextGroup;
		SoFont* m_pFont;
		SoBaseColor* m_pTextColor;
		SoText3* m_pText3D;

		float m_Size; // Dimensione in pixel sullo schermo quando in modalita' fissa

	private:
		void UpdateBackground();
		static void OnBillboardScreenMatrixCallback(void* pUserData, SoAction* pAction);
	};


	class TSphere : public TShape
	{
		public:
			TSphere(SoSeparator* pRoot, float Radius);

			static ShapeType getClassTypeId() { return ShapeType::sphere; }
			ShapeType getTypeId() const override { return getClassTypeId(); }

			float GetRadius();
			void SetRadius(float Radius);

		private:
			SoSphere *m_pSphere;
	};

	class TLine : public TShape
	{
		public:
			TLine(SoSeparator* pRoot, SbVec3f StartPt, SbVec3f EndPt);

			static ShapeType getClassTypeId() { return ShapeType::line; }
			ShapeType getTypeId() const override { return getClassTypeId(); }

			void SetLength(float Length);
			void SetPts(SbVec3f StartPt, SbVec3f EndPt);
			void SetThickness(float Thickness);

		protected:
			SbVec3f m_Pts[2];
			SoCoordinate3* m_pCoords;
		
	};

	class TAxes : public TShape
	{
		public:
			TAxes(SoSeparator* pRoot, float Len = 1.0);
			~TAxes();

			static ShapeType getClassTypeId() { return ShapeType::axes; }
			ShapeType getTypeId() const override { return getClassTypeId(); }


			void SetLength(float Length);
			void SetThickness(float Thickness);

			void Show(bool bShow) override;

		protected:
			TVecPtrShapes m_PtrLines;
	};

	class TPolyline : public TShape
	{
		public:
			TPolyline(SoSeparator* pRoot, TVecPts& Pts);

			static ShapeType getClassTypeId() { return ShapeType::polyline; }
			ShapeType getTypeId() const override { return getClassTypeId(); }

			void SetPoints(TVecPts& Pts);
			void SetThickness(float Thickness);

		protected:
			SoCoordinate3* m_pCoords;
			SoLineSet* m_pLineSet;
	};

	//class TMarker : public TShape
	//{
	//	public:
	//		TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath = QString(), float size = 1.0f);
	//		virtual ~TMarker() = default;

	//		static ShapeType getClassTypeId() { return ShapeType::marker; }
	//		ShapeType getTypeId() const override { return getClassTypeId(); }

	//		void LoadTextureFromFile(const QString& strPath);
	//		void LoadTextureFromSvgFile(const QString& strPath);
	//		void LoadTextureFromSvgFile(const QString& strPath, const QColor& Color);
	//		void LoadTextureFromSvgString(const QString& strSVG);

	//		void SetLabel(std::string strText );
	//		TLabel* GetLabel() const { assert(m_pLabel); return m_pLabel; }

	//		void Show(bool bShow);
	//		void ShowLabel(bool bShow);

	//		void SetPos(const SbVec3f& Pos) override;

	//	protected:
	//		SoTexture2* m_pTexture = nullptr;
	//		//SoText2* m_pText;
	//		TLabel* m_pLabel;
	//		float m_Size;


	//		bool LoadTexture(const QString& strPath, SoTexture2* pTextureNode);
	//		bool LoadAndRasterizeSvgFromFile(const std::string& filePath,
	//			int targetWidth, int targetHeight, std::vector<uint8_t>& outPixels);
	//		bool LoadAndRasterizeSvgFromString(const std::string& svgContent,
	//			int targetWidth, int targetHeight, std::vector<uint8_t>& outPixels);
	//		bool LoadRasterizeAndColorSvgFromFile(const std::string& filePath,
	//			int w, int h, const std::string& hexColor, std::vector<uint8_t>& outPixels);
	//};

	class TMarker : public TShape
	{
	public:
		TMarker(SoSeparator* pRoot, SbVec3f position,
			const QString& strImagePath = QString(), float size = 8.0f);
		virtual ~TMarker();

		static ShapeType getClassTypeId() { return ShapeType::marker; }
		ShapeType getTypeId() const override { return getClassTypeId(); }

		void LoadTextureFromFile(const QString& strPath);
		void LoadTextureFromSvgFile(const QString& strPath);
		void LoadTextureFromSvgFile(const QString& strPath, const QColor& Color);
		void LoadTextureFromSvgString(const QString& strSVG);

		void SetLabel(std::string strText);
		TLabel* GetLabel() const { assert(m_pLabel); return m_pLabel; }
		void Show(bool bShow) override;
		void ShowLabel(bool bShow) override;

		// SetPos ora usa direttamente TShape::SetPos(Pos), perché m_pLabel è figlia di m_pRoot!

	protected:
		//SoTexture2* m_pTexture = nullptr;
		//TLabel* m_pLabel = nullptr;
		//float m_Size; // Dimensione desiderata del marker in PIXEL (es. 32.0f)

		//SoScale* m_pScreenScale = nullptr;
		//
		////SoCallback* m_pScaleCallback = nullptr;
		////static void OnScreenScaleCallback(void* userData, SoAction* action);
		//SoCallback* m_pScaleCallback = nullptr;
		//static void OnScreenScaleCallback(void* userData, SoAction* action);

		SoTexture2* m_pTexture = nullptr;
		TLabel* m_pLabel = nullptr;
		float m_Size; // Dimensione esatta in PIXEL sullo schermo (es. 32.0f)

		SoCallback* m_pTransformCallback = nullptr;
		static void OnBillboardScreenMatrixCallback(void* userData, SoAction* action);


		bool LoadTexture(const QString& strPath, SoTexture2* pTextureNode);
		bool LoadAndRasterizeSvgFromFile(const std::string& filePath, int targetWidth, int targetHeight, std::vector<uint8_t>& outPixels);
		bool LoadAndRasterizeSvgFromString(const std::string& svgContent, int targetWidth, int targetHeight, std::vector<uint8_t>& outPixels);
		bool LoadRasterizeAndColorSvgFromFile(const std::string& filePath, int w, int h, const std::string& hexColor, std::vector<uint8_t>& outPixels);
	};

	
	class TPinnedMarker : public TShape
	{
		public:
			TPinnedMarker(SoSeparator* pRoot, SbVec3f position, float Offset,
				const QString& strImagePath, float size = 1.0f);

			~TPinnedMarker();

			void SetPos(const SbVec3f& Pos) override;
			void SetLabel(std::string strText) { assert(m_pMarker); m_pMarker->SetLabel(strText); }

			static ShapeType getClassTypeId() { return ShapeType::pinnedmarker; }
			ShapeType getTypeId() const override { return getClassTypeId(); }


			void SetBlinking(bool bBlink) override;

			inline void Show(bool bShow) override;
			void ShowLabel(bool bShow) override { assert(m_pMarker); m_pMarker->ShowLabel(bShow); }

			TLine* GetMast() const { assert(m_pMast); return m_pMast; }
			TMarker* GetMarker() const { assert(m_pMarker); return m_pMarker; }
			TLabel* GetLabel() const { assert(m_pMarker); return m_pMarker->GetLabel(); }

			inline void SetColor(const SbColor& Color) override;
			void SetThickness(float Thickness) { assert(m_pMast); m_pMast->SetThickness(Thickness); }

			void LoadTextureFromFile(const QString strPath) { assert(m_pMarker); m_pMarker->LoadTextureFromFile(strPath); }

		protected:
			float m_Offset;
			TLine* m_pMast;
			TMarker* m_pMarker;

	};

} // namespace maas



