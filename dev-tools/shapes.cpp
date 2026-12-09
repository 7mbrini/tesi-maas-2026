// Copyright (c) 2026 Francesco Settembrini

#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <fstream>
#include <sstream>

#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoSwitch.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoTexture2.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoFaceSet.h>
#include <Inventor/nodes/SoComplexity.h>
#include <Inventor/VRMLnodes/SoVRMLBillboard.h>
#include <Inventor/VRMLnodes/SoVRMLTransform.h>
#include <Inventor/nodes/SoTextureCoordinate2.h> 
#include <Inventor/nodes/SoFont.h>
#include <Inventor/nodes/SoText2.h>
#include <Inventor/nodes/SoText3.h>
#include <Inventor/nodes/SoDepthBuffer.h>
#include <Inventor/nodes/SoPolygonOffset.h>
#include <Inventor/nodes/SoTranslation.h>
#include <Inventor/nodes/SoBaseColor.h>
#include <Inventor/nodes/SoPolygonOffset.h>
#include <Inventor/nodes/SoBlinker.h>
#include <Inventor/sensors/SoTimerSensor.h>
#include <Inventor/nodes/SoShapeHints.h>
#include <Inventor/nodes/SoTexture2.h>

#include <Inventor/actions/SoSearchAction.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/SoPath.h>
#include <Inventor/elements/SoViewingMatrixElement.h>
#include <Inventor/elements/SoProjectionMatrixElement.h>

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


#include <Inventor/actions/SoAction.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/elements/SoModelMatrixElement.h>
#include <Inventor/elements/SoViewVolumeElement.h>
#include <Inventor/elements/SoViewportRegionElement.h>

#include <Inventor/actions/SoAction.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/elements/SoModelMatrixElement.h>
#include <Inventor/elements/SoViewingMatrixElement.h>
#include <Inventor/elements/SoProjectionMatrixElement.h>
#include <Inventor/elements/SoViewVolumeElement.h>
#include <Inventor/elements/SoViewportRegionElement.h>
#include <cmath>
	

#include <QString>
#include <QStringList>
#include <cassert>

// #define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h" 

#include <lunasvg.h>


#include "shapes.h"

#include "TFormInfo.h"


namespace maas {

	TShape::TShape(SoSeparator* pRootParent)
	{
		m_pMat = nullptr;
		m_pXf = nullptr;
		m_pBaseRoot = m_pRoot = nullptr;
		m_pSwitch = nullptr;
		m_pUserData = nullptr;

		m_pRootParent = pRootParent;
		assert(m_pRootParent);

		BuildTheShape(m_pRootParent);
	}

	TShape::~TShape()
	{
		if (m_pRootParent && m_pBaseRoot)
		{
			m_pRootParent->removeChild(m_pBaseRoot);
		}

		if (m_pBaseRoot)
		{
			m_pBaseRoot->setUserData(nullptr);
			m_pBaseRoot->unref();
			m_pBaseRoot = nullptr;
		}

		ClearUserData();
	}

	//void TShape::ClearUserData()
	//{
	//	if (m_pUserData)
	//	{
	//		delete m_pUserData;
	//		m_pUserData = nullptr;
	//	}
	//}

	void TShape::ClearUserData()
	{
		if (m_pBaseRoot)
		{
			m_pBaseRoot->setUserData(nullptr);
		}
		if (m_pUserData)
		{
			delete m_pUserData;
			m_pUserData = nullptr;
		}
	}

	void TShape::BuildTheShape(SoSeparator* pRootParent)
	{
		assert(pRootParent);

		m_pBaseRoot = new SoSeparator;
		assert(m_pBaseRoot);
		m_pBaseRoot->ref();
		m_pBaseRoot->setUserData(this);
		//m_pBaseRoot->renderCaching = SoSeparator::OFF;

		m_pMat = new SoMaterial;
		assert(m_pMat);
		m_pBaseRoot->addChild(m_pMat);
		//m_pMat->setOverride(true);

		m_pStyle = new SoDrawStyle;
		assert(m_pStyle);
		m_pBaseRoot->addChild(m_pStyle);
		//m_pStyle->setOverride(true);

		m_pXf = new SoTransform;
		assert(m_pXf);
		m_pBaseRoot->addChild(m_pXf);

		m_pSwitch = new SoSwitch;
		assert(m_pSwitch);
		m_pBaseRoot->addChild(m_pSwitch);
		//m_pSwitch->whichChild.setValue(SO_SWITCH_ALL);

		//m_pBlinker = new SoBlinker;
		//m_pBlinker->on = FALSE;
		//m_pBlinker->whichChild = 0;
		//m_pBlinker->speed = 2.0f;

		//m_pSwitch->addChild(m_pBlinker);

		m_pRoot = new SoSeparator;
		assert(m_pRoot);
		m_pSwitch->addChild(m_pRoot);
		//m_pRoot->renderCaching = SoSeparator::OFF;
		//m_pBlinker->addChild(m_pRoot);

		m_pBlinkTimer = new SoTimerSensor(TShape::OnBlinkTimerCallback, this);
		m_pBlinkTimer->setInterval(SbTime(1.0 / (2.0 * m_fBlinkRate))); // mezzo periodo (ON / OFF)


		pRootParent->addChild(m_pBaseRoot);
	}

	//void TLabel::OnBillboardScreenMatrixCallback(void* pUserData, SoAction* pAction)
	//{
	//	if (!pUserData || !pAction)
	//		return;

	//	// La callback interviene solo sulle azioni che attraversano lo state grafico
	//	if (!pAction->isOfType(SoGLRenderAction::getClassTypeId()) &&
	//		!pAction->isOfType(SoRayPickAction::getClassTypeId()) &&
	//		!pAction->isOfType(SoGetBoundingBoxAction::getClassTypeId()))
	//	{
	//		return;
	//	}

	//	TLabel* pThis = static_cast<TLabel*>(pUserData);
	//	SoState* pState = pAction->getState();
	//	if (!pState)
	//		return;

	//	// 1. Recupera il volume di vista, il viewport e la matrice modello corrente
	//	const SbViewVolume& viewVol = SoViewVolumeElement::get(pState);
	//	const SbViewportRegion& vpRegion = SoViewportRegionElement::get(pState);
	//	const SbMatrix& modelMat = SoModelMatrixElement::get(pState);

	//	// Origine dell'etichetta in coordinate mondo
	//	SbVec3f worldPos(0.0f, 0.0f, 0.0f);
	//	modelMat.multVecMatrix(worldPos, worldPos);

	//	// 2. Calcola la dimensione nel mondo di 1 pixel alla profondita' corrente
	//	const SbVec2s& vpSize = vpRegion.getViewportSizePixels();
	//	float vpHeight = static_cast<float>(vpSize[1]);
	//	if (vpHeight <= 0.0f)
	//		return;

	//	float worldUnitsPerPixel = viewVol.getWorldToScreenScale(worldPos, 1.0f) / vpHeight;
	//	if (worldUnitsPerPixel <= 0.0f)
	//		return;

	//	// 3. Calcola la scala affinche' 1 unita' di font corrisponda a m_Size pixel
	//	float fontSize = (pThis->m_pFont && pThis->m_pFont->size.getValue() > 0.0f)
	//		? pThis->m_pFont->size.getValue()
	//		: 1.0f;
	//	float scaleFactor = (pThis->m_Size * worldUnitsPerPixel) / fontSize;

	//	// 4. Costruisce la rotazione per guardare sempre la camera (Billboard)
	//	SbVec3f viewUp = viewVol.getViewUp();
	//	SbVec3f viewDir = viewVol.getProjectionDirection();
	//	SbVec3f viewRight = viewDir.cross(viewUp);

	//	SbRotation camRot = SbRotation::identity();
	//	if (viewRight.normalize() > 0.0f)
	//	{
	//		viewUp = viewRight.cross(viewDir);
	//		viewUp.normalize();
	//		SbVec3f viewZ = -viewDir;
	//		viewZ.normalize();

	//		SbMatrix rotMat(
	//			viewRight[0], viewRight[1], viewRight[2], 0.0f,
	//			viewUp[0], viewUp[1], viewUp[2], 0.0f,
	//			viewZ[0], viewZ[1], viewZ[2], 0.0f,
	//			0.0f, 0.0f, 0.0f, 1.0f
	//		);
	//		camRot = SbRotation(rotMat);
	//	}

	//	// Estrae rotazione e scala presenti nella modelMatrix per annullarle
	//	SbVec3f trans, scale;
	//	SbRotation rot, scaleOrient;
	//	modelMat.getTransform(trans, rot, scale, scaleOrient);

	//	SbMatrix billboardMat;
	//	billboardMat.setTransform(
	//		SbVec3f(0.0f, 0.0f, 0.0f),
	//		camRot * rot.inverse(),
	//		SbVec3f(
	//			scale[0] != 0.0f ? scaleFactor / scale[0] : scaleFactor,
	//			scale[1] != 0.0f ? scaleFactor / scale[1] : scaleFactor,
	//			scale[2] != 0.0f ? scaleFactor / scale[2] : scaleFactor
	//		)
	//	);

	//	// 5. Applica la matrice allo stato corrente di Coin3D
	//	SoModelMatrixElement::mult(pState, pThis->m_pTransformCallback, billboardMat);
	//}

	void TLabel::OnBillboardScreenMatrixCallback(void* userData, SoAction* action)
	{
		if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
			!action->isOfType(SoRayPickAction::getClassTypeId()))
		{
			return;
		}

		TLabel* pThis = static_cast<TLabel*>(userData);
		if (!pThis) return;

		SoState* state = action->getState();
		const SbMatrix& modelMat = SoModelMatrixElement::get(state);
		const SbMatrix& viewMat = SoViewingMatrixElement::get(state);
		const SbMatrix& projMat = SoProjectionMatrixElement::get(state);
		const SbViewVolume& vv = SoViewVolumeElement::get(state);
		const SbViewportRegion& vp = SoViewportRegionElement::get(state);

		short vpW = 0, vpH = 0;
		vp.getViewportSizePixels().getValue(vpW, vpH);
		if (vpW <= 0 || vpH <= 0) return;

