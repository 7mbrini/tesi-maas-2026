// Copyright (c) 2026 Francesco Settembrini

#include <QPoint>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QtWidgets/QVBoxLayout>
#include <QCoreApplication>

#include <Inventor/SbLine.h>
#include <Inventor/SbViewportRegion.h>
#include <Inventor/SoPickedPoint.h>
#include <Inventor/SoSceneManager.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoSwitch.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoLightModel.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoEnvironment.h>
#include <Inventor/nodes/SoCallback.h>
#include <Inventor/nodes/SoSelection.h>
#include <Inventor/nodes/SoEventCallback.h>
#include <Inventor/nodes/SoCamera.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoOrthographicCamera.h>
#include <Inventor/sensors/SoNodeSensor.h>
#include <Inventor/events/SoMouseButtonEvent.h>
#include <Inventor/actions/SoRayPickAction.h>
#include <Inventor/Qt/viewers/SoQtExaminerViewer.h>

#include <iostream>
#include <format>

#include <windows.h>
#include <GL/gl.h>

#include "layers.h"
#include "T3DViewer.h"
#include "TFormInfo.h"



namespace maas {
                                            // Funzione callback che mantiene l'asse Z
                                            // della camera del viewer sempre verso l'alto
    void T3DViewer::keepZUpAndBoundsCallback(void* data, SoSensor* /*sensor*/)
    {
        TCameraConstraints* pCnsts = static_cast<TCameraConstraints*>(data);
        if (!pCnsts || !pCnsts->camera || (!pCnsts->bZUpEnabled && !pCnsts->bBoundsEnabled))
        {
            return;
        }

        SoCamera* pCamera = pCnsts->camera;

                                            // Controllo limiti Bounding Box
        if (pCnsts->bBoundsEnabled && !pCnsts->bounds.isEmpty())
        {
            SbVec3f pos = pCamera->position.getValue();
            const SbVec3f& minB = pCnsts->bounds.getMin();
            const SbVec3f& maxB = pCnsts->bounds.getMax();

            SbVec3f clampedPos(
                SbClamp(pos[0], minB[0], maxB[0]),
                SbClamp(pos[1], minB[1], maxB[1]),
                SbClamp(pos[2], minB[2], maxB[2])
            );
                                            // Aggiorna solo se necessario
                                            // per evitare cicli inutili del sensore
            if (!clampedPos.equals(pos, 1e-5f))
            {
                pCamera->position.setValue(clampedPos);
            }
        }
                                            // Controllo orientamento Z-Up
        if( pCnsts->bZUpEnabled )
        {
            SbVec3f viewDir;
            pCamera->orientation.getValue().multVec(SbVec3f(0.0f, 0.0f, -1.0f), viewDir);

            SbVec3f zUp(0.0f, 0.0f, 1.0f);
            if (fabs(viewDir.dot(zUp)) > 0.999f) return;

            SbVec3f right = viewDir.cross(zUp);
            right.normalize();
            SbVec3f correctedUp = right.cross(viewDir);
            correctedUp.normalize();

            SbMatrix rotMat(
                right[0], right[1], right[2], 0.0f,
                correctedUp[0], correctedUp[1], correctedUp[2], 0.0f,
                -viewDir[0], -viewDir[1], -viewDir[2], 0.0f,
                0.0f, 0.0f, 0.0f, 1.0f
            );

            SbRotation newRot(rotMat);
            if (!newRot.equals(pCamera->orientation.getValue(), 1e-5f))
            {
                pCamera->orientation.setValue(newRot);
            }
        }
    }

    TCameraSlerp::TCameraSlerp(QObject* parent) : QObject(parent)
    {
        m_timer = new QTimer(this);
        m_pCamera = nullptr;
        m_currentStep = 0;
        m_totalSteps = 1;

        connect(m_timer, &QTimer::timeout, this, &TCameraSlerp::onStep);
    }

    void TCameraSlerp::SetSlerp(SoCamera* pCamera, const TCameraInfo& Target, int nSteps)
    {
                                            // Stoppa e resetta un'eventuale animazione in corso
        Stop();

        m_pCamera = pCamera;
        m_target = Target;
        m_totalSteps = (nSteps > 0) ? nSteps : 1;
    }

