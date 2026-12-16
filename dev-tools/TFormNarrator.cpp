// Copyright (c) 2026 Francesco Settembrini

#include "TFormNarrator.h"
#include "shapes.h"
#include <QVBoxLayout>
#include <QStringList>
#include <QDebug>
#include <QComboBox>
#include <QShowEvent>
#include <QTimer>

#include <windows.h>
#include <sapi.h>
#include <sphelper.h>

#include "T3DViewer.h"
#include "shapes.h"

#include <Inventor/actions/SoGetBoundingBoxAction.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoOrthographicCamera.h>
#include <Inventor/SbViewportRegion.h>
#include <cmath>
#include <algorithm>

#include "TFormInfo.h"

#include "TNeuralSpeaker.h"

static const wchar_t* SPCAT_VOICES_ONECORE = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices";

TFormNarrator* g_pFormNarrator = nullptr;

using namespace maas;


//TFormNarrator::TFormNarrator(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
//{
//    setWindowTitle("Route Narrator - Bari MaaS");
//    setAutoFillBackground(true);
//
//    QVBoxLayout* layout = new QVBoxLayout(this);
//
//    // 1. Azzera i margini esterni del layout (toglie la cornice grigia attorno alla lista)
//    //layout->setContentsMargins(0, 0, 0, 0);
//    layout->setContentsMargins(2, 2, 2, 2);
//    layout->setSpacing(0);
//
//    m_listSteps = new QListWidget(this);
//    m_listSteps->setFrameShape(QFrame::NoFrame);
//
//    // 3. Permette alla QListWidget di restringersi liberamente sotto i 192px
//    m_listSteps->setMinimumHeight(40);
//    m_listSteps->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
//
//
//    layout->addWidget(m_listSteps);
//
//    // 4. Permette all'intera finestra TFormNarrator di scendere sotto i 240px
//    setMinimumHeight(60);
//
//    connect(m_listSteps, &QListWidget::itemClicked, this, &TFormNarrator::onStepItemClicked);
//    connect(m_listSteps, &QListWidget::currentItemChanged, this, &TFormNarrator::onStepItemChanged);
//
//                                            // Timer per il Blink del tratto di strada
//    m_blinkTimer = new QTimer(this);
//    m_blinkTimer->setInterval(250);
//    connect(m_blinkTimer, &QTimer::timeout, this, &TFormNarrator::onBlinkTimeout);
//
//                                            // Spegne automaticamente il Blink
//                                            // quando il TTS termina di parlare
//    connect(this, &TFormNarrator::speechFinished, this, &TFormNarrator::stopShapeBlink);
//
//                                            // Inizializzazione COM & SAPI 5
//    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
//    if (FAILED(hrCom) && hrCom != RPC_E_CHANGED_MODE) {
//        qWarning() << "[TFormNarrator] Errore CoInitializeEx:" << Qt::hex << hrCom;
//    }
//
//    HRESULT hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&m_pVoice);
//    if (FAILED(hr) || !m_pVoice) {
//        qWarning() << "[TFormNarrator] Errore CoCreateInstance ISpVoice:" << Qt::hex << hr;
//        m_pVoice = nullptr;
//        return;
//    }
//
//                                            // Imposta di default SAPI a Italiano Femminile
//                                            // (Microsoft Elsa su Win10)
//    SetVoiceProfile(VoiceProfile::enItalianFemale);
//
//    m_pVoice->SetVolume(100);
//    m_pVoice->SetRate(1);
//
//                                            // Timer polling per rilevare la fine della frase
//    m_pollTimer = new QTimer(this);
//    m_pollTimer->setInterval(100);
//    connect(m_pollTimer, &QTimer::timeout, this, &TFormNarrator::checkSpeechStatus);
//}

