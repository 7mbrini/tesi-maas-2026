// Copyright (c) 2026 Francesco Settembrini

#include <QTimer>
#include <QComboBox>

#include <utility>


#include "TNeuralSpeaker.h"
#include "TNeuralSinger.h"

#include "TFormSpeaker.h"


TFormSpeaker* g_pFormSpeaker = nullptr;


#include "TFormSpeaker.h"
#include <utility> // per std::pair

// 1. Array hardcoded in cima al file: { "Nome nel ComboBox", "Testo completo da leggere" }
static const std::pair<QString, QString> kTestPhrases[] = {
    { "1. Check completo (Pangramma + Numeri)",
      "Pronto? Ciao! Oggi è il 24 novembre, sono le 15:30 e la temperatura è di 18,5 gradi; "
      "ma dimmi una cosa: qualche vago ione zolfo già punzecchia il mio ex fidanzato?" },

    { "2. Domande ed esclamazioni (Pitch)",
      "Davvero?! Non ci posso credere! Ma sei proprio sicuro di quello che dici? Dimmi la verità!" },

    { "3. Numeri, date e sigle",
      "Il treno Frecciarossa 9540 delle 08:45 arriverà al binario 12 con 15 minuti di ritardo." },

    { "4. Scioglilingua rapido (Articolazione)",
      "Sopra la panca la capra campa, sotto la panca la capra crepa." },
    { "5. Colino",
        "Auèee . Uagliò . Mòocc'a ttè! — "
        "So' Colìin... Allùuzze bbuène le rrècchie, ca mò te dìche ìje addò à scè! "
        //"Mèee... Ci nge n'am'a scèee, sciamanìiinne... Ci nò nge n'am'a scèee, no nge ne sime scèeenne!"
    },
};



TFormSpeaker::TFormSpeaker(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
{
    ui = new Ui::TFormSpeaker();
    ui->setupUi(this);

    //ui->textEdit->setText(
    //    "Pronto? Ciao! Oggi è il 24 novembre, sono le 15 : 30 e la temperatura è di 18.5 gradi."
    //    "Ma, dimmi una cosa: qualche vagoione zolfo già punzecchia il mio ex fidanzato ?"
    //);

    //ui->textEdit->setText(
    //    "Pronto? Ciao! Oggi è il 24 novembre, sono le 15 : 30 e la temperatura è di 18.5 gradi."
    //    "Ma, dimmi una cosa: qualche vagoione zolfo già punzecchia il mio ex fidanzato ?"
    //);

//    Tra cento metri svolta a destra E POI VA DRITTO PER CINQUECENTO METRI E ALLA FINE FERMATI, SEI ARRIVATO !"

   // 2. Popola la comboBox (Etichetta visibile + Frase salvata nello UserData)
    for (const auto& item : kTestPhrases) {
        ui->comboBox->addItem(item.first, item.second);
    }

    //// 3. Al cambio di selezione, aggiorna direttamente il textEdit
    //connect(ui->comboBox, &QComboBox::currentIndexChanged, this, [this](int index) {
    //    if (index >= 0) {
    //        ui->textEdit->setText(ui->comboBox->itemData(index).toString());
    //    }
    //    });

    connect(ui->comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index >= 0) {
            ui->textEdit->setText(ui->comboBox->itemData(index).toString());
        }
    });

    // 4. Imposta subito la prima frase all'avvio
    if (ui->comboBox->count() > 0) {
        ui->textEdit->setText(ui->comboBox->itemData(0).toString());
    }
    ui->comboBox->setCurrentIndex(4);

    //auto* testSinger = new TNeuralSinger(TNeuralSinger::Language::Italian,
    //TNeuralSinger::Dialect::None,
    //"models/singer_it",
    //this);
    //testSinger->Sing("Tra cento metri svolta a destra");

    m_pSpeaker = new TNeuralSpeaker(TNeuralSpeaker::Language::Italian,
        //TNeuralSpeaker::Dialect::None,
        TNeuralSpeaker::Dialect::Barese,
        //"models/speaker_it/paola",
        //"models/speaker_it/serena",
        "models/speaker_it/riccardo",
        this);
    //testSpeaker->SetSpeechRate(0.82f);
    m_pSpeaker->Init();
    m_pSpeaker->SetSpeechRate(0.75f);
    //testSpeaker->Speak("Tra cento metri svolta a destra");


    connect(ui->pushButton_Play, &QPushButton::clicked, this, &TFormSpeaker::onPlay);
}

TFormSpeaker::~TFormSpeaker()
{
    delete ui;
}

void TFormSpeaker::onPlay()
{
    assert(m_pSpeaker);
    m_pSpeaker->Speak(ui->textEdit->toPlainText());
}