    void TCameraSlerp::Start()
    {
        if (!m_pCamera) return;

                                            // Resetta eventuale esecuzione precedente
        if (m_timer->isActive()) {
            m_timer->stop();
        }
        m_currentStep = 0;

                                            // Cattura l'assetto di partenza (posizione + orientamento)
        m_startPos = m_pCamera->position.getValue();
        m_startRot = m_pCamera->orientation.getValue();
        m_startFocal = m_pCamera->focalDistance.getValue();

        emit started();
        m_timer->start(16);
    }

    void TCameraSlerp::Stop()
    {
        bool wasRunning = m_timer->isActive();
        m_timer->stop();
        m_currentStep = 0;

        if (wasRunning)
        {
            emit finished();
        }
    }

    bool TCameraSlerp::IsRunning() const
    {
        return m_timer->isActive();
    }

    void TCameraSlerp::onStep()
    {
        if (!m_pCamera)
        {
            Stop();
            return;
        }

        m_currentStep++;

        float t = static_cast<float>(m_currentStep) / static_cast<float>(m_totalSteps);
        if (t > 1.0f) t = 1.0f;

                                            // Smoothstep per movimento fluido
        float tSmooth = t * t * (3.0f - 2.0f * t);

                                            // Calcolo solo dell'assetto intermedio
        SbVec3f currentPos = m_startPos + (m_target.Position - m_startPos) * tSmooth;
        SbRotation currentRot = SbRotation::slerp(m_startRot, m_target.Orientation, tSmooth);
        float currentFocal = m_startFocal + (m_target.FocalDistance - m_startFocal) * tSmooth;

                                            // Aggiornamento camera Coin3D
        m_pCamera->position.setValue(currentPos);
        m_pCamera->orientation.setValue(currentRot);
        m_pCamera->focalDistance.setValue(currentFocal);

                                            // Fine animazione: stop e reset
        if (m_currentStep >= m_totalSteps)
        {
            Stop();
        }
    }

    void T3DViewer::sceneEventCallback(void* userData, SoEventCallback* eventCB)
    {
        const SoEvent* ev = eventCB->getEvent();

        if (SoMouseButtonEvent::isButtonPressEvent(ev, SoMouseButtonEvent::BUTTON1))
        {
            //QWidget* pWidget = static_cast<QWidget*>(userData);
            T3DViewer *pWidget = static_cast<T3DViewer*>(userData);

            if (pWidget) {
                const SbVec2s& mousePos = ev->getPosition();

                int mouseX = static_cast<int>(mousePos[0]);
                int mouseY = static_cast<int>(mousePos[1]);

                Qt::KeyboardModifiers modifiers = Qt::NoModifier;
                if (ev->wasCtrlDown())  modifiers |= Qt::ControlModifier;
                if (ev->wasShiftDown()) modifiers |= Qt::ShiftModifier;
                if (ev->wasAltDown())   modifiers |= Qt::AltModifier;

                QMouseEvent mouseEvent(
                    QEvent::MouseButtonPress,
                    QPoint(mouseX, mouseY),
                    Qt::LeftButton,
                    Qt::LeftButton,
                    modifiers
                );

                // Spedisce l'evento in modo sincrono e immediato a Qt
                //QCoreApplication::sendEvent(pWidget, &mouseEvent);
                pWidget->ViewerMousePressEvent(&mouseEvent);

                eventCB->setHandled();
            }
        }
    }