TFormNarrator::TFormNarrator(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
{
    ui = new Ui::TFormNarrator();

    // 1. Inizializza tutta la UI e il layout compatto
    //InitLayout();
    ui->setupUi(this);
    m_listSteps = ui->listSteps;

    ui->comboVoice->clear();
    ui->comboVoice->addItem("Paola");
    ui->comboVoice->addItem("Riccardo");
    ui->comboVoice->addItem("Nicola ... detto \"Colino\"");


    QFont monoFont("Consolas", 9);
    if (!monoFont.exactMatch()) {
        monoFont.setStyleHint(QFont::Monospace);
    }
    ui->listSteps->setFont(monoFont);

    // 2. Connessioni segnali della lista
    connect(m_listSteps, &QListWidget::itemClicked, this, &TFormNarrator::onStepItemClicked);
    connect(m_listSteps, &QListWidget::currentItemChanged, this, &TFormNarrator::onStepItemChanged);

    // 3. Timer per il Blink del tratto di strada
    m_blinkTimer = new QTimer(this);
    m_blinkTimer->setInterval(250);
    connect(m_blinkTimer, &QTimer::timeout, this, &TFormNarrator::onBlinkTimeout);

    //connect(this, &TFormNarrator::speechFinished, this, &TFormNarrator::stopShapeBlink);

    ui->comboVoice->setCurrentIndex(0);
    connect(ui->comboVoice, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &TFormNarrator::switchNeuralSpeaker);

    // Imposta Paola come voce iniziale (index 0)
    //switchNeuralSpeaker(0);

    // 4. Inizializzazione COM & SAPI 5
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hrCom) && hrCom != RPC_E_CHANGED_MODE) {
        qWarning() << "[TFormNarrator] Errore CoInitializeEx:" << Qt::hex << hrCom;
    }

    HRESULT hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&m_pVoice);
    if (FAILED(hr) || !m_pVoice) {
        qWarning() << "[TFormNarrator] Errore CoCreateInstance ISpVoice:" << Qt::hex << hr;
        m_pVoice = nullptr;
        return;
    }

    //SetVoiceProfile(VoiceProfile::enItalianFemale);
    //m_pVoice->SetVolume(100);
    //m_pVoice->SetRate(1);

    SetVoiceProfile(VoiceProfile::enItalianFemale);
    m_pVoice->SetVolume(100);
    m_pVoice->SetRate(-2);
    //m_pVoice->SetRate(-3);


    // 5. Timer polling per rilevare la fine della frase
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(100);
    connect(m_pollTimer, &QTimer::timeout, this, &TFormNarrator::checkSpeechStatus);

    m_pSpeaker = new TNeuralSpeaker(TNeuralSpeaker::Language::Italian,
        TNeuralSpeaker::Dialect::None,
        //TNeuralSpeaker::Dialect::Barese,
        "models/speaker_it/paola",
        //"models/speaker_it/serena",
        //"models/speaker_it/riccardo",
        this);
    //testSpeaker->SetSpeechRate(0.82f);
    m_pSpeaker->Init();
    m_pSpeaker->SetSpeechRate(0.75f);
    //testSpeaker->Speak("Tra cento metri svolta a destra");
    //m_pSpeaker->Speak("Mòcc'a te! So' Nicòla, e mo te dìche addò a scè!");

    connect(m_pSpeaker, &TNeuralSpeaker::speechFinished, this, &TFormNarrator::stopShapeBlink);
}

//void TFormNarrator::InitLayout()
//{
//    setWindowTitle("Route Narrator - Bari MaaS");
//    setAutoFillBackground(true);
//
//    QVBoxLayout* layout = new QVBoxLayout(this);
//    layout->setContentsMargins(2, 2, 2, 2);
//    layout->setSpacing(0);
//
//    m_listSteps = new QListWidget(this);
//    m_listSteps->setFrameShape(QFrame::NoFrame);
//
//    // Font compatto e uniforme (come in TFormInfo)
//    QFont monoFont("Consolas", 11);
//    if (!monoFont.exactMatch()) {
//        monoFont.setStyleHint(QFont::Monospace);
//    }
//    //monoFont.setStretch(50);
//    m_listSteps->setFont(monoFont);
//
//    // Riduce leggermente l'altezza/padding delle righe della lista senza schiacciarle
//    m_listSteps->setUniformItemSizes(true);
//    m_listSteps->setStyleSheet("QListWidget::item { padding: 1px 2px; }");
//
//    // Permette alla QListWidget e alla finestra di restringersi liberamente
//    m_listSteps->setMinimumHeight(40);
//    m_listSteps->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
//
//    layout->addWidget(m_listSteps);
//    setMinimumHeight(60);
//}