		// 1. Posizione reale del centro della label nello spazio mondo
		SbVec3f worldPos;
		modelMat.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), worldPos);

		// 2. Estrai posizione e assi della camera nello spazio mondo
		SbMatrix invView = viewMat.inverse();
		SbVec3f camPos, camRight, camUp, camZ;
		invView.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), camPos);
		invView.multDirMatrix(SbVec3f(1.0f, 0.0f, 0.0f), camRight);
		invView.multDirMatrix(SbVec3f(0.0f, 1.0f, 0.0f), camUp);
		invView.multDirMatrix(SbVec3f(0.0f, 0.0f, 1.0f), camZ);
		camRight.normalize();
		camUp.normalize();
		camZ.normalize();

		// 3. Estrai projScaleY (= 1 / tan(fovY / 2))
		SbVec3f projUnitY;
		projMat.multDirMatrix(SbVec3f(0.0f, 1.0f, 0.0f), projUnitY);
		float px = 0.0f, projScaleY = 1.0f, pz = 0.0f;
		projUnitY.getValue(px, projScaleY, pz);
		if (std::abs(projScaleY) < 1e-6f) projScaleY = 1.0f;

		float S = 1.0f;
		if (vv.getProjectionType() == SbViewVolume::PERSPECTIVE)
		{
			float depth = (worldPos - camPos).dot(-camZ);
			if (depth <= 0.001f) depth = 0.001f;

			S = (2.0f * depth * pThis->m_Size) / (static_cast<float>(vpH) * std::abs(projScaleY));
		}
		else
		{
			S = (2.0f * pThis->m_Size) / (static_cast<float>(vpH) * std::abs(projScaleY));
		}

		// Normalizza rispetto alla dimensione base del font 3D affinche' m_Size corrisponda ai pixel reali
		float fontSize = (pThis->m_pFont && pThis->m_pFont->size.getValue() > 0.0f)
			? pThis->m_pFont->size.getValue()
			: 1.0f;
		S /= fontSize;

		// 4. Componi la nuova ModelMatrix
		float rx = 0.0f, ry = 0.0f, rz = 0.0f;
		float ux = 0.0f, uy = 0.0f, uz = 0.0f;
		float zx = 0.0f, zy = 0.0f, zz = 0.0f;
		float wx = 0.0f, wy = 0.0f, wz = 0.0f;

		(camRight * S).getValue(rx, ry, rz);
		(camUp * S).getValue(ux, uy, uz);
		(camZ * S).getValue(zx, zy, zz);
		worldPos.getValue(wx, wy, wz);

		SbMatrix billboardScreenMat(
			rx, ry, rz, 0.0f,
			ux, uy, uz, 0.0f,
			zx, zy, zz, 0.0f,
			wx, wy, wz, 1.0f
		);

		// 5. Applica la matrice allo stato corrente
		SoModelMatrixElement::set(state, pThis->m_pTransformCallback, billboardScreenMat);
	}

	void TShape::OnBlinkTimerCallback(void* data, SoSensor* /*sensor*/)
	{
		TShape* pThis = static_cast<TShape*>(data);
		if (!pThis || !pThis->m_bIsBlinking) return;

		pThis->m_bBlinkState = !pThis->m_bBlinkState;
		pThis->Show(pThis->m_bBlinkState);
	}


	//void TShape::SetBlinking(bool bBlink)
	//{
	//	//if (!m_pBlinker) return;

	//	//if (bBlink)
	//	//{
	//	//	m_pBlinker->on = TRUE;
	//	//}
	//	//else
	//	//{
	//	//	m_pBlinker->on = FALSE;
	//	//	m_pBlinker->whichChild = 0; // Ripristina sempre lo stato visibile allo spegnimento
	//	//}
	//	if (!m_pBlinker) return;

	//	if (bBlink)
	//	{
	//		m_pBlinker->on = TRUE;
	//		m_pBlinker->touch(); // Forza l'invalidazione della Display List dei nodi padri!
	//		if (m_pRootParent) {
	//			m_pRootParent->touch();
	//		}
	//	}
	//	else
	//	{
	//		m_pBlinker->on = FALSE;
	//		m_pBlinker->whichChild = 0;
	//		m_pBlinker->touch();
	//		if (m_pRootParent) {
	//			m_pRootParent->touch();
	//		}
	//	}
	//}

	//void TShape::SetBlinkRate(float rate)
	//{
	//	if (!m_pBlinker) return;

	//	// Evita valori negativi o nulli che bloccherebbero il timer di Coin3D
	//	if (rate > 0.0f)
	//	{
	//		m_pBlinker->speed = rate;
	//	}
	//}

	//bool TShape::IsBlinking() const
	//{
	//	return (m_pBlinker && m_pBlinker->on.getValue() == TRUE);
	//}

	//float TShape::GetBlinkRate() const
	//{
	//	return m_pBlinker ? m_pBlinker->speed.getValue() : 0.0f;
	//}

	void TShape::SetBlinking(bool bBlink)
	{
		if (!m_pBlinkTimer) return;

		m_bIsBlinking = bBlink;

		if (bBlink)
		{
			if (!m_pBlinkTimer->isScheduled())
			{
				m_bBlinkState = true;
				m_pBlinkTimer->schedule();
			}
		}
		else
		{
			if (m_pBlinkTimer->isScheduled())
			{
				m_pBlinkTimer->unschedule();
			}
			m_bBlinkState = true;
			Show(true); // Ripristina sempre lo stato visibile allo spegnimento
		}
	}

	void TShape::SetBlinkRate(float rate)
	{
		if (rate <= 0.0f || !m_pBlinkTimer) return;

		m_fBlinkRate = rate;
		m_pBlinkTimer->setInterval(SbTime(1.0 / (2.0 * static_cast<double>(m_fBlinkRate))));
	}

	void TShape::SetUserData(TUserTag *pUserData)
	{
		if (m_pUserData == pUserData) return; // Evita auto-assegnazione distruttiva
		ClearUserData();
		m_pUserData = pUserData;

/*
		if( m_pUserData ) delete m_pUserData;
		m_pUserData = pUserData;

		if (m_pRoot)
		{
			SoSearchAction searchAction;

			// Configurazione per cercare l'ultimo nodo in assoluto nella gerarchia
			searchAction.setType(SoNode::getClassTypeId());
			searchAction.setInterest(SoSearchAction::LAST);

			// Forza l'esplorazione completa per evitare che salti rami nascosti
			searchAction.setSearchingAll(TRUE);

			// Esecuzione dell'azione
			searchAction.apply(m_pRoot);

			// Estrazione del percorso (come avevi fatto tu all'inizio)
			SoPath* pPath = searchAction.getPath();

			if (pPath != nullptr)
			{
				SoNode* pTail = pPath->getTail();
				if (pTail != nullptr)
				{
					pTail->setUserData(m_pUserData);
				}
			}

		}
*/
	}


	SbColor TShape::GetColor()
	{
		assert(m_pMat);
		return m_pMat->diffuseColor[0];
	}

	void TShape::SetColor(const SbColor& Color)
	{
		assert(m_pMat);

		m_pMat->diffuseColor.setValue(Color);
	}

	SbVec3f TShape::GetPos()
	{
		assert(m_pXf);

		return m_pXf->translation.getValue();
	}

	void TShape::SetPos(const SbVec3f& Pos)
	{
		assert(m_pXf);

		m_pXf->translation.setValue(Pos);
	}

	void TShape::Show(bool bShow)
	{
		assert(m_pSwitch);

		m_pSwitch->whichChild = bShow ? SO_SWITCH_ALL : SO_SWITCH_NONE;
	}


	//TLabel::TLabel(SoSeparator* pRootParent, const SbVec3f& position, const QString& strLabel)
	//	: TShape(pRootParent)
	//{
	//	assert(m_pRoot);

	//	m_pLocalSep = new SoSeparator;
	//	m_pRoot->addChild(m_pLocalSep);

	//	SoPolygonOffset* pOffset = new SoPolygonOffset;
	//	pOffset->styles.setValue(SoPolygonOffset::FILLED);
	//	pOffset->factor.setValue(-1.0f);
	//	pOffset->units.setValue(1.0f);
	//	pOffset->on.setValue(SbBool(TRUE));
	//	m_pLocalSep->addChild(pOffset);

	//	m_pFont = new SoFont;
	//	m_pFont->name.setValue("Helvetica");
	//	m_pFont->size.setValue(18.0f);
	//	m_pLocalSep->addChild(m_pFont);

	//	m_pText2D = new SoText2;
	//	m_pText2D->justification.setValue(SoText2::CENTER);
	//	m_pText2D->spacing.setValue(1.1f);
	//	m_pLocalSep->addChild(m_pText2D);

	//	SetPos(position);
	//	SetText(strLabel);
	//}

	//TLabel::TLabel(SoSeparator* pRootParent, const SbVec3f& position, const QString& strLabel)
	//	: TShape(pRootParent)
	//{
	//	assert(m_pRoot);

	//	m_pLocalSep = new SoSeparator;
	//	m_pRoot->addChild(m_pLocalSep);

	//										// Billboard orientato sempre verso la camera su tutti gli assi
	//	m_pBillboard = new SoVRMLBillboard;
	//	m_pBillboard->axisOfRotation.setValue(0.0f, 0.0f, 0.0f);
	//	m_pLocalSep->addChild(m_pBillboard);

	//										// Evita ombreggiature sull'etichetta per massima leggibilita'
	//	SoLightModel* pLightModel = new SoLightModel;
	//	pLightModel->model.setValue(SoLightModel::BASE_COLOR);
	//	m_pBillboard->addChild(pLightModel);

	//										// Sfondo bianco opaco
	//	SoSeparator* pBgSep = new SoSeparator;
	//	m_pBillboard->addChild(pBgSep);

	//	m_pBgColor = new SoBaseColor;
	//	m_pBgColor->rgb.setValue(1.0f, 1.0f, 1.0f); // bianco
	//	pBgSep->addChild(m_pBgColor);

	//	m_pBgCoords = new SoCoordinate3;
	//	pBgSep->addChild(m_pBgCoords);

	//	m_pBgFaceSet = new SoFaceSet;
	//	m_pBgFaceSet->numVertices.setValue(0);
	//	pBgSep->addChild(m_pBgFaceSet);

	//										// Testo 3D nero
	//	m_pTextGroup = new SoSeparator;
	//	m_pBillboard->addChild(m_pTextGroup);
	//										// Leggero offset in Z per evitare
	//										// Z-fighting con sfondo e bordo
	//	SoTranslation* pZOffset = new SoTranslation;
	//	pZOffset->translation.setValue(0.0f, 0.0f, 0.01f);
	//	m_pTextGroup->addChild(pZOffset);

	//	m_pTextColor = new SoBaseColor;
	//	m_pTextColor->rgb.setValue(0.0f, 0.0f, 0.0f); // nero
	//	m_pTextGroup->addChild(m_pTextColor);

	//	m_pFont = new SoFont;
	//	//m_pFont->name.setValue("Verdana");
	//	//m_pFont->name.setValue("JetBrainsMono-MediumItalic.ttf");
	//	m_pFont->size.setValue(1.0f); // in unita' mondo 3D
	//	m_pTextGroup->addChild(m_pFont);

	//	m_pText3D = new SoText3;
	//	m_pText3D->justification.setValue(SoText3::CENTER);
	//	m_pText3D->spacing.setValue(1.1f);
	//	m_pText3D->parts.setValue(SoText3::FRONT);
	//	m_pTextGroup->addChild(m_pText3D);

	//	SetPos(position);
	//	SetText(strLabel);
	//}

	TLabel::TLabel(SoSeparator* pRootParent, const SbVec3f& position, const QString& strLabel)
		: TShape(pRootParent)
		, m_Size(16.0f) // Dimensione di default in PIXEL sullo schermo (es. 16.0f)
	{
		assert(m_pRoot);

		// Disabilita renderCaching perche' il ramo screen-space dipende dalla camera
		m_pRoot->renderCaching = SoSeparator::OFF;

		m_pLocalSep = new SoSeparator;
		m_pLocalSep->renderCaching = SoSeparator::OFF;
		m_pRoot->addChild(m_pLocalSep);

		// Switch per scegliere tra modalita' 3D scalabile (0) e dimensione fissa in pixel (1)
		m_pModeSwitch = new SoSwitch;
		m_pModeSwitch->whichChild = 1; // Default: 1 = dimensione fissa a schermo (metti 0 se preferisci 3D di default)
		m_pLocalSep->addChild(m_pModeSwitch);

		// =========================================================================
		// CONTENUTO GRAFICO CONDIVISO (Sfondo + Testo)
		// =========================================================================
		SoSeparator* pContentGroup = new SoSeparator;

		// Evita ombreggiature sull'etichetta per massima leggibilita'
		SoLightModel* pLightModel = new SoLightModel;
		pLightModel->model.setValue(SoLightModel::BASE_COLOR);
		pContentGroup->addChild(pLightModel);

		// Sfondo bianco opaco
		SoSeparator* pBgSep = new SoSeparator;
		pContentGroup->addChild(pBgSep);
		m_pBgColor = new SoBaseColor;
		m_pBgColor->rgb.setValue(1.0f, 1.0f, 1.0f); // bianco
		pBgSep->addChild(m_pBgColor);
		m_pBgCoords = new SoCoordinate3;
		pBgSep->addChild(m_pBgCoords);
		m_pBgFaceSet = new SoFaceSet;
		m_pBgFaceSet->numVertices.setValue(0);
		pBgSep->addChild(m_pBgFaceSet);

		// Testo 3D nero
		m_pTextGroup = new SoSeparator;
		pContentGroup->addChild(m_pTextGroup);

		// Leggero offset in Z per evitare Z-fighting con sfondo e bordo
		SoTranslation* pZOffset = new SoTranslation;
		pZOffset->translation.setValue(0.0f, 0.0f, 0.01f);
		m_pTextGroup->addChild(pZOffset);

		m_pTextColor = new SoBaseColor;
		m_pTextColor->rgb.setValue(0.0f, 0.0f, 0.0f); // nero
		m_pTextGroup->addChild(m_pTextColor);

		m_pFont = new SoFont;
		//m_pFont->name.setValue("Verdana");
		//m_pFont->name.setValue("JetBrainsMono-MediumItalic.ttf");
		m_pFont->size.setValue(1.0f); // in unita' mondo 3D
		m_pTextGroup->addChild(m_pFont);

		m_pText3D = new SoText3;
		m_pText3D->justification.setValue(SoText3::CENTER);
		m_pText3D->spacing.setValue(1.1f);
		m_pText3D->parts.setValue(SoText3::FRONT);
		m_pTextGroup->addChild(m_pText3D);

		// =========================================================================
		// RAMO 0: MODALITA' 3D STANDARD (SoVRMLBillboard)
		// =========================================================================
		m_pBillboard = new SoVRMLBillboard;
		m_pBillboard->axisOfRotation.setValue(0.0f, 0.0f, 0.0f);
		m_pBillboard->addChild(pContentGroup);
		m_pModeSwitch->addChild(m_pBillboard); // Indice 0

		// =========================================================================
		// RAMO 1: MODALITA' SCREEN-SPACE (Dimensioni fisse in pixel)
		// =========================================================================
		SoSeparator* pScreenSpaceSep = new SoSeparator;
		pScreenSpaceSep->renderCaching = SoSeparator::OFF;

		m_pTransformCallback = new SoCallback;
		m_pTransformCallback->setCallback(TLabel::OnBillboardScreenMatrixCallback, this);
		pScreenSpaceSep->addChild(m_pTransformCallback);

		pScreenSpaceSep->addChild(pContentGroup);
		m_pModeSwitch->addChild(pScreenSpaceSep); // Indice 1

		SetPos(position);
		SetText(strLabel);
	}

	
	void TLabel::UpdateBackground()
	{
		if (m_pText3D->string.getNum() == 0 ||
			(m_pText3D->string.getNum() == 1 && m_pText3D->string[0].getLength() == 0))
		{
			m_pBgFaceSet->numVertices.setValue(0);
			//m_pBorderLineSet->numVertices.sQetValue(0);
			return;
		}

		// Calcola il bounding box di Font + Text3
		SoGetBoundingBoxAction bboxAction(SbViewportRegion(100, 100));
		bboxAction.apply(m_pTextGroup);
		SbBox3f bbox = bboxAction.getBoundingBox();

		if (bbox.isEmpty())
		{
			m_pBgFaceSet->numVertices.setValue(0);
			//m_pBorderLineSet->numVertices.setValue(0);
			return;
		}

		SbVec3f minPt, maxPt;
		bbox.getBounds(minPt, maxPt);

		float width = maxPt[0] - minPt[0];
		float height = maxPt[1] - minPt[1];

		// Allarga il rettangolo del 10% delle dimensioni del testo (5% per lato)
		// Fallback minimo legato al font size nel caso di testo di 1 solo carattere molto stretto
		float minPad = m_pFont->size.getValue() * 0.10f;
		float padX = std::max(width * 0.05f, minPad);
		float padY = std::max(height * 0.05f, minPad);

		float x0 = minPt[0] - padX;
		float x1 = maxPt[0] + padX;
		float y0 = minPt[1] - padY;
		float y1 = maxPt[1] + padY;

		// 1. Rettangolo opaco di sfondo (Z = 0.0)
		m_pBgCoords->point.set1Value(0, SbVec3f(x0, y0, 0.0f));
		m_pBgCoords->point.set1Value(1, SbVec3f(x1, y0, 0.0f));
		m_pBgCoords->point.set1Value(2, SbVec3f(x1, y1, 0.0f));
		m_pBgCoords->point.set1Value(3, SbVec3f(x0, y1, 0.0f));
		m_pBgFaceSet->numVertices.setValue(4);

		//// 2. Bordo perimetrale chiuso (5 punti, leggermente avanzato a Z = 0.01)
		//m_pBorderCoords->point.set1Value(0, SbVec3f(x0, y0, 0.01f));
		//m_pBorderCoords->point.set1Value(1, SbVec3f(x1, y0, 0.01f));
		//m_pBorderCoords->point.set1Value(2, SbVec3f(x1, y1, 0.01f));
		//m_pBorderCoords->point.set1Value(3, SbVec3f(x0, y1, 0.01f));
		//m_pBorderCoords->point.set1Value(4, SbVec3f(x0, y0, 0.01f));
		//m_pBorderLineSet->numVertices.setValue(5);
	}

	void TLabel::SetText(const QString& strText)
	{
		if (strText.contains('\n'))
		{
			SetText(strText.split('\n'));
		}
		else
		{
			m_pText3D->string.set1Value(0, strText.toUtf8().constData());

			if (m_pText3D->string.getNum() > 1)
			{
				m_pText3D->string.deleteValues(1, -1);
			}
			UpdateBackground();
		}
	}

	void TLabel::SetText(const QStringList& strListLines)
	{
		m_pText3D->string.deleteValues(0, -1);

		for (int i = 0; i < strListLines.size(); ++i)
		{
			m_pText3D->string.set1Value(i, strListLines[i].toUtf8().constData());
		}
		UpdateBackground();
	}

	TSphere::TSphere(SoSeparator* pRoot, float Radius) : TShape(pRoot)
	{
		assert(pRoot);

		m_pSphere = new SoSphere;
		assert(m_pSphere);

		assert(m_pRoot);
		m_pRoot->addChild(m_pSphere);
		m_pSphere->radius.setValue(Radius);
	}

	float TSphere::GetRadius()
	{
		assert(m_pSphere);

		return m_pSphere->radius.getValue();
	}

	void TSphere::SetRadius(float Radius)
	{
		assert(m_pSphere);

		m_pSphere->radius.setValue(Radius);
	}

	TLine::TLine(SoSeparator* pRoot, SbVec3f StartPt, SbVec3f EndPt) : TShape(pRoot)
	{
		assert(pRoot);

		m_Pts[0] = StartPt;
		m_Pts[1] = EndPt;

		m_pCoords = new SoCoordinate3;
		assert(m_pCoords);
		m_pCoords->point.setValues(0,2,m_Pts);

		m_pRoot->addChild(m_pCoords);

		SoLineSet *pLineSet = new SoLineSet;
		assert(pLineSet);
		pLineSet->numVertices.set1Value(0,2);

		m_pRoot->addChild(pLineSet);

	}

	void TLine::SetPts(SbVec3f StartPt, SbVec3f EndPt)
	{
		assert(m_pCoords);

		m_Pts[0] =  StartPt;
		m_Pts[1] = EndPt;

		m_pCoords->point.setValues(0,2,m_Pts);
	}

	void TLine::SetLength(float Length)
	{
		SbVec3f Diff = m_Pts[1] - m_Pts[0];
		float Len = Diff.length();

		if(Len > 0 )
		{
			Diff /= Len;
			m_Pts[1] = m_Pts[0] + Diff * Length;

			m_pCoords->point.setValues(0,2,m_Pts);
		}
	}

	void TLine::SetThickness(float Thickness)
	{
		GetDrawStyle()->lineWidth.setValue(Thickness);
	}

	TAxes::TAxes(SoSeparator* pRoot, float Length) : TShape(pRoot)
	{
		assert(pRoot);

		{
			TLine *pLine = new TLine(pRoot, SbVec3f(0,0,0), SbVec3f(Length,0,0));
			assert(pLine);
			pLine->GetMaterial()->diffuseColor = SbColor(1,0,0);

			m_PtrLines.push_back(pLine);
		}
		{
			TLine* pLine = new TLine(pRoot, SbVec3f(0, 0, 0), SbVec3f(0, Length, 0));
			assert(pLine);
			pLine->GetMaterial()->diffuseColor = SbColor(0, 1, 0);

			m_PtrLines.push_back(pLine);
		}
		{
			TLine* pLine = new TLine(pRoot, SbVec3f(0, 0, 0), SbVec3f(0, 0, Length));
			assert(pLine);
			pLine->GetMaterial()->diffuseColor = SbColor(0, 0, 1);

			m_PtrLines.push_back(pLine);
		}
	}

	TAxes::~TAxes()
	{
		m_PtrLines.clear();
	}

	void TAxes::SetLength(float Length)
	{
		for( auto pLine : m_PtrLines )
		{
			dynamic_cast<TLine*>(pLine)->SetLength(Length);
		}
	}

	void TAxes::SetThickness(float Thickness)
	{
		for(auto pShape : m_PtrLines )
		{
			pShape->GetDrawStyle()->lineWidth.setValue(Thickness);
		}
	}

	void TAxes::Show(bool bShow)
	{
		for( auto pShape : m_PtrLines )
		{
			pShape->Show(bShow);
		}
	}

	TPolyline::TPolyline(SoSeparator* pRoot, TVecPts& Pts) : TShape(pRoot)
	{
		assert(pRoot);
		assert(m_pRoot);
		m_pCoords = nullptr;

		int nLen = Pts.size();

		if( nLen > 1 )
		{
			m_pCoords = new SoCoordinate3;
			assert(m_pCoords);
			m_pCoords->point.setValues(0, Pts.size(), (SbVec3f*) &Pts[0]);
			m_pRoot->addChild(m_pCoords);

			m_pLineSet = new SoLineSet;
			assert(m_pLineSet);
			m_pLineSet->numVertices.set1Value(0, Pts.size());

			m_pRoot->addChild(m_pLineSet);
		}
	}

	void TPolyline::SetPoints(TVecPts& Pts)
	{
		if( m_pCoords && m_pLineSet && Pts.size() > 1)
		{
			m_pCoords->point.setValues(0, Pts.size(), (SbVec3f*) &Pts[0]);
			m_pLineSet->numVertices.set1Value(0, Pts.size());
		}
	}

	void TPolyline::SetThickness(float Thickness)
	{
		GetDrawStyle()->lineWidth.setValue(Thickness);
	}


	//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
	//	: TShape(pRoot)
	//{
	//	assert(pRoot);
	//	assert(m_pRoot);

	//	m_Size = size;

	//	{
	//		SoSeparator* pRoot = new SoSeparator;
	//		m_pRoot->addChild(pRoot);

	//		SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
	//		assert(pBillboard);
	//		pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
	//		pRoot->addChild(pBillboard);
	//		//m_pTransform->addChild(pBillboard);
	//		//m_pBillboard = pBillboard;


	//		SoTexture2* pTexture = new SoTexture2;
	//		assert(pTexture);

	//		if ( !strImagePath.isEmpty() )
	//		{
	//			LoadTexture(strImagePath, pTexture);
	//		}

	//		pBillboard->addChild(pTexture);
	//		m_pTexture = pTexture;


	//		SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
	//		assert(pTexCoords);

	//		SbVec2f uvCoords[4] = {
	//			SbVec2f(0.0f, 1.0f),
	//			SbVec2f(1.0f, 1.0f),
	//			SbVec2f(1.0f, 0.0f),
	//			SbVec2f(0.0f, 0.0f)
	//		};

	//		pTexCoords->point.setValues(0, 4, uvCoords);
	//		pBillboard->addChild(pTexCoords);

	//		SoCoordinate3* pCoords = new SoCoordinate3;
	//		assert(pCoords);

	//		float halfSize = size / 2.0f;
	//		SbVec3f vertices[4] = {
	//			SbVec3f(-halfSize, -halfSize, 0.0f),
	//			SbVec3f(halfSize, -halfSize, 0.0f),
	//			SbVec3f(halfSize,  halfSize, 0.0f),
	//			SbVec3f(-halfSize,  halfSize, 0.0f)
	//		};
	//		pCoords->point.setValues(0, 4, vertices);
	//		pBillboard->addChild(pCoords);

	//		SoFaceSet* pFaceSet = new SoFaceSet;
	//		assert(pFaceSet);
	//		pFaceSet->numVertices.set1Value(0, 4);
	//		pBillboard->addChild(pFaceSet);
	//	}

	//	//{
	//	//	SoSeparator* pRoot = new SoSeparator;
	//	//	m_pRoot->addChild(pRoot);

	//	//	SoTranslation* pOffset = new SoTranslation;
	//	//	pOffset->translation.setValue(0.0f, 0.0, 0.55 * size);
	//	//	pRoot->addChild(pOffset);

	//	//	SoFont* pFont = new SoFont;
	//	//	pFont->name.setValue("Helvetica");
	//	//	pFont->size.setValue(24.0);
	//	//	pRoot->addChild(pFont);

	//	//	//SoBaseColor* textColor = new SoBaseColor;
	//	//	//textColor->rgb.setValue(0.0, 0.0, 1.0);
	//	//	//pTextGroup->addChild(textColor);
	//	//	//textColor->setOverride(true);
	//	//	//SoMaterial* pTextMaterial = new SoMaterial;
	//	//	//pTextMaterial->diffuseColor.setValue(0.0f, 0.0f, 1.0f); // Blu puro
	//	//	//pRoot->addChild(pTextMaterial);

	//	//	SoText2* pText = new SoText2;
	//	//	pRoot->addChild(pText);
	//	//	pText->justification.setValue(SoText2::CENTER);
	//	//	m_pText = pText;
	//	//}

	//	//m_pLabel = new TLabel(pRoot, SbVec3f(0, 0, 0.55 * size));
	//	m_pLabel = new TLabel(pRoot, SbVec3f(0.0, 0.0, 0.0));

	//	SetPos(position);
	//}

	//void TMarker::Show(bool bShow)
	//{
	//	TShape::Show(bShow);
	//}

	//void TMarker::ShowLabel(bool bShow)
	//{
	//	if (m_pLabel)
	//	{
	//		m_pLabel->Show(bShow);
	//	}
	//}

	//void TMarker::SetPos(const SbVec3f& Position)
	//{
	//	assert(m_pLabel);

	//	TShape::SetPos(Position);
	//	m_pLabel->SetPos(Position + SbVec3f(0, 0, 0.55 * m_Size));
	//}

	void TMarker::SetLabel(std::string strText)
	{
		assert(m_pLabel);

		m_pLabel->SetText(strText.c_str());
	}

	void TMarker::LoadTextureFromFile(const QString& strPath)
	{
		if( m_pTexture )
		{
			LoadTexture(strPath, m_pTexture);
		}
	}

	void TMarker::LoadTextureFromSvgFile(const QString& strSvgPath)
	{
		std::vector<uint8_t> pixelBuffer;
		int nSize = 128;

									// Chiamiamo la funzione lunasvg vista in precedenza
		if ( m_pTexture && LoadAndRasterizeSvgFromFile(strSvgPath.toStdString(), nSize, nSize, pixelBuffer))
		{
			//SoTexture2* pTexture = new SoTexture2();
			m_pTexture->image.setValue(SbVec2s(nSize, nSize), 4, pixelBuffer.data());
			m_pTexture->model.setValue(SoTexture2::REPLACE); // Mantiene i colori originali dell'SVG
			//m_pTexture->model.setValue(SoTexture2::CLAMP); // Mantiene i colori originali dell'SVG
			//pBillboard->addChild(pTexture);
		}
	}

	void TMarker::LoadTextureFromSvgFile(const QString& strSvgPath, const QColor& Color)
	{
		std::vector<uint8_t> pixelBuffer;
		int nSize = 128;

		if (m_pTexture && LoadRasterizeAndColorSvgFromFile(strSvgPath.toStdString(),
			nSize, nSize, Color.name().toStdString(), pixelBuffer))
		{
			m_pTexture->image.setValue(SbVec2s(nSize, nSize), 4, pixelBuffer.data());
			m_pTexture->model.setValue(SoTexture2::REPLACE); // Mantiene i colori originali dell'SVG
		}
	}


	void TMarker::LoadTextureFromSvgString(const QString& strSVG)
	{

	}

	bool TMarker::LoadAndRasterizeSvgFromFile(const std::string& strFilePath,
		int TargetWidth, int TargetHeight, std::vector<uint8_t>& OutPixels)
	{
		// 1. Carica il documento sfruttando la gestione automatica della memoria (RAII)
		auto document = lunasvg::Document::loadFromFile(strFilePath);
		if (!document) {
			std::cerr << "[Errore] Impossibile caricare il file SVG: " << strFilePath << std::endl;
			return false;
		}

		// 2. Alloca lo spazio per il buffer di pixel (4 byte per pixel: R, G, B, A)
		OutPixels.resize(TargetWidth * TargetHeight * 4);

		// 3. Renderizza l'immagine scalando matematicamente i vettori geometrici alla dimensione target
		auto bitmap = document->renderToBitmap(TargetWidth, TargetHeight);

		// 4. Copia i pixel grezzi generati all'interno del nostro vector standard
		std::memcpy(OutPixels.data(), bitmap.data(), bitmap.width() * bitmap.height() * 4);

		return true;
	}

	
	bool TMarker::LoadRasterizeAndColorSvgFromFile(const std::string& filePath,
		int w, int h, const std::string& hexColor, std::vector<uint8_t>& outPixels)
	{
		std::ifstream file(filePath);
		if (!file.is_open()) return false;

		std::stringstream buffer;
		buffer << file.rdbuf();
		std::string originalSvg = buffer.str();

		size_t xmlTag = originalSvg.find("?>");
		if (xmlTag != std::string::npos) {
			originalSvg = originalSvg.substr(xmlTag + 2);
		}

		// TRUCCO DEFINITIVO: Iniettiamo uno stile CSS globale con !important.
		// Questo forza LunaSVG a ricolorare sia i riempimenti (fill) che i bordi (stroke) 
		// di QUALSIASI tracciato interno, ignorando i colori nativi dell'icona QGIS.
		std::string cssOverride =
			"<svg xmlns=\"http://www.w3.org/2000/svg\">"
			"<style> * { fill: " + hexColor + " !important; stroke: " + hexColor + " !important; } </style>"
			+ originalSvg +
			"</svg>";

		auto document = lunasvg::Document::loadFromData(cssOverride);
		if (!document) return false;

		outPixels.resize(w * h * 4);
		auto bitmap = document->renderToBitmap(w, h);
		const uint8_t* rawData = bitmap.data();

		// HACK CANALI COLORE (RGBA -> BGRA):
		// Cicliamo sul buffer in RAM per invertire i canali Rosso (0) e Blu (2),
		// risolvendo alla radice il problema della scheda video che mostrava il rosso al posto del blu.
		for (int i = 0; i < w * h; ++i) {
			int idx = i * 4;
			outPixels[idx + 0] = rawData[idx + 2]; // Sposta il Blu nel canale Rosso di Coin3D
			outPixels[idx + 1] = rawData[idx + 1]; // Il Verde resta invariato
			outPixels[idx + 2] = rawData[idx + 0]; // Sposta il Rosso nel canale Blu di Coin3D
			outPixels[idx + 3] = rawData[idx + 3]; // L'Alpha (trasparenza) resta invariato
		}

		return true;
	}


	bool TMarker::LoadAndRasterizeSvgFromString(const std::string& strSvgContent,
		int TargetWidth, int TargetHeight, std::vector<uint8_t>& OutPixels)
	{
		// 1. Effettua il parsing del documento direttamente dalla stringa XML in RAM
		auto document = lunasvg::Document::loadFromData(strSvgContent);
		if (!document) {
			std::cerr << "[Errore] Impossibile decodificare l'SVG dalla memoria." << std::endl;
			return false;
		}

		// 2. Alloca lo spazio per il buffer di pixel (RGBA)
		OutPixels.resize(TargetWidth * TargetHeight * 4);

		// 3. Esegui il rendering alle dimensioni specificate
		auto bitmap = document->renderToBitmap(TargetWidth, TargetHeight);

		// 4. Copia i dati dei pixel nel vector C++
		std::memcpy(OutPixels.data(), bitmap.data(), bitmap.width() * bitmap.height() * 4);

		return true;
	}

	bool TMarker::LoadTexture(const QString& strPath, SoTexture2* pTextureNode)
	{
		assert(pTextureNode);

		int width = 0;
		int height = 0;
		int channels = 0;

		// Forza il caricamento in RGBA (4 canali) per supportare la trasparenza nativa dei PNG
		unsigned char* pData = stbi_load(strPath.toUtf8().constData(), &width, &height, &channels, 4);
		if (!pData)
		{
			return false;
		}

		pTextureNode->image.setValue(SbVec2s(width, height), 4, pData);
		stbi_image_free(pData);

		pTextureNode->wrapS.setValue(SoTexture2::CLAMP);
		pTextureNode->wrapT.setValue(SoTexture2::CLAMP);

		return true;
	}

	//void TMarker::OnScreenScaleCallback(void* userData, SoAction* action)
	//{
	//	// Aggiorna la scala sia durante il disegno che durante il click del mouse (RayPick)
	//	if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
	//		!action->isOfType(SoRayPickAction::getClassTypeId()))
	//	{
	//		return;
	//	}

	//	TMarker* pThis = static_cast<TMarker*>(userData);
	//	if (!pThis || !pThis->m_pScreenScale) return;

	//	SoState* state = action->getState();
	//	const SbViewVolume& vv = SoViewVolumeElement::get(state);
	//	const SbViewportRegion& vp = SoViewportRegionElement::get(state);
	//	const SbMatrix& modelMatrix = SoModelMatrixElement::get(state);

	//	// Centro del marker nel mondo 3D
	//	SbVec3f worldPos;
	//	modelMatrix.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), worldPos);

	//	// Frazione normalizzata (0..1) della viewport occupata da 1.0 unità mondo
	//	float normScale = vv.getWorldToScreenScale(worldPos, 1.0f);

	//	short vpW = 0, vpH = 0;
	//	vp.getViewportSizePixels().getValue(vpW, vpH);
	//	float minVpDim = static_cast<float>(vpW < vpH ? vpW : vpH);
	//	float pixelsPerWorldUnit = normScale * minVpDim;

	//	if (pixelsPerWorldUnit > 1e-6f)
	//	{
	//		// Dimensione in unità mondo corrispondente a m_Size pixel
	//		float finalScale = pThis->m_Size / pixelsPerWorldUnit;

	//		// Aggiorna il nodo SoScale solo se il valore è effettivamente cambiato
	//		float curX = 0.0f, curY = 0.0f, curZ = 0.0f;
	//		pThis->m_pScreenScale->scaleFactor.getValue().getValue(curX, curY, curZ);

	//		if (std::abs(curX - finalScale) > 1e-5f)
	//		{
	//			pThis->m_pScreenScale->scaleFactor.setValue(finalScale, finalScale, finalScale);
	//		}
	//	}
	//}

	//void TMarker::OnScreenScaleCallback(void* userData, SoAction* action)
	//{
	//	// Esegui sia durante il rendering che durante il ray-picking (click del mouse)
	//	if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
	//		!action->isOfType(SoRayPickAction::getClassTypeId()))
	//	{
	//		return;
	//	}

	//	TMarker* pThis = static_cast<TMarker*>(userData);
	//	if (!pThis) return;

	//	SoState* state = action->getState();
	//	const SbViewVolume& vv = SoViewVolumeElement::get(state);
	//	const SbViewportRegion& vp = SoViewportRegionElement::get(state);
	//	const SbMatrix& modelMatrix = SoModelMatrixElement::get(state);

	//	// Centro del marker nel mondo 3D
	//	SbVec3f worldPos;
	//	modelMatrix.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), worldPos);

	//	// Frazione normalizzata (0..1) della viewport occupata da 1.0 unità mondo
	//	float normScale = vv.getWorldToScreenScale(worldPos, 1.0f);

	//	short vpW = 0, vpH = 0;
	//	vp.getViewportSizePixels().getValue(vpW, vpH);
	//	float minVpDim = static_cast<float>(vpW < vpH ? vpW : vpH);
	//	float pixelsPerWorldUnit = normScale * minVpDim;

	//	if (pixelsPerWorldUnit > 1e-6f)
	//	{
	//		// Se per caso stai ancora passando size piccolo (es. 1.0 o 2.0) come prima,
	//		// assicuriamoci che sia in pixel (es. se < 5.0 usa un minimo visibile o passa 32.0f al costruttore!)
	//		float pixelSize = pThis->m_Size;
	//		float finalScale = pixelSize / pixelsPerWorldUnit;

	//		// Applica la scala DIRETTAMENTE alla ModelMatrix dello stato corrente
	//		// (essendo figli di m_pRoot che è un SoSeparator, lo stato viene ripristinato automaticamente all'uscita!)
	//		SoModelMatrixElement::scaleBy(state, pThis->m_pScaleCallback, SbVec3f(finalScale, finalScale, finalScale));
	//	}
	//}


