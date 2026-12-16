// Copyright (c) 2026 Francesco Settembrini

#include "TNeuralSpeaker.h"
#include <onnxruntime_cxx_api.h>
#include <nlohmann/json.hpp>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrent>
#include <QDebug>
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cstring>

namespace {

    QString numberToItalianWords(int n)
    {
        if (n == 0) return "zèro";
        if (n < 0) return "méno " + numberToItalianWords(-n);

        static const QStringList units = {
            "", "ùno", "dùe", "tré", "quàttro", "cìnque", "sèi", "sètte", "òtto", "nòve"
        };
        static const QStringList teens = {
            "dièci", "ùndici", "dòdici", "trédici", "quattòrdici",
            "quìndici", "sédici", "diciassètte", "diciòtto", "diciannòve"
        };
        static const QStringList tens = {
            "", "", "vénti", "trénta", "quarànta", "cinquànta",
            "sessànta", "settànta", "ottànta", "novànta"
        };

        QString result;

        if (n >= 1000) {
            int thousands = n / 1000;
            if (thousands == 1) {
                result += "mìlle";
            }
            else {
                result += numberToItalianWords(thousands) + "mìla";
            }
            n %= 1000;
        }

        if (n >= 100) {
            int hundreds = n / 100;
            if (hundreds == 1) {
                result += "cènto";
            }
            else {
                result += units[hundreds] + "cènto";
            }
            n %= 100;
        }

        if (n >= 20) {
            int t = n / 10;
            int u = n % 10;
            QString tenWord = tens[t];
                                            // Elisione della vocale finale della decina
                                            // davanti a 'ùno' e 'òtto' (es. ventuno, ventotto)
            if (u == 1 || u == 8) {
                tenWord.chop(1);
            }
            result += tenWord;
            if (u > 0) {
                result += units[u];
            }
        }
        else if (n >= 10) {
            result += teens[n - 10];
        }
        else if (n > 0) {
            result += units[n];
        }

        return result;
    }

    QString normalizeItalianNumbers(QString text)
    {
        static const QRegularExpression rxTime("\\b(\\d{1,2}):(\\d{2})\\b");
        QRegularExpressionMatchIterator itTime = rxTime.globalMatch(text);
        QString outTime;
        int lastPos = 0;
        while (itTime.hasNext()) {
            auto m = itTime.next();
            outTime += text.mid(lastPos, m.capturedStart() - lastPos);
            int hh = m.captured(1).toInt();
            int mm = m.captured(2).toInt();
            QString timeStr = (hh == 1) ? "l'una" : numberToItalianWords(hh);
            if (mm > 0) {
                timeStr += " e " + numberToItalianWords(mm);
            }
            outTime += timeStr;
            lastPos = m.capturedEnd();
        }
        outTime += text.mid(lastPos);
        text = outTime;

        static const QRegularExpression rxDec("\\b(\\d+)[,\\.](\\d+)\\b");
        QRegularExpressionMatchIterator itDec = rxDec.globalMatch(text);
        QString outDec;
        lastPos = 0;
        while (itDec.hasNext()) {
            auto m = itDec.next();
            outDec += text.mid(lastPos, m.capturedStart() - lastPos);
            int intPart = m.captured(1).toInt();
            int decPart = m.captured(2).toInt();
            outDec += numberToItalianWords(intPart) + " vìrgola " + numberToItalianWords(decPart);
            lastPos = m.capturedEnd();
        }
        outDec += text.mid(lastPos);
        text = outDec;

        static const QRegularExpression rxInt("\\b(\\d{1,6})\\b");
        QRegularExpressionMatchIterator itInt = rxInt.globalMatch(text);
        QString outInt;
        lastPos = 0;
        while (itInt.hasNext()) {
            auto m = itInt.next();
            outInt += text.mid(lastPos, m.capturedStart() - lastPos);
            outInt += numberToItalianWords(m.captured(1).toInt());
            lastPos = m.capturedEnd();
        }
        outInt += text.mid(lastPos);
        return outInt;
    }

} // namespace

TNeuralSpeaker::TNeuralSpeaker(Language lang, Dialect dialect, const QString& modelSubDir,
    QObject* parent) : QObject(parent), m_language(lang), m_dialect(dialect)
{
    if (!modelSubDir.isEmpty())
    {
        m_cfg.relativeModelDir = modelSubDir;
    }
    else
    {
        m_cfg.relativeModelDir = (lang == Language::English) ? "models/speaker_en" : "models/speaker_it";
    }
}