TFormNarrator::~TFormNarrator()
{
    stopShapeBlink();

    assert(m_pSpeaker);
    m_pSpeaker->Stop();
    delete m_pSpeaker;
    m_pSpeaker = nullptr;

    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    if (m_pVoice) {
        m_pVoice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
        m_pVoice->Release();
        m_pVoice = nullptr;
    }
    CoUninitialize();
}

void TFormNarrator::SetRoute(const maas::TVecTTSInfo& routeInfo)
{
    Stop();
    stopShapeBlink();

    m_routeInfo = routeInfo;
    m_listSteps->clear();

    for (int i = 0; i < m_routeInfo.size(); ++i)
    {
        const TTTSInfo& step = m_routeInfo[i];
        QString displayLabel = QString("%1. %2").arg(i + 1).arg(step.strText);

        QListWidgetItem* item = new QListWidgetItem(displayLabel, m_listSteps);
        item->setData(Qt::UserRole, i);
    }
}

void TFormNarrator::onStepItemClicked(QListWidgetItem* item)
{
    if (!item) return;

    int index = item->data(Qt::UserRole).toInt();

    m_bIsDirty = true;

    Narrate(index);
}

void TFormNarrator::onStepItemChanged(QListWidgetItem* current, QListWidgetItem* /*previous*/)
{
    if (!current || !m_bIsDirty ) return;

    int index = current->data(Qt::UserRole).toInt();
    
    Narrate(index);
}

void TFormNarrator::Narrate(int index)
{
    if (index < 0 || index >= m_routeInfo.size()) {
        return;
    }

    const maas::TTTSInfo& selectedStep = m_routeInfo[index];
    startShapeBlink(selectedStep.pShape);
    focusCameraOnShape(selectedStep.pShape);
    Speech(selectedStep.strText);
}

void TFormNarrator::startShapeBlink(TShape* pShape)
{
    //CLEAR();
    //PRINT("Start shape blink");

    stopShapeBlink();
    if (!pShape) return;

    m_pBlinkingShape = pShape;
    m_blinkVisibleState = true;
    m_blinkTimer->start();
}

void TFormNarrator::stopShapeBlink()
{
    //PRINT("stop shape blink");

    if (m_blinkTimer && m_blinkTimer->isActive())
    {
        m_blinkTimer->stop();
    }

    if (m_pBlinkingShape)
    {
        m_pBlinkingShape->Show(true);
        m_pBlinkingShape = nullptr;
    }

    m_blinkVisibleState = true;
}

void TFormNarrator::onBlinkTimeout()
{
    if (!m_pBlinkingShape)
    {
        m_blinkTimer->stop();
        return;
    }

    m_blinkVisibleState = !m_blinkVisibleState;
    m_pBlinkingShape->Show(m_blinkVisibleState);
}

bool TFormNarrator::SetVoiceProfile(VoiceProfile profile)
{
    if (!m_pVoice) return false;

    Stop();
    m_currentProfile = profile;

    const bool isItalian = (profile == VoiceProfile::enItalianFemale || profile == VoiceProfile::enItalianMale);
    const bool isMale = (profile == VoiceProfile::enItalianMale || profile == VoiceProfile::enEnglishMale);

    const QString langCode = isItalian ? "410" : "409";
    const QString genderStr = isMale ? "Male" : "Female";

    QStringList queries = {
        QString("Language=%1;Gender=%2").arg(langCode, genderStr),
        QString("Language=%1").arg(langCode)
    };
    if (!isItalian) {
        queries.insert(1, QString("Language=809;Gender=%1").arg(genderStr));
    }

    const wchar_t* catalogs[] = { SPCAT_VOICES_ONECORE, SPCAT_VOICES };

    for (const wchar_t* catalog : catalogs) {
        for (const QString& query : queries) {
            ISpObjectToken* pToken = nullptr;
            HRESULT hr = SpFindBestToken(catalog,
                reinterpret_cast<LPCWSTR>(query.utf16()),
                nullptr,
                &pToken);
            if (SUCCEEDED(hr) && pToken) {
                hr = m_pVoice->SetVoice(pToken);
                pToken->Release();
                if (SUCCEEDED(hr)) {
                    qDebug() << "[TFormNarrator] Profilo vocale attivato:" << query;
                    return true;
                }
            }
        }
    }

    qWarning() << "[TFormNarrator] Nessuna voce trovata per:" << langCode << genderStr;
    return false;
}