//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	m_Size = size; // Espresso in PIXEL (es. 32.0f)
//
//	// 1. Callback + Scala costante in pixel (applicata sia al quad che alla TLabel!)
//	m_pScaleCallback = new SoCallback;
//	m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
//	m_pRoot->addChild(m_pScaleCallback);
//
//	m_pScreenScale = new SoScale;
//	m_pRoot->addChild(m_pScreenScale);
//
//	// 2. Ramo Icona (Billboard + Quad statico 1.0 x 1.0 cachabile in Display List)
//	{
//		SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
//		assert(pBillboard);
//		pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
//		m_pRoot->addChild(pBillboard);
//
//		// Separatore statico: Coin3D compila la Display List UNA sola volta
//		SoSeparator* pStaticQuadSep = new SoSeparator;
//		pBillboard->addChild(pStaticQuadSep);
//
//		SoTexture2* pTexture = new SoTexture2;
//		assert(pTexture);
//		if (!strImagePath.isEmpty())
//		{
//			LoadTexture(strImagePath, pTexture);
//		}
//		pStaticQuadSep->addChild(pTexture);
//		m_pTexture = pTexture;
//
//		SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//		assert(pTexCoords);
//		SbVec2f uvCoords [] = {
//			SbVec2f(0.0f, 1.0f),
//			SbVec2f(1.0f, 1.0f),
//			SbVec2f(1.0f, 0.0f),
//			SbVec2f(0.0f, 0.0f)
//		};
//		pTexCoords->point.setValues(0, 4, uvCoords);
//		pStaticQuadSep->addChild(pTexCoords);
//
//		SoCoordinate3* pCoords = new SoCoordinate3;
//		assert(pCoords);
//		// Quad normalizzato 1.0 x 1.0 -> occupato esattamente m_Size x m_Size pixel
//		float halfSize = 0.5f;
//		SbVec3f vertices [] = {
//			SbVec3f(-halfSize, -halfSize, 0.0f),
//			SbVec3f(halfSize, -halfSize, 0.0f),
//			SbVec3f(halfSize,  halfSize, 0.0f),
//			SbVec3f(-halfSize,  halfSize, 0.0f)
//		};
//		pCoords->point.setValues(0, 4, vertices);
//		pStaticQuadSep->addChild(pCoords);
//
//		SoFaceSet* pFaceSet = new SoFaceSet;
//		assert(pFaceSet);
//		pFaceSet->numVertices.set1Value(0, 4);
//		pStaticQuadSep->addChild(pFaceSet);
//	}
//
//	// 3. Ramo Label: attaccata a m_pRoot DOPO m_pScreenScale!
//	// In questo modo eredita automaticamente la scala in pixel e la posizione del marker.
//	// L'offset (0.0f, 0.0f, 0.65f) è relativo alla dimensione unitaria (1.0) del marker,
//	// quindi la label resta sempre a distanza costante in pixel sopra l'icona.
//	m_pLabel = new TLabel(m_pRoot, SbVec3f(0.0f, 0.0f, 0.65f));
//	m_pLabel->ClearUserData(); // Così cliccando sulla label il picking risale al TMarker / TPinnedMarker
//
//	// Imposta la proporzione del font della label rispetto al marker (es. 0.45 = 45% dell'altezza icona)
//	m_pLabel->SetFontSize(0.45f);
//
//	SetPos(position);
//}

	//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
	//	: TShape(pRoot)
	//{
	//	assert(pRoot);
	//	assert(m_pRoot);

	//	m_Size = size; // ATTENZIONE: ora deve essere in PIXEL (es. 32.0f o 48.0f)!

	//	// 1. Callback che scala la ModelMatrix corrente (m_pRoot è un SoSeparator, quindi fa push/pop automatico!)
	//	m_pScaleCallback = new SoCallback;
	//	m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
	//	m_pRoot->addChild(m_pScaleCallback);

	//	// 2. Ramo Icona (Billboard + Quad 1.0 x 1.0)
	//	{
	//		SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
	//		assert(pBillboard);
	//		pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
	//		m_pRoot->addChild(pBillboard);

	//		SoSeparator* pStaticQuadSep = new SoSeparator;
	//		pBillboard->addChild(pStaticQuadSep);

	//		SoTexture2* pTexture = new SoTexture2;
	//		assert(pTexture);
	//		if (!strImagePath.isEmpty())
	//		{
	//			LoadTexture(strImagePath, pTexture);
	//		}
	//		pStaticQuadSep->addChild(pTexture);
	//		m_pTexture = pTexture;

	//		SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
	//		assert(pTexCoords);
	//		pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
	//		pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
	//		pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
	//		pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
	//		pStaticQuadSep->addChild(pTexCoords);

	//		SoCoordinate3* pCoords = new SoCoordinate3;
	//		assert(pCoords);
	//		float halfSize = 0.5f;
	//		pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
	//		pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
	//		pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
	//		pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
	//		pStaticQuadSep->addChild(pCoords);

	//		SoFaceSet* pFaceSet = new SoFaceSet;
	//		assert(pFaceSet);
	//		pFaceSet->numVertices.set1Value(0, 4);
	//		pStaticQuadSep->addChild(pFaceSet);
	//	}

	//	// 3. Ramo Label (figlia di m_pRoot dopo m_pScaleCallback)
	//	m_pLabel = new TLabel(m_pRoot, SbVec3f(0.0f, 0.0f, 0.65f));
	//	m_pLabel->ClearUserData();
	//	m_pLabel->SetFontSize(0.45f);

	//	SetPos(position);
	//}

