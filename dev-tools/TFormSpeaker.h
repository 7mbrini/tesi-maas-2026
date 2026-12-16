// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QWidget>
#include "ui_TFormSpeaker.h"

class TNeuralSpeaker;
class TFormSpeaker;
extern TFormSpeaker *g_pFormSpeaker;

class TFormSpeaker : public QWidget
{
    Q_OBJECT

    public:
        TFormSpeaker(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
        ~TFormSpeaker();

    private slots:
        void onPlay();

    private:
        Ui::TFormSpeaker* ui;

    protected:
        TNeuralSpeaker *m_pSpeaker = nullptr;
};