void TFormNarrator::WarmUp()
{
    if (!m_pVoice) return;

    // 1. Memorizza il volume attuale (con paracadute se fosse 0)
    USHORT prevVolume = 100;
    m_pVoice->GetVolume(&prevVolume);
    if (prevVolume == 0) {
        prevVolume = 100;
    }

    // 2. Mette il volume a 0 ed emette una parola reale ("Pronto") per svegliare l'audio
    //    (in modalità sincrona/breve o con SPF_PURGEBEFORESPEAK)
    m_pVoice->SetVolume(0);
    m_pVoice->Speak(L"", SPF_PURGEBEFORESPEAK, nullptr);

    // 3. Rimette subito il volume al valore precedente
    m_pVoice->SetVolume(prevVolume);
}


//void TFormNarrator::Speech(const QString& strText)
//{
//    if (!m_pVoice || strText.trimmed().isEmpty()) {
//        return;
//    }
//
//    WarmUp();
//
//    QString cleanText = formatTextForTTS(strText);
//    //QString cleanText = "... , ... " + formatTextForTTS(strText);
//    //QString cleanText = " . \n - \n ; \n " + formatTextForTTS(strText);
//
//    //// Escape caratteri XML per sicurezza
//    //cleanText.replace("&", "&amp;");
//    //cleanText.replace("<", "&lt;");
//    //cleanText.replace(">", "&gt;");
//    //// Antepone 450 ms di silenzio XML per svegliare la scheda audio prima della prima sillaba
//    //QString xmlText = QString("<silence msec=\"450\"/> %1").arg(cleanText);
//
//
//
//    HRESULT hr = m_pVoice->Speak(reinterpret_cast<LPCWSTR>(cleanText.utf16()),
//        SPF_ASYNC | SPF_PURGEBEFORESPEAK,
//        nullptr);
//    if (SUCCEEDED(hr)) {
//        m_isSpeaking = true;
//        if (m_pollTimer) m_pollTimer->start();
//        emit speechStarted();
//    }
//}


//void TFormNarrator::Stop()
//{
//    if (m_pVoice) {
//        m_pVoice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
//    }
//    if (m_isSpeaking) {
//        m_isSpeaking = false;
//        if (m_pollTimer) m_pollTimer->stop();
//        emit speechFinished();
//    }
//}

void TFormNarrator::SetVolume(int volume)
{
    if (m_pVoice) {
        m_pVoice->SetVolume(static_cast<USHORT>(qBound(0, volume, 100)));
    }
}

void TFormNarrator::SetRate(long rate)
{
    if (m_pVoice) {
        m_pVoice->SetRate(qBound(-10L, rate, 10L));
    }
}

bool TFormNarrator::IsSpeaking() const
{
    return m_isSpeaking;
}

void TFormNarrator::checkSpeechStatus()
{
    if (!m_pVoice) return;

    SPVOICESTATUS status;
    if (SUCCEEDED(m_pVoice->GetStatus(&status, nullptr)))
    {
        if (status.dwRunningState == SPRS_DONE && m_isSpeaking)
        {
            m_isSpeaking = false;
            m_pollTimer->stop();
            emit speechFinished();
        }
    }
}

QString TFormNarrator::formatTextForTTS(const QString& rawText) const
{
    QString text = rawText;

    if (m_currentProfile == VoiceProfile::enItalianFemale ||
        m_currentProfile == VoiceProfile::enItalianMale)
    {
        text.replace("C.so ", "Corso ", Qt::CaseInsensitive);
        text.replace("V.le ", "Viale ", Qt::CaseInsensitive);
        text.replace("P.zza ", "Piazza ", Qt::CaseInsensitive);
        text.replace("P.za ", "Piazza ", Qt::CaseInsensitive);
        text.replace("L.mare ", "Lungomare ", Qt::CaseInsensitive);
        text.replace("S.S. ", "Strada Statale ", Qt::CaseInsensitive);
        text.replace("S.P. ", "Strada Provinciale ", Qt::CaseInsensitive);

        text.replace("AMTAB", "Am-tab");
        text.replace("FSE", "Effe Esse E");
        text.replace("FAL", "Fal");
    }

    return text;
}