//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	// Disattiva la cache sul nodo radice per non congelare la scala dinamica nella Display List
//	m_pRoot->renderCaching = SoSeparator::OFF;
//	m_Size = size; // Espresso in pixel (es. 32.0f)
//
//	// 1. Billboard orientato sempre verso la camera (calcolato a scala 1.0)
//	SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
//	assert(pBillboard);
//	pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
//	m_pRoot->addChild(pBillboard);
//
//	// 2. Callback che applica la scala fissa in pixel alla ModelMatrix corrente
//	m_pScaleCallback = new SoCallback;
//	m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
//	//pBillboard->addChild(m_pScaleCallback);
//
//	// 3. Ramo Icona (dentro pBillboard, dopo la callback di scala)
//	{
//		SoSeparator* pStaticQuadSep = new SoSeparator;
//		pBillboard->addChild(pStaticQuadSep);
//
//		// 1. Disabilita il backface culling -> disegna sia FRONT che REAR
//		SoShapeHints* pHints = new SoShapeHints;
//		pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
//		pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE; // UNKNOWN_SHAPE_TYPE = doppia faccia (niente culling)
//		pStaticQuadSep->addChild(pHints);
//
//		SoTexture2* pTexture = new SoTexture2;
//		assert(pTexture);
//		pTexture->model.setValue(SoTexture2::REPLACE);
//		if (!strImagePath.isEmpty())
//		{
//			LoadTexture(strImagePath, pTexture);
//		}
//		pStaticQuadSep->addChild(pTexture);
//		// 2. Ignora l'illuminazione 3D e usa i colori puri della texture
//		m_pTexture = pTexture;
//		
//		SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//		assert(pTexCoords);
//		pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
//		pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
//		pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
//		pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
//		pStaticQuadSep->addChild(pTexCoords);
//
//		SoCoordinate3* pCoords = new SoCoordinate3;
//		assert(pCoords);
//		float halfSize = 0.5f;
//		pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
//		pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
//		pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
//		pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
//		pStaticQuadSep->addChild(pCoords);
//
//		SoFaceSet* pFaceSet = new SoFaceSet;
//		assert(pFaceSet);
//		pFaceSet->numVertices.set1Value(0, 4);
//		pStaticQuadSep->addChild(pFaceSet);
//	}
//
//	// 4. Ramo Label (usa un SoSeparator* intermedio richiesto dal costruttore di TLabel)
//	SoSeparator* pLabelParent = new SoSeparator;
//	pBillboard->addChild(pLabelParent);
//
//	m_pLabel = new TLabel(pLabelParent, SbVec3f(0.0f, 0.65f, 0.0f));
//	m_pLabel->ClearUserData();
//	m_pLabel->SetFontSize(0.45f);
//	m_pLabel->Show(true);
//
//	SetPos(position);
//}