TNeuralSpeaker::~TNeuralSpeaker()
{
    Stop();
    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }
}

void TNeuralSpeaker::SetLanguageAndDialect(Language lang, Dialect dialect, const QString& newModelSubDir)
{
    Stop();
    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }

    std::lock_guard<std::mutex> lock(m_engineMutex);
    m_language = lang;
    m_dialect = dialect;

    QString targetDir = newModelSubDir;
    if (targetDir.isEmpty()) {
        targetDir = (lang == Language::English) ? "models/speaker_en" : "models/speaker_it";
    }

    if (targetDir != m_cfg.relativeModelDir) {
        m_cfg.relativeModelDir = targetDir;
        m_pSession.reset();
        m_phonemeIdMap.clear();
        m_bReady = false;
    }
}

void TNeuralSpeaker::SetVolume(int volume)
{
    m_volume = std::max(0, std::min(100, volume));
}

void TNeuralSpeaker::SetSpeechRate(float rate)
{
    m_speedFactor = std::max(0.4f, std::min(2.5f, rate));
}

QString TNeuralSpeaker::resolveModelDirectory() const
{
    QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).filePath(m_cfg.relativeModelDir),
        QDir::current().filePath(m_cfg.relativeModelDir),
        QDir(QCoreApplication::applicationDirPath()).filePath("../" + m_cfg.relativeModelDir)
    };

    for (const QString& path : candidates) {
        if (QDir(path).exists()) {
            return path;
        }
    }

    return candidates.first();
}

bool TNeuralSpeaker::Init()
{
    std::lock_guard<std::mutex> lock(m_engineMutex);
    if (m_bReady.load()) {
        return true;
    }

    QString modelDir = resolveModelDirectory();
    QDir dir(modelDir);
    QString modelPath = dir.filePath(m_cfg.modelFile);
    QString configPath = dir.filePath(m_cfg.configFile);

    if (!QFile::exists(modelPath) || !QFile::exists(configPath)) {
        qWarning() << "[TNeuralSpeaker] Modelli Piper ONNX non trovati in:" << modelDir;
        return false;
    }

    if (!loadPiperConfig(configPath)) {
        qWarning() << "[TNeuralSpeaker] Configurazione tts.onnx.json non valida:" << configPath;
        return false;
    }

    try {
        if (!m_pEnv) {
            m_pEnv = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "MaaS_Bari_AtomicSpeaker");
        }

        m_pSessionOpts = std::make_unique<Ort::SessionOptions>();
        m_pSessionOpts->SetIntraOpNumThreads(m_cfg.cpuThreads);
        m_pSessionOpts->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

        m_pSession = std::make_unique<Ort::Session>(
            *m_pEnv, modelPath.toStdWString().c_str(), *m_pSessionOpts);

        m_bReady = true;
        qDebug() << "[TNeuralSpeaker] Voce neurale Piper pronta (CPU) da:" << modelDir
            << "SampleRate:" << m_cfg.sampleRate;
        return true;
    }
    catch (const Ort::Exception& e) {
        m_pSession.reset();
        m_bReady = false;
        qWarning() << "[TNeuralSpeaker] Errore ONNX Init:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
        return false;
    }
}

bool TNeuralSpeaker::loadPiperConfig(const QString& jsonPath)
{
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    try {
        auto j = nlohmann::json::parse(file.readAll().toStdString());

        if (j.contains("audio") && j["audio"].contains("sample_rate")) {
            m_cfg.sampleRate = j["audio"]["sample_rate"].get<int>();
        }

        if (j.contains("inference")) {
            auto& inf = j["inference"];
            if (inf.contains("noise_scale")) m_cfg.noiseScale = inf["noise_scale"].get<float>();
            if (inf.contains("length_scale")) m_cfg.lengthScale = inf["length_scale"].get<float>();
            if (inf.contains("noise_w")) m_cfg.noiseW = inf["noise_w"].get<float>();
        }

        if (!j.contains("phoneme_id_map")) {
            return false;
        }

        m_phonemeIdMap.clear();
        for (auto& [key, val] : j["phoneme_id_map"].items()) {
            std::vector<int64_t> ids;
            for (const auto& item : val) {
                ids.push_back(item.get<int64_t>());
            }
            if (!ids.empty()) {
                m_phonemeIdMap.insert(QString::fromUtf8(key.c_str()), std::move(ids));
            }
        }

        return !m_phonemeIdMap.isEmpty();
    }
    catch (...) {
        m_phonemeIdMap.clear();
        return false;
    }
}