//void TFormNarrator::focusCameraOnShape(TShape* pShape)
//{
//    if (!pShape || !g_p3DViewer) return;
//
//    SoCamera* pCam = g_p3DViewer->GetCamera();
//    if (!pCam) return;
//
//    // 1. Estrae il Bounding Box 3D della TShape selezionata
//    // (Adatta GetRoot() al metodo della tua TShape che restituisce SoNode*/SoSeparator*)
//    //SoNode* pShapeNode = (SoNode*) pShape->GetRoot();
//    SoSeparator* pShapeNode = const_cast<SoSeparator*>(pShape->GetRoot());
//    if (!pShapeNode) return;
//
//    // Viewport fittizia (SoGetBoundingBoxAction richiede una SbViewportRegion per eventuale testo 2D)
//    //SbViewportRegion vpRegion(800, 600);
//    const SbViewportRegion& vpRegion = g_p3DViewer->GetViewportRegion();
//    SoGetBoundingBoxAction bboxAction(vpRegion);
//    bboxAction.apply(pShapeNode);
//
//    SbBox3f bbox = bboxAction.getBoundingBox();
//    if (bbox.isEmpty()) return;
//
//    SbVec3f center = bbox.getCenter();
//    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
//    bbox.getSize(dx, dy, dz);
//
//    // Raggio della sfera circoscritta con margine del 35% (minimo 60m per non sprofondare nell'asfalto)
//    float radius = 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz);
//    //float paddedRadius = std::max(radius * 1.35f, 60.0f);
//    float paddedRadius = std::max(radius * 2.0f, 60.0f);
//
//    // 2. Costruisce la struttura TCameraInfo di destinazione
//    TCameraInfo camTarget;
//    camTarget.strName = "NarratorStepTarget";
//
//    // Mantiene l'orientamento attuale (che ha già Z-Up lockato dalla tua callback)
//    SbRotation currentRot = pCam->orientation.getValue();
//    camTarget.Orientation = currentRot;
//
//    // Direzione di sguardo della camera in OpenInventor (-Z locale ruotato)
//    SbVec3f viewDir(0.0f, 0.0f, -1.0f);
//    currentRot.multVec(viewDir, viewDir);
//    viewDir.normalize();
//
//    if (pCam->isOfType(SoPerspectiveCamera::getClassTypeId()))
//    {
//        SoPerspectiveCamera* pPerspCam = static_cast<SoPerspectiveCamera*>(pCam);
//        float heightAngle = pPerspCam->heightAngle.getValue();
//        float sinHalf = std::sin(heightAngle * 0.5f);
//        float dist = (sinHalf > 1e-4f) ? (paddedRadius / sinHalf) : (paddedRadius * 2.5f);
//
//        camTarget.bIsPerspective = true;
//        camTarget.HeightAngleOrHeight = heightAngle;
//        camTarget.FocalDistance = dist;
//        camTarget.Position = center - (viewDir * dist);
//    }
//    else if (pCam->isOfType(SoOrthographicCamera::getClassTypeId()))
//    {
//        float dist = pCam->focalDistance.getValue();
//
//        camTarget.bIsPerspective = false;
//        camTarget.HeightAngleOrHeight = paddedRadius * 2.0f;
//        camTarget.FocalDistance = dist;
//        camTarget.Position = center - (viewDir * dist);
//    }
//
//    // 3. Invoca direttamente lo SLERP pubblico del viewer!
//    g_p3DViewer->Slerp(camTarget, 20);
//}