                                            // callback per la gestione "custom" del FOG
    void T3DViewer::MyOpenGLFogCallback(void* userData, SoAction* action)
    {
        if (action->isOfType(SoGLRenderAction::getClassTypeId()))
        {
            T3DViewer* pT3DViewer = reinterpret_cast<T3DViewer*>(userData);
            if (!pT3DViewer) return;

                                            // Se l'utente disattiva la nebbia
                                            // tramite l'interruttore logico
            if (!pT3DViewer->m_bFogActive)
            {
                glDisable(GL_FOG);
                return;
            }

                                            // Abilitiamo la nebbia hardware (OpenGL)
            glEnable(GL_FOG);
            glFogi(GL_FOG_MODE, GL_LINEAR);

                                            // Per una maggiore realismo il colore del Fog
                                            // dovrebbe essere uguale a quello dello sfondo
            float r, g, b;
            pT3DViewer->m_BackgroundColor.getValue(r, g, b);

                                            // OpenGL richiede 4 canali (RGBA)
            float myCustomFogColor[4] = { r, g, b, 1.0f };

                                            // Invia il colore direttamente alla GPU
            glFogfv(GL_FOG_COLOR, myCustomFogColor);

                                            // Iniezione delle distanze dal T3DViewer
            glFogf(GL_FOG_START, pT3DViewer->m_StartFogDist);
            glFogf(GL_FOG_END, pT3DViewer->m_EndFogDist);

            glHint(GL_FOG_HINT, GL_NICEST);
        }
    }

    T3DViewer *g_p3DViewer = nullptr;

    T3DViewer::T3DViewer(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
    {
        m_pViewer = nullptr;
        m_pBaseRoot = nullptr;
        m_pRoot = nullptr;
        m_BackgroundColor = SbColor(0,0,0);
        m_StartFogDist = 50000.0;
        m_EndFogDist = 60000.0;
        m_bFogActive = false;

        BuildTheScene();
        BuildTheViewer();


        SoCamera* pCamera = GetCamera();
        assert(pCamera);
        m_pCameraSensor = new SoNodeSensor();
        //m_pCameraSensor->attach(pCamera);
        m_CameraConstraints.camera = pCamera;


        assert(m_pViewer);
        m_pCameraSlerp = new TCameraSlerp(this);

        connect(m_pCameraSlerp, &TCameraSlerp::finished, this, &T3DViewer::onCameraSlerpFinished);
    }

    T3DViewer::~T3DViewer()
    {
        if (m_pCameraSensor)
        {
            m_pCameraSensor->detach();
            delete m_pCameraSensor;
            m_pCameraSensor = nullptr;
        }

        if (m_pViewer)
        {
            m_pViewer->setSceneGraph(nullptr);
            delete m_pViewer;
        }

        if (m_pBaseRoot )
        {
            m_pBaseRoot->removeAllChildren();
            m_pBaseRoot->unref();
        }
    }

    void T3DViewer::onCameraSlerpFinished()
    {
        if (m_pViewer)
        {
            m_pViewer->saveHomePosition();
        }
    }

    void T3DViewer::EnableCameraZUp(bool bEnabled)
    {
        m_CameraConstraints.bZUpEnabled = bEnabled;
        SetCameraConstraints(m_CameraConstraints);
    }

    void T3DViewer::EnableCameraBounds(bool bEnabled)
    {
        m_CameraConstraints.bBoundsEnabled = bEnabled;
        SetCameraConstraints(m_CameraConstraints);
    }

    void T3DViewer::SetCameraBounds(const SbBox3f& BBox)
    {
        m_CameraConstraints.bounds = BBox;
        SetCameraConstraints(m_CameraConstraints);
    }

    void T3DViewer::SetCameraConstraints(const TCameraConstraints& CameraConstraints)
    {
        if (!m_pCameraSensor) return;

        m_CameraConstraints = CameraConstraints;

        m_pCameraSensor->setData(&m_CameraConstraints);
        m_pCameraSensor->setFunction(keepZUpAndBoundsCallback);
        m_pCameraSensor->setPriority(0);

                                            // Attacca il sensore alla camera se non è ancora collegato
        if (!m_pCameraSensor->getAttachedNode() && m_CameraConstraints.camera)
        {
            m_pCameraSensor->attach(m_CameraConstraints.camera);
        }

                                            // Applica i vincoli alla posizione/rotazione corrente
        keepZUpAndBoundsCallback(&m_CameraConstraints, m_pCameraSensor);
    }

    void T3DViewer::BuildTheViewer()
    {
        assert(m_pBaseRoot);

        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);

        QWidget* viewerContainer = new QWidget(this);
        layout->addWidget(viewerContainer);

        //m_pViewer = new SoQtExaminerViewer(viewerContainer);
        m_pViewer = new TExaminerViewer(viewerContainer);
        m_pViewer->setSceneGraph(m_pBaseRoot);
        m_pViewer->setDecoration(true);
        m_pViewer->setPopupMenuEnabled(false);

        m_pViewer->setTransparencyType(SoGLRenderAction::SORTED_OBJECT_BLEND);

        m_pViewer->onFrameRendered = [this]() { emit renderFinished(); };
    }