void TNeuralSpeaker::Speak(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }

    if (!m_bReady.load() && !Init()) {
        return;
    }
                                            // Ferma eventuale audio precedente
                                            // SENZA emettere speechFinished()
    stopInternal(false);

    m_bStopRequested = false;
    m_bSpeaking = true;
    uint64_t jobId = ++m_currentJobId;

    emit speechStarted();

    m_workerFuture = QtConcurrent::run([this, text, jobId]() {
        workerSpeakTask(text, jobId);
        });
}

void TNeuralSpeaker::Stop()
{
                                            // Stop esplicito: ferma tutto ed emette
                                            // speechFinished() se stava parlando
    stopInternal(true);
}

void TNeuralSpeaker::stopInternal(bool emitFinishedSignal)
{
    m_bStopRequested = true;
    ++m_currentJobId;
    PlaySoundA(nullptr, nullptr, 0);

    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }

    if (m_bSpeaking.exchange(false) && emitFinishedSignal) {
        emit speechFinished();
    }
}

QString TNeuralSpeaker::adaptTextForSpeech(const QString& rawText) const
{
    QString text = rawText.toLower().trimmed();

                                            // Intercettazione targa / codice mezzo
                                            // (Formato LLLNNNNN, es. BAB75168)
    static const QRegularExpression rxPlate("\\b([a-zA-Z]{3})[\\s-]?(\\d{5})\\b");
    QString outPlate;
    int lastPos = 0;
    auto itPlate = rxPlate.globalMatch(text);
    while (itPlate.hasNext()) {
        auto m = itPlate.next();
        outPlate += text.mid(lastPos, m.capturedStart() - lastPos);
        outPlate += spellCodeLLLNNNNN(m.captured(1), m.captured(2));
        lastPos = m.capturedEnd();
    }
    outPlate += text.mid(lastPos);
    text = outPlate;

                                            // Normalizzazione anglicismi e simboli per
                                            // tutte le voci italiane (Paola, Riccardo, Colino)
    if (m_language == Language::Italian) {
        text.replace(QRegularExpression("\\bnoleggio\\s+bike\\b", QRegularExpression::CaseInsensitiveOption), "noleggio bicicletta");
        text.replace(QRegularExpression("\\bnoleggio\\s+scooter\\b", QRegularExpression::CaseInsensitiveOption), "noleggio monopattino");
        text.replace(QRegularExpression("\\bnoleggio\\s+car\\b", QRegularExpression::CaseInsensitiveOption), "noleggio auto");
        text.replace(QRegularExpression("\\bfree[-\\s]?floating\\b", QRegularExpression::CaseInsensitiveOption), "frì flòuting");
        text.replace(QRegularExpression("\\be[-\\s]?bike\\b", QRegularExpression::CaseInsensitiveOption), "ibàik");
        text.replace(QRegularExpression("\\bbike\\s+sharing\\b", QRegularExpression::CaseInsensitiveOption), "bàik scèring");
        text.replace(QRegularExpression("\\bcar\\s+sharing\\b", QRegularExpression::CaseInsensitiveOption), "car scèring");
        text.replace(QRegularExpression("\\bbike\\b", QRegularExpression::CaseInsensitiveOption), "bàik");
        text.replace(QRegularExpression("\\bscooter\\b", QRegularExpression::CaseInsensitiveOption), "scùter");
        text.replace(QRegularExpression("\\bsharing\\b", QRegularExpression::CaseInsensitiveOption), "scèring");
        text.replace(QRegularExpression("\\bvirgola\\b", QRegularExpression::CaseInsensitiveOption), "vìrgola");
    }

                                            // Normalizzazione numeri
    if (m_language == Language::Italian) {
        text = normalizeItalianNumbers(text);
        text.replace("€", " èuro");
    }

                                            // Uscita per voci italiane standard
    if (m_language != Language::Italian || m_dialect == Dialect::None) {
        return text;
    }

    // Regole specifiche per Nicola 'Colino'
    // (Barese largo con allungamento vocalico per ONNX)
    if (m_dialect == Dialect::Barese) {
        // Fallback geometrici senza nome via
        text.replace(QRegularExpression("\\btratto stradale\\b"), "na stràte, senza nòme");
        text.replace(QRegularExpression("\\btratto in monopattino\\b"), "nu pìzze, nghe u monopàttene");
        text.replace(QRegularExpression("\\btratto in bici\\b"), "nu pìzze, nghe a beciclètte");
        text.replace(QRegularExpression("\\btratto in auto\\b"), "nu pìzze, nghe a màchene");

        // Istruzioni di movimento con dittonghi larghi e pause prosodiche
        text.replace(QRegularExpression("\\ba piedi su\\b"), ". a piète, sop'a");
        text.replace(QRegularExpression("\\bin monopattino su\\b"), ". c'u monopàttene, sop'a");
        text.replace(QRegularExpression("\\bin bicicletta su\\b"), ". c'a beciclètte, sop'a");
        text.replace(QRegularExpression("\\bin auto su\\b"), ". c'a màchene, sop'a");
        text.replace(QRegularExpression("\\bper ([a-zàèéìòùó\\s]+) metri\\b"), ", pe \\1 mètre");

        // Trasporto pubblico AMTAB (pullmàaanne forza la tonica aperta e larga)
        text.replace(QRegularExpression("\\blinea amtab\\s*([^:]+):\\s*(.+)\\s*->\\s*(.+)"),
            ". u pullmànne de l'àmtab, lìnje \\1, da \\2, fìne a \\3");
        text.replace(QRegularExpression("\\bsalita linea\\s*(.+)\\s*presso\\b"),
            ". acchiàppe u pullmànne, lìnje \\1, alla fermàte");
        text.replace(QRegularExpression("\\bdiscesa linea\\s*(.+)\\s*presso\\b"),
            ". mò scìnne da u pullmànne, lìnje \\1, alla fermàte");

        // Sharing e free-floating
        text.replace(QRegularExpression("\\bnoleggio monopattino\\b"), ". e mò, pìgghie u monopàttene");
        text.replace(QRegularExpression("\\bnoleggio bicicletta\\b"), ". e mò, pìgghie a beciclètte");
        text.replace(QRegularExpression("\\bnoleggio auto\\b"), ". e mò, pìgghie a màchene");
        text.replace(QRegularExpression("\\(sblocco\\s*([^\\)]+)\\s*èuro\\)"), ", sblòcche \\1 èure");
        text.replace(QRegularExpression("\\brilascio\\s+mezzo\\s*\\((?:free[-\\s]?floating|frì\\s+flòuting|a\\s+rilascio\\s+libero)\\)", QRegularExpression::CaseInsensitiveOption),
            ". e mò, pògge u mèzze addò te tròve, e vattènne!");

        // Locuzioni, toponimi e lemmi baresi allargati
        static const QList<QPair<QRegularExpression, QString>> bareseRules = {
            { QRegularExpression("\\bbari\\b"), "bàre" },
            { QRegularExpression("\\bsvolta a destra\\b|\\bgira a destra\\b"), "gìre a dèstre" },
            { QRegularExpression("\\bsvolta a sinistra\\b|\\bgira a sinistra\\b"), "gìre a senèstre" },
            { QRegularExpression("\\bprosegui dritto\\b|\\bvai dritto\\b"), "tìre drìtte" },
            { QRegularExpression("\\balla rotonda\\b"), "alla retònne" },
            { QRegularExpression("\\bprendi l'autobus\\b|\\bprendi il bus\\b"), ". e mò, pìgghie u pullmànne" },
            { QRegularExpression("\\bprendi il treno\\b"), ". e mò, pìgghie u trène" },
            { QRegularExpression("\\bprendi la\\b"), ". pìgghie a" },
            { QRegularExpression("\\bprendi il\\b"), ". pìgghie u" },
            { QRegularExpression("\\bscendi alla fermata\\b"), ". scìnne alla fermàte" },
            { QRegularExpression("\\bsei arrivato a destinazione\\b"), ". sì arrevàte! e mò, scìnne!" },
            { QRegularExpression("\\bcorso\\b"), "còrze" },
            { QRegularExpression("\\bpiazza\\b"), "chiàzze" },
            { QRegularExpression("\\blargo\\b"), "làrghe" },
            { QRegularExpression("\\bborgo\\b"), "bòrghe" },
            { QRegularExpression("\\btraversa\\b"), "travèrze" },
            { QRegularExpression("\\bvia\\b"), "vìe" },
            { QRegularExpression("\\bviale\\b"), "viàle" },
            { QRegularExpression("\\blungomare\\b"), "lunghemàre" },
            { QRegularExpression("\\bstrada\\b"), "stràte" },
            { QRegularExpression("\\bponte\\b"), "pònde" },
            { QRegularExpression("\\bporta\\b|\\bporto\\b"), "pòrte" },
            { QRegularExpression("\\bstazione\\b"), "stazziòne" },
            { QRegularExpression("\\bdirezione\\b"), "direzziòne" },
            { QRegularExpression("\\bcentrale\\b"), "cendràle" },
            { QRegularExpression("\\bfermata\\b"), "fermàte" },
            { QRegularExpression("\\bnuovo\\b|\\bnuova\\b"), "nuève" },
            { QRegularExpression("\\bvecchio\\b|\\bvecchia\\b"), "vècchie" },
            { QRegularExpression("\\bverso\\b"), "mbèrze" },
            { QRegularExpression("\\bdestra\\b"), "dèstre" },
            { QRegularExpression("\\bsinistra\\b"), "senèstre" },
            { QRegularExpression("\\bdritto\\b"), "drìtte" },
            { QRegularExpression("\\bcento\\b"), "cìnde" },
            { QRegularExpression("\\bminuti\\b"), "menùte" },
            { QRegularExpression("\\bmetri\\b"), "mètre" }
        };

        for (const auto& rule : bareseRules) {
            text.replace(rule.first, rule.second);
        }

        // Forzatura apertura vocalica sugli accenti residui
        text.replace("é", "è");
        text.replace("ó", "ò");

        // Articoli e mutazioni fonetiche finali
        text.replace(QRegularExpression("\\bil\\b|\\blo\\b"), "u");
        text.replace(QRegularExpression("\\bla\\b"), "a");
        text.replace(QRegularExpression("\\bi\\b|\\bgli\\b"), "le");
        text.replace("nd", "nn");
        text.replace("mb", "mm");
        text.replace("nt", "nd");
        text.replace(QRegularExpression("([a-zàèéìòù]{4,})[ao]\\b"), "\\1e");
    }


    return text;
}