//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	m_pRoot->renderCaching = SoSeparator::OFF;
//	m_Size = size; // Dimensione in PIXEL sullo schermo (es. 32.0f)
//
//	// 1. Billboard orientato verso la camera
//	SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
//	assert(pBillboard);
//	pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
//	m_pRoot->addChild(pBillboard);
//
//	// 2. Callback di scala in pixel: agisce su TUTTO ciò che segue dentro pBillboard!
//	m_pScaleCallback = new SoCallback;
//	m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
//	pBillboard->addChild(m_pScaleCallback);
//
//	// 3. Ramo Icona: NESSUN SoSeparator intermedio così eredita direttamente la ModelMatrix scalata!
//	SoShapeHints* pHints = new SoShapeHints;
//	pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
//	pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE; // Visibile front/rear
//	pBillboard->addChild(pHints);
//
//	SoTexture2* pTexture = new SoTexture2;
//	assert(pTexture);
//	pTexture->model.setValue(SoTexture2::REPLACE);
//	if (!strImagePath.isEmpty())
//	{
//		LoadTexture(strImagePath, pTexture);
//	}
//	pBillboard->addChild(pTexture);
//	m_pTexture = pTexture;
//
//	SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//	assert(pTexCoords);
//	pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
//	pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
//	pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
//	pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
//	pBillboard->addChild(pTexCoords);
//
//	SoCoordinate3* pCoords = new SoCoordinate3;
//	assert(pCoords);
//	float halfSize = 0.5f;
//	pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
//	pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
//	pBillboard->addChild(pCoords);
//
//	SoFaceSet* pFaceSet = new SoFaceSet;
//	assert(pFaceSet);
//	pFaceSet->numVertices.set1Value(0, 4);
//	pBillboard->addChild(pFaceSet);
//
//	// 4. Ramo Label (subito dopo, eredita la stessa identica scala in pixel)
//	SoSeparator* pLabelParent = new SoSeparator;
//	pLabelParent->renderCaching = SoSeparator::OFF;
//	pBillboard->addChild(pLabelParent);
//
//	m_pLabel = new TLabel(pLabelParent, SbVec3f(0.0f, 0.65f, 0.0f));
//	m_pLabel->ClearUserData();
//	m_pLabel->SetFontSize(0.45f);
//	m_pLabel->Show(true);
//
//	SetPos(position);
//}