    void T3DViewer::SetBackgroundColor(SbColor Color)
    {
        assert(m_pViewer);
        assert(m_pEnvironment);

        m_BackgroundColor = Color;

        m_pViewer->setBackgroundColor(m_BackgroundColor);
        m_pEnvironment->fogColor.setValue(m_BackgroundColor);
    }

    void T3DViewer::BuildTheScene()
    {
        m_pBaseRoot = new SoSelection();
        m_pBaseRoot->ref();

        SoEventCallback* eventCB = new SoEventCallback();
        eventCB->addEventCallback(SoMouseButtonEvent::getClassTypeId(), sceneEventCallback, this);
        m_pBaseRoot->addChild(eventCB);

        m_pLightModel = new SoLightModel;
        assert(m_pLightModel);
        m_pBaseRoot->addChild(m_pLightModel);
        m_pLightModel->model = SoLightModel::PHONG;

        m_pDrawStyle = new SoDrawStyle;
        assert(m_pDrawStyle);
        m_pBaseRoot->addChild(m_pDrawStyle);

        m_pEnvironment = new SoEnvironment;
        assert(m_pEnvironment);
        m_pBaseRoot->addChild(m_pEnvironment);
        m_pEnvironment->fogType.setValue(SoEnvironment::NONE);
        m_pEnvironment->fogColor.setValue(m_BackgroundColor);

        SoCallback* pFogCallback = new SoCallback;
        pFogCallback->setCallback(MyOpenGLFogCallback, this);
        m_pBaseRoot->addChild(pFogCallback);

        m_pRoot = new SoSeparator();
        m_pBaseRoot->addChild(m_pRoot);
    }

    void T3DViewer::ViewAll()
    {
        m_pViewer->viewAll();
    }

    void T3DViewer::Slerp(const TCameraInfo& CamTarget, int nSteps)
    {
        assert(m_pViewer);
        assert(m_pCameraSlerp);

        m_pCameraSlerp->SetSlerp(m_pViewer->getCamera(), CamTarget, nSteps);
        m_pCameraSlerp->Start();
    }

    TLayer* T3DViewer::AddLayer(QString strLayerName)
    {
        assert(m_pRoot);
                                                // aggunge il layer se non e' gia' presente
        for(int i=0; i<m_ptrLayers.size(); i++)
        {
            if( m_ptrLayers[i]->GetName() == strLayerName ) return m_ptrLayers[i];
        }

        TLayer *pLayer = new TLayer(strLayerName, m_pRoot);
        assert(pLayer);
        m_ptrLayers.push_back(pLayer);

        return pLayer;
    }

    TLayer* T3DViewer::GetLayer(QString strLayerName)
    {
        TLayer *pLayer = nullptr;

        for(int i=0; i<m_ptrLayers.size(); i++)
        {
            if( m_ptrLayers[i]->GetName() == strLayerName)
            {
                pLayer = m_ptrLayers[i];
                break;
            }
        }

        return pLayer;
    }

    void T3DViewer::ClearAll()
    {
        for( auto pLayer : m_ptrLayers )
        {
            pLayer->GetRoot()->removeAllChildren();
        }
    }

    void T3DViewer::DeleteAll()
    {
        for (auto pLayer : m_ptrLayers)
        {
            delete pLayer;
        }

        m_ptrLayers.clear();
    }

    void T3DViewer::SetFogFalloffDistance(float Distance)
    {
        m_StartFogDist = Distance;
        m_EndFogDist = m_StartFogDist * 1.5f + 1.0f; // +1.0 previene la divisione per zero
    }


