// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QMainWindow>
#include <QShowEvent>
#include <QMoveEvent>
#include <QResizeEvent>


namespace Ui {
    class TFormMain ;
}

class TFormMain  : public QMainWindow
{
    Q_OBJECT

    public:
        explicit TFormMain (QWidget *parent = nullptr);
        virtual ~TFormMain ();

    private slots:
        void onFileExit();

        void onViewsMaas();
        void onViews3DViewer();
        void onViewsInfoWidget();

        void onHelpAbout();
        void onDebugTest();
    
    private:
        bool m_forceQuit = false;
        void closeEvent(QCloseEvent* event) override;

    protected:
        Ui::TFormMain *ui;

        void Setup();
        void SetTopmost(QWidget* pWidget);
        void SetLayout();

        void showEvent(QShowEvent* event) override;
};