void TFormNarrator::focusCameraOnShape(TShape* pShape)
{
    if (!pShape || !g_p3DViewer) return;

    SoCamera* pCam = g_p3DViewer->GetCamera();
    if (!pCam) return;

    SoSeparator* pShapeNode = const_cast<SoSeparator*>(pShape->GetRoot());
    if (!pShapeNode) return;

    const SbViewportRegion& vpRegion = g_p3DViewer->GetViewportRegion();
    SoGetBoundingBoxAction bboxAction(vpRegion);
    bboxAction.apply(pShapeNode);

    SbBox3f bbox = bboxAction.getBoundingBox();
    if (bbox.isEmpty()) return;

    SbVec3f center = bbox.getCenter();
    SbVec3f bMin, bMax;
    bbox.getBounds(bMin, bMax);

    // Orientamento e assi locali della camera nello spazio mondo
    SbRotation currentRot = pCam->orientation.getValue();
    SbVec3f rightDir(1.0f, 0.0f, 0.0f);
    SbVec3f upDir(0.0f, 1.0f, 0.0f);
    SbVec3f viewDir(0.0f, 0.0f, -1.0f);

    currentRot.multVec(rightDir, rightDir);
    currentRot.multVec(upDir, upDir);
    currentRot.multVec(viewDir, viewDir);
    rightDir.normalize();
    upDir.normalize();
    viewDir.normalize();

    // 1. Proietta gli 8 vertici del Bounding Box sugli assi della vista
    // Molto più preciso della sfera circoscritta per strade lunghe e strette
    float maxProjX = 0.0f;
    float maxProjY = 0.0f;
    float maxProjZ = 0.0f;

    for (int i = 0; i < 8; ++i)
    {
        SbVec3f corner(
            (i & 1) ? bMax[0] : bMin[0],
            (i & 2) ? bMax[1] : bMin[1],
            (i & 4) ? bMax[2] : bMin[2]
        );
        SbVec3f rel = corner - center;
        maxProjX = std::max(maxProjX, std::abs(rel.dot(rightDir)));
        maxProjY = std::max(maxProjY, std::abs(rel.dot(upDir)));
        maxProjZ = std::max(maxProjZ, std::abs(rel.dot(viewDir)));
    }

    // 2. Margine adattivo (non-lineare):
    // Tratti brevi (~10-50m) -> ~35-45% di respiro
    // Tratti lunghi (~1000m+) -> ~10-15% di respiro
    float maxExtent = std::max({ maxProjX, maxProjY, maxProjZ, 1.0f });
    //float adaptiveMargin = 1.05f + 0.55f / (1.0f + std::log10(maxExtent));
    float adaptiveMargin = 2.0f + 0.55f / (1.0f + std::log10(maxExtent));

    float halfW = maxProjX * adaptiveMargin;
    float halfH = maxProjY * adaptiveMargin;

    // Aspect ratio della viewport per evitare tagli orizzontali su strade estese in Est-Ovest
    float aspect = vpRegion.getViewportAspectRatio();
    if (aspect <= 1e-4f) aspect = 1.0f;

    TCameraInfo camTarget;
    camTarget.strName = "NarratorStepTarget";
    camTarget.Orientation = currentRot;

    //if (pCam->isOfType(SoPerspectiveCamera::getClassTypeId()))
    //{
    //    SoPerspectiveCamera* pPerspCam = static_cast<SoPerspectiveCamera*>(pCam);
    //    float heightAngle = pPerspCam->heightAngle.getValue();
    //    float tanHalfV = std::tan(heightAngle * 0.5f);
    //    float tanHalfH = tanHalfV * aspect;

    //    // Calcola la distanza necessaria sia in altezza che in larghezza e aggiunge maxProjZ
    //    // (fondamentale se la camera guarda in obliquo, così il lato vicino non esce dallo schermo)
    //    float distV = (tanHalfV > 1e-4f) ? (halfH / tanHalfV) : (halfH * 2.5f);
    //    float distH = (tanHalfH > 1e-4f) ? (halfW / tanHalfH) : (halfW * 2.5f);
    //    float dist = std::max(distV, distH) + maxProjZ;

    //    // Pavimento minimo calibrato (es. 35m invece di 60m)
    //    dist = std::max(dist, 35.0f);

    //    camTarget.bIsPerspective = true;
    //    camTarget.HeightAngleOrHeight = heightAngle;
    //    camTarget.FocalDistance = dist;
    //    camTarget.Position = center - (viewDir * dist);
    //}
    if (pCam->isOfType(SoPerspectiveCamera::getClassTypeId()))
    {
        SoPerspectiveCamera* pPerspCam = static_cast<SoPerspectiveCamera*>(pCam);
        float heightAngle = pPerspCam->heightAngle.getValue();
        float tanHalfV = std::tan(heightAngle * 0.5f);
        float tanHalfH = tanHalfV * aspect;

        // 1. Garantisci una semi-dimensione minima inquadrata (es. 60-80 metri)
        // Così per tratti brevi (5m, 15m, 30m) inquadri comunque una finestra di ~120-160m attorno
        const float minHalfExtent = 65.0f;
        float effHalfH = std::max(halfH, minHalfExtent);
        float effHalfW = std::max(halfW, minHalfExtent * aspect);

        float distV = (tanHalfV > 1e-4f) ? (effHalfH / tanHalfV) : (effHalfH * 2.5f);
        float distH = (tanHalfH > 1e-4f) ? (effHalfW / tanHalfH) : (effHalfW * 2.5f);

        // 2. Aggiungi anche un margine fisso di sicurezza (+ 30m) oltre a maxProjZ
        // Sui tratti lunghi (dist = 1500m) +30m è invisibile (+2%),
        // sui tratti brevi dà esattamente quel distacco extra per vedere il contesto.
        float dist = std::max(distV, distH) + maxProjZ + 30.0f;

        camTarget.bIsPerspective = true;
        camTarget.HeightAngleOrHeight = heightAngle;
        camTarget.FocalDistance = dist;
        camTarget.Position = center - (viewDir * dist);
    }

    else if (pCam->isOfType(SoOrthographicCamera::getClassTypeId()))
    {
        float orthoHeight = std::max(halfH * 2.0f, (halfW * 2.0f) / aspect);
        orthoHeight = std::max(orthoHeight, 35.0f);
        float dist = std::max(pCam->focalDistance.getValue(), maxProjZ * 2.0f + 50.0f);

        camTarget.bIsPerspective = false;
        camTarget.HeightAngleOrHeight = orthoHeight;
        camTarget.FocalDistance = dist;
        camTarget.Position = center - (viewDir * dist);
    }

    g_p3DViewer->Slerp(camTarget, 20);
}