QString TNeuralSpeaker::spellCodeLLLNNNNN(const QString& letters, const QString& digits) const
{
    static const QMap<QChar, QString> letterNames = {
        { 'a', "à" },{ 'b', "bì" },{ 'c', "ciì"  },{ 'd', "dì" },{ 'e', "è" },
        { 'f', "èffe" },{ 'g', "giì" },{ 'h', "àcca" },{ 'i', "ì" },{ 'j', "ì lùnga" },
        { 'k', "càppa" },{ 'l', "èlle" },{ 'm', "èmme" },{ 'n', "ènne" },{ 'o', "ò" },
        { 'p', "pì" },{ 'q', "cù" },{ 'r', "èrre" },{ 's', "èsse" },{ 't', "tì" },
        { 'u', "ù" },{ 'v', "vù" },{ 'w', "dóppia vù" },{ 'x', "ìcs" },
        { 'y', "ìpsilon" },{ 'z', "zèta" }
    };

    static const QStringList digitNames = {
        "zèro", "ùno", "dùe", "tré", "quàttro",
        "cìnque", "sèi", "sètte", "òtto", "nòve"
    };

    QStringList parts;
    for (QChar ch : letters.toLower()) {
        parts << letterNames.value(ch, QString(ch));
    }
    for (QChar d : digits) {
        if (d.isDigit()) {
            parts << digitNames[d.digitValue()];
        }
    }

    return parts.join(", ");
}