//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	m_pRoot->renderCaching = SoSeparator::OFF;
//	m_Size = size; // Dimensione in PIXEL sullo schermo (es. 32.0f)
//
//	// 1. Callback + Nodo SoScale reale (scala il quad da 1x1m a N pixel in metri reali!)
//	//m_pScaleCallback = new SoCallback;
//	//m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
//	//m_pRoot->addChild(m_pScaleCallback);
//
//	m_pScreenScale = new SoScale;
//	float Scale = 1.0f;
//	m_pScreenScale->scaleFactor.setValue(Scale, Scale, Scale); // <--- 100 x 100 metri fissi!
//	m_pRoot->addChild(m_pScreenScale);
//
//	//m_pScreenScale = new SoScale;
//	//m_pRoot->addChild(m_pScreenScale);
//
//	// 2. Billboard orientato verso la camera
//	SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
//	assert(pBillboard);
//	pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
//	m_pRoot->addChild(pBillboard);
//
//	// 3. Quad texturizzato 1.0 x 1.0 (scalato da m_pScreenScale a m_Size pixel)
//	SoShapeHints* pHints = new SoShapeHints;
//	pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
//	pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE;
//	pBillboard->addChild(pHints);
//
//	SoTexture2* pTexture = new SoTexture2;
//	assert(pTexture);
//	pTexture->model.setValue(SoTexture2::REPLACE);
//	if (!strImagePath.isEmpty())
//	{
//		LoadTexture(strImagePath, pTexture);
//	}
//	pBillboard->addChild(pTexture);
//	m_pTexture = pTexture;
//
//	SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//	assert(pTexCoords);
//	pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
//	pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
//	pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
//	pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
//	pBillboard->addChild(pTexCoords);
//
//	SoCoordinate3* pCoords = new SoCoordinate3;
//	assert(pCoords);
//	float halfSize = 0.5f;
//	pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
//	pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
//	pBillboard->addChild(pCoords);
//
//	SoFaceSet* pFaceSet = new SoFaceSet;
//	assert(pFaceSet);
//	pFaceSet->numVertices.set1Value(0, 4);
//	pBillboard->addChild(pFaceSet);
//
//	// 4. Ramo Label (eredita m_pScreenScale e resta fissa in pixel sopra l'icona)
//	SoSeparator* pLabelParent = new SoSeparator;
//	pLabelParent->renderCaching = SoSeparator::OFF;
//	pBillboard->addChild(pLabelParent);
//
//	m_pLabel = new TLabel(pLabelParent, SbVec3f(0.0f, 0.65f, 0.0f));
//	m_pLabel->ClearUserData();
//	m_pLabel->SetFontSize(0.45f);
//	m_pLabel->Show(true);
//
//	SetPos(position);
//}


TMarker::~TMarker()
{
	if (m_pLabel)
	{
		delete m_pLabel;
		m_pLabel = nullptr;
	}
}

void TMarker::Show(bool bShow)
{
	TShape::Show(bShow);
}

void TMarker::ShowLabel(bool bShow)
{
	if (m_pLabel)
	{
		m_pLabel->Show(bShow);
	}
}

