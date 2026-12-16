// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QObject>
#include <QTimer>
#include <QList>
#include <QString>
#include <QAbstractButton>
#include <QShowEvent>
#include <QtCore/QMap>
#include <QtWidgets/QWidget>

#include <Inventor/SbLinear.h>
#include <Inventor/SbColor.h>
#include <Inventor/SbVec3f.h>
#include <Inventor/SbRotation.h>
#include <Inventor/SbViewportRegion.h>
#include <Inventor/nodes/SoCamera.h>
#include <Inventor/sensors/SoNodeSensor.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/Qt/viewers/SoQtExaminerViewer.h> 

#include <vector>
#include <functional>

#include "shapes.h"


class SoNode;
class SoSeparator;
class SoQtExaminerViewer;
class SoSwitch;
class SoEnvironment;
class SoDrawStyle;
class SoLightModel;
class SoPickedPoint;
class SoSelection;
class SoEventCallback;
class SoPath;
class SoSceneManager;


namespace maas {

    class TLayer;

    typedef std::vector<TLayer> TVecLayers;
    typedef std::vector<TLayer*> TVecPtrLayers;

    struct TCameraInfo {
        QString strName;
        SbVec3f Position;
        SbRotation Orientation;
        float FocalDistance;
        float HeightAngleOrHeight;
        bool bIsPerspective;
    };
                                            // Struttura dati per la callback
    struct TCameraConstraints {
        SoCamera* camera = nullptr;
        SbBox3f bounds = SbBox3f();
        bool bZUpEnabled = false;
        bool bBoundsEnabled = false;
    };

    typedef std::vector<TCameraInfo> TVecCameraInfos;

                                            // classe per la gestione del movimento camera
                                            // mediante interpolazione sferica lineare (SLERP)
    class TCameraSlerp : public QObject
    {
        Q_OBJECT

    public:
        explicit TCameraSlerp(QObject* parent = nullptr);

        void Start();
        void Stop();
        bool IsRunning() const;
        void SetSlerp(SoCamera* pCamera, const TCameraInfo& Target, int nSteps = 40);

    signals:
        void started();
        void finished();

    private slots:
        void onStep();

    private:
        QTimer* m_timer;
        SoCamera* m_pCamera;
        TCameraInfo m_target;
        SbVec3f m_startPos;
        SbRotation m_startRot;
        float m_startFocal;
        int m_totalSteps;
        int m_currentStep;
    };
 
    class T3DViewer;
    extern T3DViewer *g_p3DViewer;
                                            // Occorre sublcasse SoQtExaminerViewer per l'override
                                            // di actualRedraw e afterRealizeHook()
    class TExaminerViewer : public SoQtExaminerViewer
    {
        public:
            using SoQtExaminerViewer::SoQtExaminerViewer;
            std::function<void()> onFrameRendered;

            void hideUnwantedButtons()
            {
                QWidget* rootWidget = this->getWidget();
                if (!rootWidget) return;

                                                // Cerca tutti i pulsanti figli del viewer
                                                // (QToolButton / QPushButton)
                QList<QAbstractButton*> buttons = rootWidget->findChildren<QAbstractButton*>();

                for (int i = 0; i < buttons.size(); ++i)
                {
                    QAbstractButton* btn = buttons[i];
                    QString tip = btn->toolTip();

                    bool isTargetByTip = tip.contains("Perspective", Qt::CaseInsensitive) ||
                        tip.contains("Orthographic", Qt::CaseInsensitive) ||
                        tip.contains("View All", Qt::CaseInsensitive) ||
                        tip.contains("Set Home", Qt::CaseInsensitive);

                                                // Fallback per posizione da fine lista
                                                // (Camera=ultimo,ViewAll=terzultimo,SetHome=quartultimo)
                    bool isTargetByPos = tip.isEmpty() && buttons.size() >= 7 &&
                    (
                        i == buttons.size() - 1 ||
                        i == buttons.size() - 3 ||
                        i == buttons.size() - 4
                        );

                    if (isTargetByTip || isTargetByPos) {
                        btn->hide();
                        btn->setEnabled(false);
                    }
                }
            }

        protected:
            void actualRedraw() override
            {
                SoQtExaminerViewer::actualRedraw();
                if (onFrameRendered) {
                    onFrameRendered();
                }
            }

            void afterRealizeHook() override
            {
                SoQtExaminerViewer::afterRealizeHook();
                this->setViewing(true); // farzare qui prima di cambiare i buttons
                this->setPopupMenuEnabled(FALSE);
                hideUnwantedButtons();
            }
    };

