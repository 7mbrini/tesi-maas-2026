// Copyright (c) 2026 Francesco Settembrini

#include <QStyle>
#include <QShortcut>
#include <QApplication>
#include <QMessageBox>

#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoSphere.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoLightModel.h>

#include <windows.h>

#include "T3DViewer.h"
#include "TFormInfo.h"
#include "TFormMaas.h"
#include "TFormNarrator.h"

#include "TFormTest.h"
#include "TFormSpeaker.h"

#include "shapes.h"
#include "utils.h"
#include "commdefs.h"

#include "TFormMain.h"
#include "ui_TFormMain.h" 


#ifdef _DEPLOY_
    #define FRAME_WIDTH     1280
    #define FRAME_HEIGHT    540
#else
    #define FRAME_WIDTH     1860
    #define FRAME_HEIGHT    900
#endif

#define BORDER              8
#define MAINFORM_LEFT       32
#define MAINFORM_TOP        16
#define MAINFORM_WIDTH      400
#define MAINFORM_HEIGHT     42

#define PANEL_WIDTH         MAINFORM_WIDTH
#define PANEL_HEIGHT        320
#define MIN_WIDTH           MAINFORM_WIDTH
#define MIN_HEIGHT          MAINFORM_HEIGHT
#define MAX_WIDTH           MIN_WIDTH
#define MAX_HEIGHT          MIN_HEIGHT

#define FORMNARRATOR_WIDTH  320
#define FORMNARRATOR_HEIGHT 128


using namespace maas;


TFormMain::TFormMain(QWidget *parent) : QMainWindow(parent)
{
    ui = new Ui::TFormMain;
    ui->setupUi(this);

    Setup();

#ifdef _KIOSK_
    QShortcut* adminQuit = new QShortcut(QKeySequence("Ctrl+Alt+Shift+Q"), this);
    connect(adminQuit, &QShortcut::activated, this, [this]() {
        m_forceQuit = true;
        this->close();
        });
#endif
}

TFormMain::~TFormMain()
{
    delete ui;
}

void TFormMain::closeEvent(QCloseEvent* event)
{
#ifdef _KIOSK_
    if (!m_forceQuit) {
        event->ignore();
        QMessageBox::information(nullptr, tr("Kiosk Mode"),
            tr("Application cannot be closed while in Kiosk mode."));
        return;
    }
#endif

    if (g_pFormNarrator) {
        g_pFormNarrator->close();
        delete g_pFormNarrator;
        g_pFormNarrator = nullptr;
    }

    event->accept();
    QMainWindow::closeEvent(event);
    QApplication::quit();
}

void TFormMain::Setup()
{
    Qt::WindowFlags flags = Qt::Window|Qt::CustomizeWindowHint|Qt::WindowTitleHint|Qt::WindowCloseButtonHint;
    Qt::WindowFlags fixedFlags = flags | Qt::MSWindowsFixedSizeDialogHint;

    this->setWindowFlags(fixedFlags);

    g_pFormInfo = new TFormInfo(this, flags);
    g_pFormInfo->setWindowFlags(fixedFlags);

    g_p3DViewer = new T3DViewer(this, fixedFlags);
    g_p3DViewer->SetBackgroundColor(SbColor(0.5f, 0.65f, 0.85f)); // skyblue

    g_pFormNarrator = new TFormNarrator(nullptr, flags | Qt::WindowStaysOnTopHint);
    g_pFormNarrator->SetVoiceProfile(TFormNarrator::VoiceProfile::enItalianFemale);

    g_pFormMaas = new TFormMaas(this, flags);
    g_pFormMaas->setWindowFlags(fixedFlags);

#ifdef _DEBUG_
    QMenu* debugMenu = menuBar()->addMenu(tr("&Debug"));
    QAction* actionTestForm = debugMenu->addAction(tr("&Test Form"));
    connect(actionTestForm, &QAction::triggered, this, &TFormMain::onDebugTest);
#endif

    connect(ui->action_File_Exit, &QAction::triggered, this, &TFormMain::onFileExit);
    connect(ui->action_Views_Maas, &QAction::triggered, this, &TFormMain::onViewsMaas);
    connect(ui->action_Views_3DViewer, &QAction::triggered, this, &TFormMain::onViews3DViewer);
    connect(ui->action_Views_InfoWidget, &QAction::triggered, this, &TFormMain::onViewsInfoWidget);
    connect(ui->action_Help_About, &QAction::triggered, this, &TFormMain::onHelpAbout);

    PRINT(QString::asprintf("Stile attivo: %s", QApplication::style()->objectName().toUtf8().constData()));
}