std::vector<int64_t> TNeuralSpeaker::textToPiperPhonemeIds(const QString& text) const
{
    QString s = text.toLower().trimmed();

    if (!s.isEmpty() && !s.endsWith('.') && !s.endsWith('!') && !s.endsWith('?')) {
        s += ".";
    }

    s.replace("gli", "GL_i");
    s.replace("gl", "GL_");
    s.replace("gn", "GN_");

    // Gruppo SC dolce (scia, scio, sciu, sce, sci + varianti accentate) e duro (sc)
    s.replace("scia", "SH_a");
    s.replace("scià", "SH_à");
    s.replace("scio", "SH_o");
    s.replace("sciò", "SH_ò");
    s.replace("sciu", "SH_u");
    s.replace("sciù", "SH_ù");
    s.replace("sce", "SH_e");
    s.replace("scè", "SH_è");
    s.replace("scé", "SH_é");
    s.replace("sci", "SH_i");
    s.replace("scì", "SH_ì");
    s.replace("sc", "sk");

    // Gruppo C dolce (cia, cio, ciu, ce, ci + varianti accentate)
    s.replace("cia", "CH_a");
    s.replace("cià", "CH_à");
    s.replace("cio", "CH_o");
    s.replace("ciò", "CH_ò");
    s.replace("ciu", "CH_u");
    s.replace("ciù", "CH_ù");
    s.replace("ce", "CH_e");
    s.replace("cè", "CH_è");
    s.replace("cé", "CH_é");
    s.replace("ci", "CH_i");
    s.replace("cì", "CH_ì");

    // Gruppo G dolce (gia, gio, giu, ge, gi + varianti accentate)
    s.replace("gia", "JH_a");
    s.replace("già", "JH_à");
    s.replace("gio", "JH_o");
    s.replace("giò", "JH_ò");
    s.replace("giu", "JH_u");
    s.replace("giù", "JH_ù");
    s.replace("ge", "JH_e");
    s.replace("gè", "JH_è");
    s.replace("gé", "JH_é");
    s.replace("gi", "JH_i");
    s.replace("gì", "JH_ì");

    // Consonanti dure e digrammi rimanenti
    s.replace("ch", "k");
    s.replace("gh", "G_");
    s.replace("qu", "kw");
    s.replace("c", "k");
    s.replace("g", "G_");
    s.replace("z", "TS_");
    s.replace("h", "");

    s.replace("rr", "RR_");
    s.replace("r", "R_");

    const QString stressMark = QString(QChar(0x02C8)); // ˈ
    static const QRegularExpression rxWord("\\b([a-zA-Z_àèéìòùó]+)\\b");
    QString accentedText;
    int lastPos = 0;
    auto it = rxWord.globalMatch(s);
    while (it.hasNext()) {
        auto match = it.next();
        accentedText += s.mid(lastPos, match.capturedStart() - lastPos);
        QString word = match.captured(1);

        bool hasExplicitAccent = word.contains(QRegularExpression("[àèéìòùó]"));
        if (!hasExplicitAccent && word.length() >= 4) {
            QList<int> vowelPositions;
            for (int k = 0; k < word.length(); ++k) {
                if (QString("aeiou").contains(word[k])) {
                    vowelPositions.append(k);
                }
            }
            if (vowelPositions.size() >= 2) {
                int stressVowelIdx = vowelPositions[vowelPositions.size() - 2];
                word.insert(stressVowelIdx, stressMark);
            }
        }
        accentedText += word;
        lastPos = match.capturedEnd();
    }
    accentedText += s.mid(lastPos);
    s = accentedText;

    s.replace("à", stressMark + "a");
    s.replace("è", stressMark + QString(QChar(0x025B))); // ˈɛ
    s.replace("é", stressMark + "e");
    s.replace("ì", stressMark + "i");
    s.replace("ò", stressMark + QString(QChar(0x0254))); // ˈɔ
    s.replace("ó", stressMark + "o");
    s.replace("ù", stressMark + "u");

    const QString ipaCh = QString("t") + QChar(0x0283); // tʃ
    const QString ipaJh = QString("d") + QChar(0x0292); // dʒ
    const QString ipaSingleR = m_phonemeIdMap.contains(QString(QChar(0x027E)))
        ? QString(QChar(0x027E)) : QString("r");

    s.replace("GL_", QString(QChar(0x028E))); // ʎ
    s.replace("GN_", QString(QChar(0x0272))); // ɲ
    s.replace("SH_", QString(QChar(0x0283))); // ʃ
    s.replace("CH_", ipaCh);
    s.replace("JH_", ipaJh);
    s.replace("G_", QString(QChar(0x0261))); // ɡ
    s.replace("TS_", "ts");
    s.replace("RR_", "r");
    s.replace("R_", ipaSingleR);

    std::vector<int64_t> ids;

    if (m_phonemeIdMap.contains("^")) {
        for (int64_t id : m_phonemeIdMap.value("^")) ids.push_back(id);
    }
    if (m_phonemeIdMap.contains("_")) {
        for (int64_t id : m_phonemeIdMap.value("_")) ids.push_back(id);
    }

    auto appendSymbol = [&](const QString& sym) {
        if (m_phonemeIdMap.contains(sym)) {
            for (int64_t id : m_phonemeIdMap.value(sym)) ids.push_back(id);
            if (m_phonemeIdMap.contains("_")) {
                for (int64_t id : m_phonemeIdMap.value("_")) ids.push_back(id);
            }
        }
        };

    for (int i = 0; i < s.size(); ++i) {
        if (i + 1 < s.size()) {
            QString two = s.mid(i, 2);
            if (two == ipaCh || two == ipaJh || two == "ts") {
                if (m_phonemeIdMap.contains(two)) {
                    appendSymbol(two);
                    ++i;
                    continue;
                }
            }
        }

        QString one = s.mid(i, 1);
        appendSymbol(one);
    }

    if (m_phonemeIdMap.contains("$")) {
        for (int64_t id : m_phonemeIdMap.value("$")) ids.push_back(id);
    }

    return ids;
}

