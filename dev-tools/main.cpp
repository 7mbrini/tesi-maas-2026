// Copyright (c) 2026 Francesco Settembrini

#include <string>
#include <QtCore/QCoreApplication>
#include <QApplication>
#include <QStyle>
#include <QDebug>

#include <Inventor/Qt/SoQt.h>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef _DEBUG
#include <Inventor/errors/SoDebugError.h>
#endif

#include "TFormMain.h"
#include "fontregistry.h"

void LoadFonts();

int main(int argc, char* argv[])
{

#ifdef Q_OS_WIN
    DisableProcessWindowsGhosting();
    LoadFonts();

    #ifdef _DEBUG
        SetEnvironmentVariableA("COIN_DEBUG_FONTSUPPORT", "1");
    #endif
#endif

    QWidget* mainWidget = SoQt::init(argc, argv, "maas-dev-cpp");
    if (!mainWidget) { return -1; }
                                            // Forza lo stile Fusion subito dopo
                                            // che SoQt ha inizializzato QApplication
    QApplication::setStyle("Fusion");
    //qDebug() << "Stile attivo:" << QApplication::style()->objectName();

#if defined(Q_OS_WIN) && defined(_DEBUG)
    SoDebugError::setHandlerCallback([](const SoError* error, void*) {
        OutputDebugStringA((std::string("COIN3D: ") + error->getDebugString().getString() + "\n").c_str());
        }, nullptr);
#endif

    TFormMain FormMain;
    FormMain.show();

    SoQt::mainLoop();
    return 0;
}

void LoadFonts()
{
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string FontsDir(exePath);
    FontsDir = FontsDir.substr(0, FontsDir.find_last_of("\\/")) + "\\fonts";

    // Forza FreeType su Windows (bypassa Win32 GDI) e imposta media come directory corrente
    SetEnvironmentVariableA("COIN_FORCE_WIN32FONTS_OFF", "1");
    SetCurrentDirectoryA(FontsDir.c_str());

    maas::TFontRegistry::init(FontsDir);

    maas::TFontRegistry::registerFont("arial", "arial.ttf");
    maas::TFontRegistry::registerFont("arial-bold", "arialbd.ttf");
    maas::TFontRegistry::registerFont("arial-italic", "ariali.ttf");
    maas::TFontRegistry::registerFont("arial-bold-italic", "arialbi.ttf");

    maas::TFontRegistry::registerFont("times", "times.ttf");
    maas::TFontRegistry::registerFont("times-bold", "timesbd.ttf");
    maas::TFontRegistry::registerFont("times-italic", "timesi.ttf");
    maas::TFontRegistry::registerFont("times-bold-italic", "timesbi.ttf");

    maas::TFontRegistry::registerFont("verdana", "verdana.ttf");
    maas::TFontRegistry::registerFont("verdana-bold", "verdanab.ttf");
    maas::TFontRegistry::registerFont("verdana-italic", "verdanai.ttf");
    maas::TFontRegistry::registerFont("verdana-bold-italic", "verdanaz.ttf");

    maas::TFontRegistry::registerFont("calibri", "calibri.ttf");
    maas::TFontRegistry::registerFont("calibri-bold", "calibrib.ttf");
    maas::TFontRegistry::registerFont("calibri-italic", "calibrii.ttf");
    maas::TFontRegistry::registerFont("calibri-bold-italic", "calibriz.ttf");

    maas::TFontRegistry::registerFont("asimovian", "asimovian-regular.ttf");
    maas::TFontRegistry::registerFont("sharetech", "sharetech-regular.ttf");

    maas::TFontRegistry::registerFont("agrave", "agravepro-regular.ttf");
    maas::TFontRegistry::registerFont("agrave-bold", "agravepro-bold.ttf");

    maas::TFontRegistry::registerFont("googlesans", "googlesans.ttf");
    maas::TFontRegistry::registerFont("googlesans-italic", "googlesans-italic.ttf");

    maas::TFontRegistry::registerFont("georgia", "georgia.ttf");
    maas::TFontRegistry::registerFont("georgia-bold", "georgiab.ttf");
    maas::TFontRegistry::registerFont("georgia-italic", "georgiai.ttf");
    maas::TFontRegistry::registerFont("georgia-bold-italic", "georgiaz.ttf");

    maas::TFontRegistry::registerFont("jetbrains", "jetbrainsmono-regular.ttf");
    maas::TFontRegistry::registerFont("jetbrains-bold", "jetbrainsmono-semibold.ttf");
    maas::TFontRegistry::registerFont("jetbrains-italic", "jetbrainsmono-italic.ttf");
    maas::TFontRegistry::registerFont("jetbrains-bold-italic", "jetbrainsmono-semibolditalic.ttf");

}