void TFormMain::onFileExit()
{
    this->close();
}

void TFormMain::onViewsMaas()
{
    assert(g_pFormMaas);
    g_pFormMaas->setVisible(!g_pFormMaas->isVisible());
}

void TFormMain::onViews3DViewer()
{
    assert(g_p3DViewer);
    g_p3DViewer->setVisible(!g_p3DViewer->isVisible());
}

void TFormMain::onViewsInfoWidget()
{
    assert(g_pFormInfo);
    g_pFormInfo->setVisible(!g_pFormInfo->isVisible());
}

void TFormMain::onDebugTest()
{
    if( g_pFormTest )
    {
        g_pFormTest->setVisible(!g_pFormTest->isVisible());
    }
}

void TFormMain::onHelpAbout()
{
    if( g_pFormNarrator )
    {
        g_pFormNarrator->Stop();
        g_pFormNarrator->hide();
    }

    QMessageBox::information( nullptr, "About MAAS:",
        QString::asprintf("%s\nRelease %s\n\n%s\n",
            MAAS_APP_TITLE, MAAS_APP_VERSION, MAAS_APP_COPYRIGHT)
    );
}

void TFormMain::SetTopmost(QWidget* pWidget)
{
    if (!pWidget) return;

    pWidget->setWindowFlag(Qt::WindowStaysOnTopHint, true);
    pWidget->show();
    pWidget->raise();

#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(pWidget->winId());
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
}

void TFormMain::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);

    static bool bIsFirstTime = true;

    if( bIsFirstTime )
    {
        bIsFirstTime = false;

        SetLayout();
    }
}

void TFormMain::SetLayout()
{
    TUtils::setFrameGeometry(this, MAINFORM_LEFT, MAINFORM_TOP, MAINFORM_WIDTH, MAINFORM_HEIGHT);
    this->setFixedSize(this->size());

    int nY = MAINFORM_TOP + this->frameGeometry().height() + BORDER;

    if (g_pFormMaas)
    {
        TUtils::setFrameGeometry(g_pFormMaas, MAINFORM_LEFT, nY, PANEL_WIDTH, PANEL_HEIGHT);
        g_pFormMaas->setFixedSize(g_pFormMaas->size());
        g_pFormMaas->show();
        nY += g_pFormMaas->frameGeometry().height() + BORDER;
    }

    if (g_pFormInfo)
    {
        TUtils::setFrameGeometry(g_pFormInfo, MAINFORM_LEFT, nY, PANEL_WIDTH, 136);
        g_pFormInfo->setFixedSize(g_pFormInfo->size());
        g_pFormInfo->show();
    }

    if (g_p3DViewer)
    {
        int titleBarHeight = QApplication::style()->pixelMetric(QStyle::PM_TitleBarHeight);
        TUtils::setFrameGeometry(g_p3DViewer,
            MAINFORM_LEFT + MAINFORM_WIDTH + 2 * BORDER, MAINFORM_TOP,
            FRAME_WIDTH - MAINFORM_WIDTH - 2 * BORDER, FRAME_HEIGHT + titleBarHeight);
        g_p3DViewer->setFixedSize(g_p3DViewer->size());
        g_p3DViewer->show();
    }

    if (g_pFormNarrator)
    {
        TUtils::setFrameGeometry(g_pFormNarrator,
            MAINFORM_LEFT + MAINFORM_WIDTH + 64, MAINFORM_TOP + 42,
            FORMNARRATOR_WIDTH, FORMNARRATOR_HEIGHT);
    }

#ifdef _DEBUG_
    if (g_pFormTest)
    {
        g_pFormTest->move(MAINFORM_LEFT, MAINFORM_TOP + MAINFORM_HEIGHT + BORDER);
        g_pFormTest->show();
    }

    if (g_pFormSpeaker)
    {
        g_pFormSpeaker->move(MAINFORM_LEFT, MAINFORM_TOP + MAINFORM_HEIGHT + BORDER + PANEL_HEIGHT + BORDER);
        g_pFormSpeaker->show();
    }
#endif
}