//void TFormNarrator::Reset()
//{
//    Stop();
//
//    m_pBlinkingShape = nullptr;
//    m_pollTimer->stop();
//    m_routeInfo.clear();
//    m_listSteps->clear();
//}
//

void TFormNarrator::Stop()
{
    if( m_pSpeaker ) m_pSpeaker->Stop();



    if (m_pollTimer && m_pollTimer->isActive()) {
        m_pollTimer->stop();
    }

    if (m_pVoice) {
        // Svuota istantaneamente la coda SAPI e ferma l'audio senza bloccare il thread UI
        ULONG numSkipped = 0;
        m_pVoice->Skip(L"SENTENCE", INT_MAX, &numSkipped);
        m_pVoice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
    }

    if (m_isSpeaking) {
        m_isSpeaking = false;
        emit speechFinished();
    }
}

void TFormNarrator::Reset()
{
    // 1. Ferma subito entrambi i timer (evita tick asincroni durante il cambio scenario)
    if (m_blinkTimer && m_blinkTimer->isActive()) {
        m_blinkTimer->stop();
    }
    if (m_pollTimer && m_pollTimer->isActive()) {
        m_pollTimer->stop();
    }

    // 2. Sgancia PRIMA la shape in blink: le TShape del vecchio scenario potrebbero
    //    essere già state distrutte dalla MainForm!
    m_pBlinkingShape = nullptr;
    m_blinkVisibleState = true;

    // 3. Ferma e resetta completamente il motore TTS SAPI 5
    //    (anche se emit speechFinished() viene lanciato, m_pBlinkingShape è già nullptr)
    Stop();

    // 4. Svuota la lista UI bloccando i segnali Qt per non innescare onStepItemChanged
    if (m_listSteps) {
        QSignalBlocker blocker(m_listSteps);
        m_listSteps->clear();
    }

    // 5. Pulisce il vettore degli step (contiene puntatori TShape* del vecchio scenario)
    m_routeInfo.clear();
}