    void T3DViewer::ViewerMousePressEvent(QMouseEvent* event)
    {
        static int nCounter = 0;

        if (event->button() == Qt::LeftButton)
        {
            static bool isPicking = false;
            if (isPicking) return;

            if (m_pViewer && m_pBaseRoot && !m_pViewer->isViewing())
            {
                int mouseX = event->x();
                int mouseY = event->y();

                const SbViewportRegion& viewport = m_pViewer->getViewportRegion();

                Qt::KeyboardModifiers mods = event->modifiers();

                SoRayPickAction pickAction(viewport);
                pickAction.setRadius(2.0);
                pickAction.setPickAll(TRUE);
                pickAction.setPoint(SbVec2s(mouseX, mouseY));

                SoNode* pSceneManagerRoot = m_pViewer->getSceneManager()->getSceneGraph();

                if (pSceneManagerRoot != nullptr)
                {
                    isPicking = true;
                    pickAction.apply(pSceneManagerRoot);
                    isPicking = false;
                }

                SoPickedPoint* pickedPoint = pickAction.getPickedPoint();

                if (pickedPoint != nullptr)
                {
                    this->HandlePicking(QPoint(mouseX, mouseY), pickedPoint, mods);
                }
            }

            event->accept();
            //QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
        else {
            QWidget::mousePressEvent(event);
        }
    }

    void T3DViewer::SetViewing(bool bViewing)
    {
        assert(m_pViewer);
        
        m_pViewer->setViewing(bViewing);
    }

    void T3DViewer::HandlePicking(QPoint &MouseCoords, SoPickedPoint* pickedPoint, Qt::KeyboardModifiers mods)
    {
        if (!pickedPoint) return;

        maas::TPickingEventInfo pickInfo;
        SoPath* pPath = pickedPoint->getPath();
        
        if (pPath)
        {
            pickInfo.pPickedPath = pPath;
            pickInfo.pPickedNode = pPath->getTail();
        }
        
        pickInfo.pViewer = (void*) this;
        pickInfo.WorldCoords = pickedPoint->getPoint();
        pickInfo.MouseCoords = MouseCoords;
        pickInfo.bHasCtrl = (mods & Qt::ControlModifier);
        pickInfo.bHasShift = (mods & Qt::ShiftModifier);
        pickInfo.bHasAlt = (mods & Qt::AltModifier);

                                            // Invia il messaggio sul bus globale 
        emit maas::TEventBus::instance().viewerPicking(pickInfo);
    }

    void T3DViewer::GetCameraInfo(TCameraInfo& stateOut)
    {
        assert(m_pViewer);

        SoCamera* camera = this->m_pViewer->getCamera();
        if (!camera) return;

        stateOut.Position = camera->position.getValue();
        stateOut.Orientation = camera->orientation.getValue();
        stateOut.FocalDistance = camera->focalDistance.getValue();

        if (camera->isOfType(SoPerspectiveCamera::getClassTypeId())) {
            stateOut.bIsPerspective = true;
            stateOut.HeightAngleOrHeight = ((SoPerspectiveCamera*)camera)->heightAngle.getValue();
        }
        else if (camera->isOfType(SoOrthographicCamera::getClassTypeId())) {
            stateOut.bIsPerspective = false;
            stateOut.HeightAngleOrHeight = ((SoOrthographicCamera*)camera)->height.getValue();
        }
    }

    void T3DViewer::SetCameraInfo(const TCameraInfo& stateIn)
    {
        assert(m_pViewer);

        SoCamera* camera = this->m_pViewer->getCamera();
        if (!camera) return;

        camera->position.setValue(stateIn.Position);
        camera->orientation.setValue(stateIn.Orientation);
        camera->focalDistance.setValue(stateIn.FocalDistance);

        if (camera->isOfType(SoPerspectiveCamera::getClassTypeId())) {
            ((SoPerspectiveCamera*)camera)->heightAngle.setValue(stateIn.HeightAngleOrHeight);
        }
        else if (camera->isOfType(SoOrthographicCamera::getClassTypeId())) {
            ((SoOrthographicCamera*)camera)->height.setValue(stateIn.HeightAngleOrHeight);
        }

                                            // Forza il redraw della scena OpenGL    
        camera->touch();
        //this->m_pViewer->render();
    }
}