std::vector<float> TNeuralSpeaker::runVitsInference(const std::vector<int64_t>& phonemeIds)
{
    std::lock_guard<std::mutex> lock(m_engineMutex);
    if (!m_bReady.load() || !m_pSession || phonemeIds.empty()) {
        return {};
    }

    int64_t seqLen = static_cast<int64_t>(phonemeIds.size());
    float effectiveLengthScale = m_cfg.lengthScale / m_speedFactor.load();

    std::vector<int64_t> inputIds = phonemeIds;
    std::vector<int64_t> inputLengths = { seqLen };
    std::vector<float> scales = { m_cfg.noiseScale, effectiveLengthScale, m_cfg.noiseW };

    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    std::vector<int64_t> shapeInput = { 1, seqLen };
    std::vector<int64_t> shapeLengths = { 1 };
    std::vector<int64_t> shapeScales = { 3 };

    std::vector<Ort::Value> inputs;
    inputs.reserve(3);
    inputs.push_back(Ort::Value::CreateTensor<int64_t>(
        memInfo, inputIds.data(), inputIds.size(), shapeInput.data(), shapeInput.size()));
    inputs.push_back(Ort::Value::CreateTensor<int64_t>(
        memInfo, inputLengths.data(), inputLengths.size(), shapeLengths.data(), shapeLengths.size()));
    inputs.push_back(Ort::Value::CreateTensor<float>(
        memInfo, scales.data(), scales.size(), shapeScales.data(), shapeScales.size()));

    const char* inputNames[] = { "input", "input_lengths", "scales" };
    const char* outputNames[] = { "output" };

    auto outputs = m_pSession->Run(
        Ort::RunOptions{ nullptr },
        inputNames, inputs.data(), inputs.size(),
        outputNames, 1);

    if (outputs.empty() || !outputs.front().IsTensor()) {
        return {};
    }

    float* pcmData = outputs.front().GetTensorMutableData<float>();
    size_t sampleCount = outputs.front().GetTensorTypeAndShapeInfo().GetElementCount();

    return std::vector<float>(pcmData, pcmData + sampleCount);
}