//void TMarker::OnScreenScaleCallback(void* userData, SoAction* action)
//{
//	if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
//		!action->isOfType(SoRayPickAction::getClassTypeId()))
//	{
//		return;
//	}
//
//	TMarker* pThis = static_cast<TMarker*>(userData);
//	if (!pThis || !pThis->m_pScreenScale) return;
//
//	SoState* state = action->getState();
//	const SbViewVolume& vv = SoViewVolumeElement::get(state);
//	const SbViewportRegion& vp = SoViewportRegionElement::get(state);
//	const SbMatrix& modelMatrix = SoModelMatrixElement::get(state);
//
//	// 1. Estrai SOLO la scala non uniforme dal SoTransform padre per correggere lo schiacciamento Z
//	SbVec3f parentTrans, parentScale;
//	SbRotation parentRot, parentScaleOrient;
//	modelMatrix.getTransform(parentTrans, parentRot, parentScale, parentScaleOrient);
//
//	float sx = 1.0f, sy = 1.0f, sz = 1.0f;
//	parentScale.getValue(sx, sy, sz);
//	sx = (std::abs(sx) > 1e-6f) ? std::abs(sx) : 1.0f;
//	sy = (std::abs(sy) > 1e-6f) ? std::abs(sy) : 1.0f;
//	sz = (std::abs(sz) > 1e-6f) ? std::abs(sz) : 1.0f;
//
//	// 2. Dimensioni della viewport in pixel
//	short vpW = 0, vpH = 0;
//	vp.getViewportSizePixels().getValue(vpW, vpH);
//	if (vpW <= 0 || vpH <= 0) return;
//
//	// 3. In Coin3D, SoViewVolumeElement::get(state) è GIA' trasformato nello spazio locale del nodo!
//	//    Quindi l'origine del marker è (0, 0, 0), NON parentTrans!
//	SbVec3f localOrigin(0.0f, 0.0f, 0.0f);
//	SbVec3f viewDir = vv.getProjectionDirection();
//	SbVec3f viewUp = vv.getViewUp();
//	SbVec3f screenRight = viewDir.cross(viewUp);
//	if (screenRight.normalize() < 1e-6f)
//	{
//		screenRight.setValue(1.0f, 0.0f, 0.0f);
//	}
//
//	SbVec3f scr0, scr1;
//	vv.projectToScreen(localOrigin, scr0);
//	vv.projectToScreen(localOrigin + screenRight, scr1);
//
//	float s0x = 0.0f, s0y = 0.0f, s0z = 0.0f;
//	float s1x = 0.0f, s1y = 0.0f, s1z = 0.0f;
//	scr0.getValue(s0x, s0y, s0z);
//	scr1.getValue(s1x, s1y, s1z);
//
//	// Distanza in pixel sullo schermo corrispondente a 1.0 unità locale
//	float dxPx = (s1x - s0x) * static_cast<float>(vpW);
//	float dyPx = (s1y - s0y) * static_cast<float>(vpH);
//	float pixelsPerLocalUnit = std::sqrt(dxPx * dxPx + dyPx * dyPx);
//
//	if (pixelsPerLocalUnit <= 1e-6f) return;
//
//	// 4. Scala in unità locali per ottenere esattamente m_Size pixel sullo schermo
//	float desiredLocalScale = pThis->m_Size / pixelsPerLocalUnit;
//
//	// 5. Compensa solo l'eventuale schiacciamento non uniforme su Y e Z del SoTransform padre
//	float finalScaleX = desiredLocalScale;
//	float finalScaleY = desiredLocalScale * (sx / sy);
//	float finalScaleZ = desiredLocalScale * (sx / sz);
//
//	float curX = 0.0f, curY = 0.0f, curZ = 0.0f;
//	pThis->m_pScreenScale->scaleFactor.getValue().getValue(curX, curY, curZ);
//
//	if (std::abs(curX - finalScaleX) > finalScaleX * 1e-4f ||
//		std::abs(curY - finalScaleY) > finalScaleY * 1e-4f ||
//		std::abs(curZ - finalScaleZ) > finalScaleZ * 1e-4f)
//	{
//		pThis->m_pScreenScale->scaleFactor.setValue(finalScaleX, finalScaleY, finalScaleZ);
//	}
//}
//
//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	m_pRoot->renderCaching = SoSeparator::OFF;
//	m_Size = size; // Dimensione desiderata in PIXEL sullo schermo (es. 32.0f)
//
//	// 1. Callback + Nodo SoScale (mantiene dimensione fissa in pixel e compensa la scala Z del padre)
//	m_pScaleCallback = new SoCallback;
//	m_pScaleCallback->setCallback(TMarker::OnScreenScaleCallback, this);
//	m_pRoot->addChild(m_pScaleCallback);
//
//	m_pScreenScale = new SoScale;
//	m_pRoot->addChild(m_pScreenScale);
//
//	// 2. Billboard orientato sempre verso la camera
//	SoVRMLBillboard* pBillboard = new SoVRMLBillboard;
//	assert(pBillboard);
//	pBillboard->axisOfRotation.setValue(SbVec3f(0.0f, 0.0f, 0.0f));
//	m_pRoot->addChild(pBillboard);
//
//	// 3. Quad texturizzato 1.0 x 1.0 (scalato da m_pScreenScale a m_Size pixel)
//	SoShapeHints* pHints = new SoShapeHints;
//	pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
//	pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE;
//	pBillboard->addChild(pHints);
//
//	SoTexture2* pTexture = new SoTexture2;
//	assert(pTexture);
//	pTexture->model.setValue(SoTexture2::REPLACE);
//	if (!strImagePath.isEmpty())
//	{
//		LoadTexture(strImagePath, pTexture);
//	}
//	pBillboard->addChild(pTexture);
//	m_pTexture = pTexture;
//
//	SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//	assert(pTexCoords);
//	pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
//	pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
//	pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
//	pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
//	pBillboard->addChild(pTexCoords);
//
//	SoCoordinate3* pCoords = new SoCoordinate3;
//	assert(pCoords);
//	float halfSize = 0.5f;
//	pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
//	pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
//	pBillboard->addChild(pCoords);
//
//	SoFaceSet* pFaceSet = new SoFaceSet;
//	assert(pFaceSet);
//	pFaceSet->numVertices.set1Value(0, 4);
//	pBillboard->addChild(pFaceSet);
//
//	// 4. Ramo Label (eredita m_pScreenScale e resta fissa in pixel sopra l'icona)
//	SoSeparator* pLabelParent = new SoSeparator;
//	pLabelParent->renderCaching = SoSeparator::OFF;
//	pBillboard->addChild(pLabelParent);
//
//	m_pLabel = new TLabel(pLabelParent, SbVec3f(0.0f, 0.65f, 0.0f));
//	m_pLabel->ClearUserData();
//	m_pLabel->SetFontSize(0.45f);
//	m_pLabel->Show(true);
//
//	SetPos(position);
//}


//void TMarker::OnBillboardScreenMatrixCallback(void* userData, SoAction* action)
//{
//	if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
//		!action->isOfType(SoRayPickAction::getClassTypeId()))
//	{
//		return;
//	}
//
//	TMarker* pThis = static_cast<TMarker*>(userData);
//	if (!pThis) return;
//
//	SoState* state = action->getState();
//	const SbMatrix& modelMat = SoModelMatrixElement::get(state);
//	const SbMatrix& viewMat = SoViewingMatrixElement::get(state);
//	const SbViewVolume& vv = SoViewVolumeElement::get(state);
//	const SbViewportRegion& vp = SoViewportRegionElement::get(state);
//
//	short vpW = 0, vpH = 0;
//	vp.getViewportSizePixels().getValue(vpW, vpH);
//	if (vpW <= 0 || vpH <= 0) return;
//
//	// 1. Posizione reale del centro del marker nello spazio mondo (già trasformata dal SoTransform padre!)
//	SbVec3f worldPos;
//	modelMat.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), worldPos);
//
//	// 2. Estrai gli assi della camera nello spazio mondo dall'inversa della ViewMatrix
//	SbMatrix invView = viewMat.inverse();
//	const float (*m)[4] = invView.getValue();
//	SbVec3f camRight(m[0][0], m[0][1], m[0][2]);
//	SbVec3f camUp(m[1][0], m[1][1], m[1][2]);
//	SbVec3f camZ(m[2][0], m[2][1], m[2][2]); // Punta verso l'osservatore
//	camRight.normalize();
//	camUp.normalize();
//	camZ.normalize();
//
//	// 3. Calcola quanti metri reali nello spazio mondo corrisponde 1 pixel alla profondità del marker
//	float worldHeightAtDepth = 1.0f;
//	if (vv.getProjectionType() == SbViewVolume::PERSPECTIVE)
//	{
//		// Distanza del marker lungo l'asse ottico della camera (-camZ)
//		SbVec3f camPos(m[3][0], m[3][1], m[3][2]);
//		float depth = (worldPos - camPos).dot(-camZ);
//		if (depth <= 0.001f) depth = 0.001f;
//
//		// Rapporto altezza frustum / distanza (pari a 2 * tan(fovY / 2))
//		worldHeightAtDepth = depth * (vv.getHeight() / vv.getNearDist());
//	}
//	else
//	{
//		worldHeightAtDepth = vv.getHeight();
//	}
//
//	float metersPerPixel = worldHeightAtDepth / static_cast<float>(vpH);
//	float S = pThis->m_Size * metersPerPixel; // Lato del marker in metri reali = m_Size pixel sullo schermo
//
//	// 4. Componi la nuova ModelMatrix:
//	//    - Righe 0, 1, 2: assi della camera scalati uniformemente per S (nessuno schiacciamento Z!)
//	//    - Riga 3: posizione worldPos del marker
//	SbMatrix billboardScreenMat(
//		camRight[0] * S, camRight[1] * S, camRight[2] * S, 0.0f,
//		camUp[0] * S, camUp[1] * S, camUp[2] * S, 0.0f,
//		camZ[0] * S, camZ[1] * S, camZ[2] * S, 0.0f,
//		worldPos[0], worldPos[1], worldPos[2], 1.0f
//	);
//
//	// 5. Imposta la matrice direttamente nello stato corrente (m_pRoot è un SoSeparator, quindi fa push/pop!)
//	SoModelMatrixElement::set(state, pThis->m_pTransformCallback, billboardScreenMat);
//}

//TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
//	: TShape(pRoot)
//{
//	assert(pRoot);
//	assert(m_pRoot);
//
//	m_pRoot->renderCaching = SoSeparator::OFF;
//	m_Size = size; // Dimensione esatta in PIXEL sullo schermo (es. 32.0f)
//
//	// 1. Callback che imposta la matrice Billboard + Scala costante in pixel
//	m_pTransformCallback = new SoCallback;
//	m_pTransformCallback->setCallback(TMarker::OnBillboardScreenMatrixCallback, this);
//	m_pRoot->addChild(m_pTransformCallback);
//
//	// 2. Quad statico 1.0 x 1.0 (cachabile in Display List!)
//	SoSeparator* pStaticQuadSep = new SoSeparator;
//	m_pRoot->addChild(pStaticQuadSep);
//
//	SoShapeHints* pHints = new SoShapeHints;
//	pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
//	pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE;
//	pStaticQuadSep->addChild(pHints);
//
//	SoTexture2* pTexture = new SoTexture2;
//	assert(pTexture);
//	pTexture->model.setValue(SoTexture2::REPLACE);
//	if (!strImagePath.isEmpty())
//	{
//		LoadTexture(strImagePath, pTexture);
//	}
//	pStaticQuadSep->addChild(pTexture);
//	m_pTexture = pTexture;
//
//	SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
//	assert(pTexCoords);
//	pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
//	pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
//	pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
//	pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
//	pStaticQuadSep->addChild(pTexCoords);
//
//	SoCoordinate3* pCoords = new SoCoordinate3;
//	assert(pCoords);
//	float halfSize = 0.5f;
//	pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
//	pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
//	pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
//	pStaticQuadSep->addChild(pCoords);
//
//	SoFaceSet* pFaceSet = new SoFaceSet;
//	assert(pFaceSet);
//	pFaceSet->numVertices.set1Value(0, 4);
//	pStaticQuadSep->addChild(pFaceSet);
//
//	// 3. Label associata: eredita la matrice ortogonale e scalata di m_pTransformCallback!
//	m_pLabel = new TLabel(m_pRoot, SbVec3f(0.0f, 0.65f, 0.0f));
//	m_pLabel->ClearUserData();
//	m_pLabel->SetFontSize(0.45f);
//	m_pLabel->Show(true);
//
//	SetPos(position);
//}