    class T3DViewer : public QWidget
    {
        Q_OBJECT

        public:
            explicit T3DViewer(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
            virtual ~T3DViewer();

        signals:
            void renderFinished();

        private slots:
            void onCameraSlerpFinished();

        public:

            void ViewAll();
            void ClearAll();
            void DeleteAll();

            void SetViewing(bool bViewing);
            void EnableCameraZUp(bool bEnabled);
            void EnableCameraBounds(bool bEnabled);
            void SetCameraBounds(const SbBox3f& BBox);
            void SetBackgroundColor(SbColor Color);
            void SetFogFalloffDistance(float Distance);
            void EnableFog(bool bEnable) { m_bFogActive = bEnable; }

            void Slerp(const TCameraInfo& CamTarget, int nSteps = 16);

            SoCamera* GetCamera() { assert(m_pViewer); return m_pViewer->getCamera(); }
            const SbViewportRegion& GetViewportRegion() { assert(m_pViewer); return m_pViewer->getViewportRegion(); }

            TLayer* AddLayer(QString strLayerName);
            TLayer* GetLayer(QString strLayerName);
   
            SoEnvironment* GetEnvironment() const { assert(m_pEnvironment); return m_pEnvironment; }
            SoDrawStyle* GetDrawStyle() const { assert(m_pDrawStyle); return m_pDrawStyle; }
            SoLightModel* GetLightModel() const { assert(m_pLightModel); return m_pLightModel; }

            void GetCameraInfo(TCameraInfo& stateOut);
            void SetCameraInfo(const TCameraInfo& stateIn);

            void SetViewerName(const QString& name) { m_strName = name; }
            QString GetViewerName() const { return m_strName; }

            const TVecPtrLayers& GetLayers() const { return m_ptrLayers; }

        protected:

            bool m_bFogActive;
            SbColor m_BackgroundColor;
            float m_StartFogDist, m_EndFogDist;
            QString m_strName;

            TExaminerViewer *m_pViewer = nullptr;
            TCameraSlerp *m_pCameraSlerp = nullptr;
            TCameraConstraints m_CameraConstraints;
            SoNodeSensor* m_pCameraSensor = nullptr;

            SoSelection *m_pBaseRoot;
            SoSeparator *m_pRoot;
            SoDrawStyle *m_pDrawStyle;
            SoLightModel *m_pLightModel;
            SoEnvironment *m_pEnvironment;

            TVecPtrLayers m_ptrLayers;

            void BuildTheScene();
            void BuildTheViewer();

            void ViewerMousePressEvent(QMouseEvent* event);
            void HandlePicking(QPoint& MouseCoords, SoPickedPoint* pickedPoint, Qt::KeyboardModifiers mods);
            void SetCameraConstraints(const TCameraConstraints& newConstr);

            static void MyOpenGLFogCallback(void* userData, SoAction* action);
            static void sceneEventCallback(void* userData, SoEventCallback* eventCB);
            static void onGLPostRender(void* userData, SoGLRenderAction* action);
            static void keepZUpAndBoundsCallback(void* data, SoSensor* /*sensor*/);
    };

                                            // Struttura dati che incapsula il contesto
                                            // completo di un picking da un visualizzatore
    struct TPickingEventInfo
    {
        void* pViewer{ nullptr };
        SoNode* pPickedNode{ nullptr };
        SoPath* pPickedPath{ nullptr };
        bool bHasCtrl{ false };
        bool bHasShift{ false };
        bool bHasAlt{ false };
        QPoint MouseCoords{ 0, 0 };
        Qt::MouseButtons MouseButtons{ Qt::NoButton };
        SbVec3f WorldCoords{ 0.0f, 0.0f, 0.0f }; // Coordinate reali Z-UP
    };

                                            ///@brief Event Bus centrale e disaccoppiato (Singleton).
    class TEventBus : public QObject
    {
            Q_OBJECT
        private:
            TEventBus() = default;

        public:
            static TEventBus& instance() {
                static TEventBus bus;
                return bus;
            }

        signals:
                                        /// @brief Canale globale di notifica
                                        /// per gli eventi di picking dei visualizzatori.
            void viewerPicking(const maas::TPickingEventInfo& info);
        };

}

                                        /// Registrazione nel sistema dei tipi di Qt (Fuori dal namespace)
Q_DECLARE_METATYPE(maas::TPickingEventInfo)
