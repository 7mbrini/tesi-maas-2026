// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QWidget>
#include <QString>
#include <QTimer>
#include <QListWidget>

#include "utils.h" // Per TTTSInfo e TVecTTSInfo
#include "shapes.h"


#include "ui_TFormNarrator.h"

struct ISpVoice;

class TFormNarrator;
extern TFormNarrator* g_pFormNarrator;


class TNeuralSpeaker;

class TFormNarrator : public QWidget
{
    Q_OBJECT

public:
    enum class VoiceProfile {
        enEnglishFemale,
        enEnglishMale,
        enItalianFemale,
        enItalianMale
    };

    explicit TFormNarrator(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
    ~TFormNarrator() override;

    // Popola la lista con le associazioni 1-a-1 { testo, TShape* }
    void SetRoute(const maas::TVecTTSInfo& routeInfo);

    void Reset();

    // Funzione principale per la sintesi vocale
    void Speech(const QString& strText);

    // Impostazione rapida del profilo vocale
    bool SetVoiceProfile(VoiceProfile profile);

    // Controlli utili
    void Stop();
    void SetVolume(int volume); // 0 -> 100
    void SetRate(long rate);    // -10 -> 10 (0 = normale)
    bool IsSpeaking() const;

signals:
    void speechStarted();
    void speechFinished();

private slots:
    void checkSpeechStatus();
    void onStepItemClicked(QListWidgetItem* item);
    void onStepItemChanged(QListWidgetItem* current, QListWidgetItem* previous);
    void onBlinkTimeout();
    void switchNeuralSpeaker(int index);

private:
    void InitLayout();
    Ui::TFormNarrator* ui;

protected:
    void showEvent(QShowEvent* event) override;
    void warmUpNarrator();

private:
TNeuralSpeaker *m_pSpeaker = nullptr;

    ISpVoice* m_pVoice = nullptr;
    QTimer* m_pollTimer = nullptr;
    QListWidget* m_listSteps = nullptr;
    bool m_isSpeaking = false;
    VoiceProfile m_currentProfile = VoiceProfile::enItalianFemale;

    bool m_bIsDirty = false;

    // Dati della route corrente e gestione Blink su Coin3D
    maas::TVecTTSInfo m_routeInfo;
    QTimer* m_blinkTimer = nullptr;
    maas::TShape* m_pBlinkingShape = nullptr;
    bool m_blinkVisibleState = true;

    void startShapeBlink(maas::TShape* pShape);
    void stopShapeBlink();
    QString formatTextForTTS(const QString& rawText) const;

    void focusCameraOnShape(maas::TShape* pShape);

    void Narrate(int nItemIndex);
    void WarmUp();

};