void TMarker::OnBillboardScreenMatrixCallback(void* userData, SoAction* action)
{
	if (!action->isOfType(SoGLRenderAction::getClassTypeId()) &&
		!action->isOfType(SoRayPickAction::getClassTypeId()))
	{
		return;
	}

	TMarker* pThis = static_cast<TMarker*>(userData);
	if (!pThis) return;

	SoState* state = action->getState();
	const SbMatrix& modelMat = SoModelMatrixElement::get(state);
	const SbMatrix& viewMat = SoViewingMatrixElement::get(state);
	const SbMatrix& projMat = SoProjectionMatrixElement::get(state);
	const SbViewVolume& vv = SoViewVolumeElement::get(state);
	const SbViewportRegion& vp = SoViewportRegionElement::get(state);

	short vpW = 0, vpH = 0;
	vp.getViewportSizePixels().getValue(vpW, vpH);
	if (vpW <= 0 || vpH <= 0) return;

	// 1. Posizione reale del centro del marker nello spazio mondo
	SbVec3f worldPos;
	modelMat.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), worldPos);

	// 2. Estrai posizione e assi della camera nello spazio mondo tramite multVecMatrix / multDirMatrix
	SbMatrix invView = viewMat.inverse();
	SbVec3f camPos, camRight, camUp, camZ;
	invView.multVecMatrix(SbVec3f(0.0f, 0.0f, 0.0f), camPos);
	invView.multDirMatrix(SbVec3f(1.0f, 0.0f, 0.0f), camRight);
	invView.multDirMatrix(SbVec3f(0.0f, 1.0f, 0.0f), camUp);
	invView.multDirMatrix(SbVec3f(0.0f, 0.0f, 1.0f), camZ);
	camRight.normalize();
	camUp.normalize();
	camZ.normalize();

	// 3. Estrai projScaleY (= 1 / tan(fovY / 2)) proiettando il vettore (0, 1, 0) con projMat
	SbVec3f projUnitY;
	projMat.multDirMatrix(SbVec3f(0.0f, 1.0f, 0.0f), projUnitY);
	float px = 0.0f, projScaleY = 1.0f, pz = 0.0f;
	projUnitY.getValue(px, projScaleY, pz);
	if (std::abs(projScaleY) < 1e-6f) projScaleY = 1.0f;

	float S = 1.0f;
	if (vv.getProjectionType() == SbViewVolume::PERSPECTIVE)
	{
		float depth = (worldPos - camPos).dot(-camZ);
		if (depth <= 0.001f) depth = 0.001f;

		S = (2.0f * depth * pThis->m_Size) / (static_cast<float>(vpH) * std::abs(projScaleY));
	}
	else
	{
		S = (2.0f * pThis->m_Size) / (static_cast<float>(vpH) * std::abs(projScaleY));
	}

	// 4. Componi la nuova ModelMatrix usando i metodi puliti di SbMatrix (zero indici!)
	float rx = 0.0f, ry = 0.0f, rz = 0.0f;
	float ux = 0.0f, uy = 0.0f, uz = 0.0f;
	float zx = 0.0f, zy = 0.0f, zz = 0.0f;
	float wx = 0.0f, wy = 0.0f, wz = 0.0f;

	(camRight * S).getValue(rx, ry, rz);
	(camUp * S).getValue(ux, uy, uz);
	(camZ * S).getValue(zx, zy, zz);
	worldPos.getValue(wx, wy, wz);

	SbMatrix billboardScreenMat(
		rx, ry, rz, 0.0f,
		ux, uy, uz, 0.0f,
		zx, zy, zz, 0.0f,
		wx, wy, wz, 1.0f
	);

	// 5. Applica la matrice allo stato corrente
	SoModelMatrixElement::set(state, pThis->m_pTransformCallback, billboardScreenMat);
}


TMarker::TMarker(SoSeparator* pRoot, SbVec3f position, const QString& strImagePath, float size)
	: TShape(pRoot)
{
	assert(pRoot);
	assert(m_pRoot);

	m_pRoot->renderCaching = SoSeparator::OFF;
	m_Size = size; // Dimensione esatta in PIXEL sullo schermo (es. 32.0f)
	//m_Size = 35.0f;

	// =========================================================================
	// RAMO 1: ICONA (Isolata in un proprio SoSeparator -> subisce solo lei la scala in pixel!)
	// =========================================================================
	SoSeparator* pIconSep = new SoSeparator;
	pIconSep->renderCaching = SoSeparator::OFF;
	m_pRoot->addChild(pIconSep);

	m_pTransformCallback = new SoCallback;
	m_pTransformCallback->setCallback(TMarker::OnBillboardScreenMatrixCallback, this);
	pIconSep->addChild(m_pTransformCallback);

	SoSeparator* pStaticQuadSep = new SoSeparator;
	pIconSep->addChild(pStaticQuadSep);

	SoShapeHints* pHints = new SoShapeHints;
	pHints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
	pHints->shapeType = SoShapeHints::UNKNOWN_SHAPE_TYPE;
	pStaticQuadSep->addChild(pHints);

	SoTexture2* pTexture = new SoTexture2;
	assert(pTexture);
	pTexture->model.setValue(SoTexture2::REPLACE);
	if (!strImagePath.isEmpty())
	{
		LoadTexture(strImagePath, pTexture);
	}
	pStaticQuadSep->addChild(pTexture);
	m_pTexture = pTexture;

	SoTextureCoordinate2* pTexCoords = new SoTextureCoordinate2;
	assert(pTexCoords);
	pTexCoords->point.set1Value(0, SbVec2f(0.0f, 1.0f));
	pTexCoords->point.set1Value(1, SbVec2f(1.0f, 1.0f));
	pTexCoords->point.set1Value(2, SbVec2f(1.0f, 0.0f));
	pTexCoords->point.set1Value(3, SbVec2f(0.0f, 0.0f));
	pStaticQuadSep->addChild(pTexCoords);

	SoCoordinate3* pCoords = new SoCoordinate3;
	assert(pCoords);
	float halfSize = 0.5f;
	pCoords->point.set1Value(0, SbVec3f(-halfSize, -halfSize, 0.0f));
	pCoords->point.set1Value(1, SbVec3f(halfSize, -halfSize, 0.0f));
	pCoords->point.set1Value(2, SbVec3f(halfSize, halfSize, 0.0f));
	pCoords->point.set1Value(3, SbVec3f(-halfSize, halfSize, 0.0f));
	pStaticQuadSep->addChild(pCoords);

	SoFaceSet* pFaceSet = new SoFaceSet;
	assert(pFaceSet);
	pFaceSet->numVertices.set1Value(0, 4);
	pStaticQuadSep->addChild(pFaceSet);

											// Separatore pLabelSep per isolare
											// Label dalla callback della texture!
	SoSeparator* pLabelSep = new SoSeparator;
	m_pRoot->addChild(pLabelSep);

	//m_pLabel = new TLabel(pLabelSep, SbVec3f(0.0f, 0.0f, 0.55f));
	m_pLabel = new TLabel(pLabelSep, SbVec3f(0.0f, 0.0f, size*0.25f));
	m_pLabel->ClearUserData();
	//m_pLabel->Show(true);
	m_pLabel->Show(false);

	SetPos(position);
}


	TPinnedMarker::TPinnedMarker(SoSeparator* pRoot, SbVec3f Pos, float Offset,
		const QString& strImagePath, float Size) : TShape(pRoot)
	{
		//assert(pRoot);

		//m_Offset = Offset;

		////m_pMarker = new TMarker(pRoot, Pos + SbVec3f(0, 0, Offset), strImagePath, Size);
		//m_pMarker = new TMarker(pRoot, SbVec3f(0, 0, Offset), strImagePath, Size);
		//assert(m_pMarker);

		////m_pMast= new TLine(pRoot, Pos, Pos + SbVec3f(0, 0, Offset));
		//m_pMast= new TLine(pRoot, SbVec3f(0,0,0), SbVec3f(0, 0, Offset));
		//assert(m_pMast);

		////m_pMarker->SetPos(Pos);
		////m_pMast->SetPos(Pos);

		//SetPos(Pos);
		assert(pRoot);
		assert(m_pRoot);
		m_Offset = Offset;

		// Passiamo m_pRoot (il nodo interno di TPinnedMarker), NON pRoot!
		m_pMarker = new TMarker(m_pRoot, SbVec3f(0, 0, Offset), strImagePath, Size);
		assert(m_pMarker);
		m_pMarker->ClearUserData(); // opzionale: m_pBaseRoot->setUserData(nullptr) così il click risale al TPinnedMarker

		m_pMast = new TLine(m_pRoot, SbVec3f(0, 0, 0), SbVec3f(0, 0, Offset));
		assert(m_pMast);
		m_pMast->ClearUserData();

		SetPos(Pos);
	}

	TPinnedMarker::~TPinnedMarker()
	{
		if (m_pMast) delete m_pMast;
		if( m_pMarker ) delete m_pMarker;
	}

	inline void TPinnedMarker::Show(bool bShow)
	{
		assert(m_pMast);
		assert(m_pMarker);

		TShape::Show(bShow);
		m_pMast->Show(bShow);
		m_pMarker->Show(bShow);
	}


	void TPinnedMarker::SetPos(const SbVec3f& Pos)
	{
		assert(m_pMast);
		assert(m_pMarker);

		m_pMast->SetPos(Pos);
		m_pMarker->SetPos(Pos + SbVec3f(0,0,m_Offset));
	}

	void TPinnedMarker::SetColor(const SbColor& Color)
	{
		assert(m_pMast);
		assert(m_pMarker);

		m_pMast->SetColor(Color);
		m_pMarker->GetLabel()->SetColor(Color);
	}

	void TPinnedMarker::SetBlinking(bool bBlink)
	{
		assert(m_pMarker);

		TShape::SetBlinking(bBlink);

		m_pMarker->SetBlinking(bBlink);
	}

} // namespace maas