void TFormNarrator::Speech(const QString& strText)
{
    if (!m_pVoice || strText.trimmed().isEmpty()) {
        return;
    }

    //WarmUp();

    QString cleanText = formatTextForTTS(strText);

    // Escape caratteri XML (come avevi già predisposto)
    cleanText.replace("&", "&amp;");
    cleanText.replace("<", "&lt;");
    cleanText.replace(">", "&gt;");

    // Abbassa il pitch a -2 (tono più caldo e pacato, da -10 a +10)
    //QString xmlText = QString("<pitch absmiddle=\"-2\"/>%1").arg(cleanText);

    //HRESULT hr = m_pVoice->Speak(reinterpret_cast<LPCWSTR>(xmlText.utf16()),
    //    SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_XML, // <-- Aggiunto SPF_IS_XML
    //    nullptr);

    //if (SUCCEEDED(hr)) {
    //    m_isSpeaking = true;
    //    if (m_pollTimer) m_pollTimer->start();
    //    emit speechStarted();
    //}

    assert(m_pSpeaker);

    //m_isSpeaking = true;
    //if (m_pollTimer) m_pollTimer->start();
    //emit speechStarted();
    //m_pSpeaker->Speak(xmlText);
    m_pSpeaker->Speak(strText);
}

void TFormNarrator::switchNeuralSpeaker(int index)
{
    if (!m_pSpeaker) {
        return;
    }

    if (index == 0) {
        // PAOLA (Default - Italiano standard)
        m_pSpeaker->SetLanguageAndDialect(
            TNeuralSpeaker::Language::Italian,
            TNeuralSpeaker::Dialect::None,
            "models/speaker_it/paola"
        );
        m_pSpeaker->SetSpeechRate(0.75f);
        m_pSpeaker->Speak("Ciao! Sono Paola, la tua guida vocale per la città di Bari.");
    }
    else if (index == 1) {
        // RICCARDO (Italiano standard maschile)
        m_pSpeaker->SetLanguageAndDialect(
            TNeuralSpeaker::Language::Italian,
            TNeuralSpeaker::Dialect::None,
            "models/speaker_it/riccardo"
        );
        m_pSpeaker->SetSpeechRate(0.85f);
        m_pSpeaker->Speak("Buongiorno! Sono Riccardo, pronto per accompagnarti nel tuo percorso.");
    }
    else if (index == 2) {
        // NICOLA (Barese verace!)
        m_pSpeaker->SetLanguageAndDialect(
            TNeuralSpeaker::Language::Italian,
            TNeuralSpeaker::Dialect::Barese,
            "models/speaker_it/riccardo"
        );
        m_pSpeaker->SetSpeechRate(0.85f);
        m_pSpeaker->Speak(
            //". Uéee .. Uagliòu! .. Mòocc'a tè!"
            //" .. So' Colìin! .. Allùzzammè .. ca mo te dìche ìje addò à scè."
            //" .. Méh! . Ci ngi n'am'a scè, sciamanìnne. Ci no nge n'am'a scè, no nge ne sime scènn!"
            "Auèee ...  So' Colìin ... "
            "Allùuzz l'uecch e japre bbuène le rrècchie . ca mò te dìche ìje addò à scè."
            );
    }
}

void TFormNarrator::warmUpNarrator()
{
    assert(m_pSpeaker);
    if (!m_pSpeaker) return;

    m_pSpeaker->Silence(500);

    // Aspetta che i 500 ms di silenzio siano passati prima di svegliare ONNX,
    // altrimenti Speech() chiama stopInternal() e tronca subito il silenzio!
    QTimer::singleShot(520, this, [this]() {
        Speech(" . ");
        });
}

void TFormNarrator::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);

    // Evita di riattivarlo se la finestra era solo iconizzata e viene ripristinata
    if (!event->spontaneous()) {
        QTimer::singleShot(30, this, [this]() {
            // Invia un breve silenzio al Narrator per svegliare lo stream PulseAudio/Wine
            // Esempio con QTextToSpeech: m_speech->say(" "); oppure SSML <silence msec="250"/>
            warmUpNarrator();
            });
    }
}