QByteArray TNeuralSpeaker::encodeWavInMemory(const std::vector<float>& pcmFloat) const
{
    // Aggiunge 300 ms di silenzio in coda per evitare il taglio brusco di PlaySoundA / VITS
    const uint32_t tailSilenceSamples = static_cast<uint32_t>(m_cfg.sampleRate * 0.30f);
    const uint32_t audioSamples = static_cast<uint32_t>(pcmFloat.size());
    const uint32_t numSamples = audioSamples + tailSilenceSamples;

    const uint32_t dataBytes = numSamples * sizeof(int16_t);
    const uint32_t fileSize = 36 + dataBytes;
    const float gain = static_cast<float>(m_volume.load()) / 100.0f;

    QByteArray wav;
    wav.resize(44 + dataBytes);
    char* ptr = wav.data();

    auto writeStr = [&](int offset, const char* s) { memcpy(ptr + offset, s, 4); };
    auto writeU32 = [&](int offset, uint32_t v) { memcpy(ptr + offset, &v, 4); };
    auto writeU16 = [&](int offset, uint16_t v) { memcpy(ptr + offset, &v, 2); };

    writeStr(0, "RIFF");
    writeU32(4, fileSize);
    writeStr(8, "WAVE");
    writeStr(12, "fmt ");
    writeU32(16, 16);
    writeU16(20, 1);
    writeU16(22, 1);
    writeU32(24, m_cfg.sampleRate);
    writeU32(28, m_cfg.sampleRate * 2);
    writeU16(32, 2);
    writeU16(34, 16);
    writeStr(36, "data");
    writeU32(40, dataBytes);

    int16_t* samplesOut = reinterpret_cast<int16_t*>(ptr + 44);
    for (uint32_t i = 0; i < audioSamples; ++i) {
        float scaled = std::max(-1.0f, std::min(1.0f, pcmFloat[i] * gain));
        samplesOut[i] = static_cast<int16_t>(scaled * 32767.0f);
    }

    // Riempie la coda con tutti zero (silenzio)
    std::memset(samplesOut + audioSamples, 0, tailSilenceSamples * sizeof(int16_t));

    return wav;
}

void TNeuralSpeaker::workerSpeakTask(const QString& rawText, uint64_t jobId)
{
    try {
        if (m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            return;
        }

        QString adaptedText = adaptTextForSpeech(rawText);
        qDebug() << "[TNeuralSpeaker] Parla:" << adaptedText;

        auto ids = textToPiperPhonemeIds(adaptedText);
        if (m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            return;
        }
        if (ids.empty()) {
            if (m_currentJobId.load() == jobId && m_bSpeaking.exchange(false)) {
                emit speechFinished();
            }
            return;
        }

        std::vector<float> pcm = runVitsInference(ids);
        if (m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            return;
        }
        if (pcm.empty()) {
            if (m_currentJobId.load() == jobId && m_bSpeaking.exchange(false)) {
                emit speechFinished();
            }
            return;
        }

        QByteArray localWav = encodeWavInMemory(pcm);

        if (!m_bStopRequested.load() && m_currentJobId.load() == jobId) {
            m_wavMemoryBuffer = std::move(localWav);
            PlaySoundA(m_wavMemoryBuffer.constData(), nullptr, SND_MEMORY | SND_ASYNC);

            while (!m_bStopRequested.load() && m_currentJobId.load() == jobId) {
                QThread::msleep(30);
                if (PlaySoundA(nullptr, nullptr, SND_MEMORY | SND_NOSTOP)) {
                    break;
                }
            }

            if (m_bStopRequested.load() || m_currentJobId.load() != jobId) {
                PlaySoundA(nullptr, nullptr, 0);
            }
        }
    }
    catch (const Ort::Exception& e) {
        qWarning() << "[TNeuralSpeaker] Errore ONNX:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
    }
    catch (const std::exception& e) {
        qWarning() << "[TNeuralSpeaker] Errore:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
    }

    if (m_currentJobId.load() == jobId && m_bSpeaking.exchange(false)) {
        emit speechFinished();
    }
}


void TNeuralSpeaker::Silence(int nMilliseconds)
{
    if (nMilliseconds <= 0) {
        return;
    }

    // Ferma eventuali riproduzioni o worker attivi senza emettere speechFinished()
    stopInternal(false);

    // Usa il sampleRate reale letto dal file config di Piper (es. 22050)
    const int sampleRate = (m_cfg.sampleRate > 0) ? m_cfg.sampleRate : 22050;
    const size_t numSamples = static_cast<size_t>((sampleRate * nMilliseconds) / 1000);

    // Vettore di zeri (silenzio digitale assoluto)
    std::vector<float> silentPcm(numSamples, 0.0f);

    // Salva nel membro esistente m_wavMemoryBuffer così resta valido in memoria per SND_ASYNC
    m_wavMemoryBuffer = encodeWavInMemory(silentPcm);

    PlaySoundA(m_wavMemoryBuffer.constData(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
