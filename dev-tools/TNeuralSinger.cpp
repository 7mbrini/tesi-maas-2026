// Copyright (c) 2026 Francesco Settembrini

#include "TNeuralSinger.h"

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
#include <cmath>
#include <cstring>

TNeuralSinger::TNeuralSinger(Language lang,
    Dialect dialect,
    const QString& modelSubDir,
    QObject* parent)
    : QObject(parent),
    m_language(lang),
    m_dialect(dialect)
{
    m_cfg.relativeModelDir = modelSubDir.isEmpty()
        ? defaultSubDirFor(lang, dialect)
        : modelSubDir;
    m_cfg.diffusionSteps = 20;
}

TNeuralSinger::~TNeuralSinger()
{
    Stop();
    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }
}

QString TNeuralSinger::defaultSubDirFor(Language lang, Dialect dialect) const
{
    if (lang == Language::English) {
        return "models/singer_en";
    }
    return (dialect == Dialect::Barese) ? "models/singer_bari" : "models/singer_it";
}

void TNeuralSinger::SetLanguageAndDialect(Language lang, Dialect dialect, const QString& newModelSubDir)
{
    Stop();
    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }

    std::lock_guard<std::mutex> lock(m_engineMutex);
    m_language = lang;
    m_dialect = dialect;

    QString targetDir = newModelSubDir.isEmpty()
        ? defaultSubDirFor(lang, dialect)
        : newModelSubDir;

    if (targetDir != m_cfg.relativeModelDir) {
        m_cfg.relativeModelDir = targetDir;
        m_pAcousticSession.reset();
        m_pVocoderSession.reset();
        m_phonemeToId.clear();
        m_speakerEmbed.clear();
        m_bReady = false;
    }
}

void TNeuralSinger::SetVolume(int volume)
{
    m_volume = std::max(0, std::min(100, volume));
}

QString TNeuralSinger::resolveModelDirectory() const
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

bool TNeuralSinger::Init()
{
    std::lock_guard<std::mutex> lock(m_engineMutex);

    if (m_bReady.load()) {
        return true;
    }

    QString modelDir = resolveModelDirectory();
    QDir dir(modelDir);

    QString acousticPath = dir.filePath(m_cfg.acousticFile);
    QString vocoderPath = dir.filePath(m_cfg.vocoderFile);
    QString dictPath = dir.filePath(m_cfg.phonemesFile);
    QString embPath = dir.filePath(m_cfg.speakerEmbedFile);

    if (!QFile::exists(acousticPath) || !QFile::exists(vocoderPath) || !QFile::exists(dictPath)) {
        qWarning() << "[TNeuralSinger] Modelli ONNX non trovati in:" << modelDir;
        return false;
    }

    if (!loadPhonemeDictionary(dictPath)) {
        qWarning() << "[TNeuralSinger] Dizionario fonemi non valido:" << dictPath;
        return false;
    }

    if (!loadSpeakerEmbedding(embPath)) {
        m_speakerEmbed.assign(384, 0.0f);
    }

    try {
        if (!m_pEnv) {
            m_pEnv = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "MaaS_Bari_AtomicSinger");
        }
        m_pSessionOpts = std::make_unique<Ort::SessionOptions>();
        m_pSessionOpts->SetIntraOpNumThreads(m_cfg.cpuThreads);
        m_pSessionOpts->SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

        m_pAcousticSession = std::make_unique<Ort::Session>(
            *m_pEnv, acousticPath.toStdWString().c_str(), *m_pSessionOpts);

        m_pVocoderSession = std::make_unique<Ort::Session>(
            *m_pEnv, vocoderPath.toStdWString().c_str(), *m_pSessionOpts);

        m_bReady = true;
        qDebug() << "[TNeuralSinger] Nishiren ONNX pronto (CPU) da:" << modelDir;
        return true;
    }
    catch (const Ort::Exception& e) {
        m_pAcousticSession.reset();
        m_pVocoderSession.reset();
        m_bReady = false;
        qWarning() << "[TNeuralSinger] Errore ONNX Init:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
        return false;
    }
    catch (const std::exception& e) {
        m_pAcousticSession.reset();
        m_pVocoderSession.reset();
        m_bReady = false;
        qWarning() << "[TNeuralSinger] Errore std Init:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
        return false;
    }
}

bool TNeuralSinger::loadPhonemeDictionary(const QString& jsonPath)
{
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    try {
        auto j = nlohmann::json::parse(file.readAll().toStdString());
        m_phonemeToId.clear();
        for (auto& [key, val] : j.items()) {
            m_phonemeToId.insert(QString::fromStdString(key), val.get<int64_t>());
        }
        return !m_phonemeToId.isEmpty();
    }
    catch (...) {
        m_phonemeToId.clear();
        return false;
    }
}

bool TNeuralSinger::loadSpeakerEmbedding(const QString& embPath)
{
    QFile file(embPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QByteArray raw = file.readAll();
    if (raw.size() < static_cast<int>(384 * sizeof(float))) {
        return false;
    }
    m_speakerEmbed.resize(384);
    std::memcpy(m_speakerEmbed.data(), raw.constData(), 384 * sizeof(float));
    return true;
}

void TNeuralSinger::Sing(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }

    if (!m_bReady.load() && !Init()) {
        return;
    }

    Stop();
    if (m_workerFuture.isRunning()) {
        m_workerFuture.waitForFinished();
    }

    m_bStopRequested = false;
    m_bSinging = true;
    uint64_t jobId = ++m_currentJobId;

    emit singingStarted();

    m_workerFuture = QtConcurrent::run([this, text, jobId]() {
        workerSingTask(text, jobId);
        });
}

void TNeuralSinger::Stop()
{
    m_bStopRequested = true;
    ++m_currentJobId;
    PlaySoundA(nullptr, nullptr, 0);

    if (m_bSinging.exchange(false)) {
        emit singingFinished();
    }
}
QString TNeuralSinger::adaptTextForSinging(const QString& rawText) const
{
    QString text = rawText.toLower().trimmed();

    if (m_language != Language::Italian || m_dialect == Dialect::None) {
        return text;
    }

    if (m_dialect == Dialect::Barese) {
        static const QList<QPair<QRegularExpression, QString>> bareseRules = {
            { QRegularExpression("\\bsvolta a destra\\b|\\bgira a destra\\b"), "gire a destre" },
            { QRegularExpression("\\bsvolta a sinistra\\b|\\bgira a sinistra\\b"), "gire a senestre" },
            { QRegularExpression("\\bprosegui dritto\\b|\\bvai dritto\\b"), "tire dritte" },
            { QRegularExpression("\\balla rotonda\\b"), "alla retonne" },
            { QRegularExpression("\\bprendi l'autobus\\b|\\bprendi il bus\\b"), "pigghie u pulman" },
            { QRegularExpression("\\bprendi il treno\\b"), "pigghie u trene" },
            { QRegularExpression("\\bprendi la\\b"), "pigghie a" },
            { QRegularExpression("\\bprendi il\\b"), "pigghie u" },
            { QRegularExpression("\\bscendi alla fermata\\b"), "scinne alla fermate" },
            { QRegularExpression("\\bsei arrivato a destinazione\\b"), "si arrevate! mo scinne!" },
            { QRegularExpression("\\bverso\\b"), "mberze" },
            { QRegularExpression("\\bvia\\b"), "vie" },
            { QRegularExpression("\\bpiazza\\b"), "chiazze" },
            { QRegularExpression("\\blungomare\\b"), "lunghemare" },
            { QRegularExpression("\\bcento\\b"), "cinde" },
            { QRegularExpression("\\bmetri\\b"), "metre" },
            { QRegularExpression("\\bminuti\\b"), "menute" }
        };

        for (const auto& rule : bareseRules) {
            text.replace(rule.first, rule.second);
        }

        text.replace(QRegularExpression("\\bil\\b|\\blo\\b"), "u");
        text.replace(QRegularExpression("\\bla\\b"), "a");
        text.replace(QRegularExpression("\\bi\\b|\\bgli\\b"), "le");

        text.replace("nd", "nn");
        text.replace("mb", "mm");
        text.replace("nt", "nd");
        text.replace(QRegularExpression("([a-z]{4,})[ao]\\b"), "\\1e");
    }

    return text;
}

std::vector<int64_t> TNeuralSinger::syllabifyToPhonemeIds(const QString& syllable) const
{
    QString s = syllable.toLower();
    s.replace("à", "a").replace("è", "e").replace("é", "e")
        .replace("ì", "i").replace("ò", "o").replace("ù", "u");

    s.replace("gli", "GLI_");
    s.replace("gn", "GN_");
    s.replace("sce", "SH_e").replace("sci", "SH_i");
    s.replace("ce", "CH_e").replace("ci", "CH_i");
    s.replace("ge", "JH_e").replace("gi", "JH_i");
    s.replace("ch", "k").replace("gh", "g");
    s.replace("c", "k");
    s.replace("q", "k");
    s.replace("z", "ts");
    s.replace("rr", "RR_");

    std::vector<int64_t> ids;
    int i = 0;
    while (i < s.size()) {
        QString token;
        if (s.mid(i).startsWith("GLI_")) { token = "it/gl"; i += 4; }
        else if (s.mid(i).startsWith("GN_")) { token = "it/gn"; i += 3; }
        else if (s.mid(i).startsWith("SH_")) { token = "it/sh"; i += 3; }
        else if (s.mid(i).startsWith("CH_")) { token = "it/ch"; i += 3; }
        else if (s.mid(i).startsWith("JH_")) { token = "en/jh"; i += 3; }
        else if (s.mid(i).startsWith("RR_")) { token = "it/rr"; i += 3; }
        else if (s.mid(i).startsWith("ts")) { token = "it/ts"; i += 2; }
        else {
            QChar ch = s.at(i);
            token = QString("it/") + ch;
            i += 1;
        }

        if (m_phonemeToId.contains(token)) {
            ids.push_back(m_phonemeToId.value(token));
        }
    }
    return ids;
}

std::vector<TNeuralSinger::NoteEvent> TNeuralSinger::composeMelody(const QString& text) const
{
    static const QRegularExpression rxSyllable(
        "([bcdfghlmnpqrstvz]*[aeiouàèéìòù]+(?:[bcdfghlmnpqrstvz]+(?![aeiouàèéìòù]))?)",
        QRegularExpression::CaseInsensitiveOption);

    std::vector<int64_t> theme;
    if (text.contains("arrevate") || text.contains("destinazione")) {
        theme = { 60, 64, 67, 72, 72 };
    }
    else if (text.contains("destre") || text.contains("senestre") || text.contains("svolta")) {
        theme = { 60, 62, 64, 67, 69, 67 };
    }
    else {
        theme = { 60, 64, 67, 69, 67, 64, 62, 60 };
    }

    std::vector<NoteEvent> score;

    if (m_phonemeToId.contains("SP")) {
        score.push_back({ "SP",{ m_phonemeToId.value("SP") }, 0, 0.14f });
    }

    QStringList words = text.split(QRegularExpression("[^a-zàèéìòù']+"), Qt::SkipEmptyParts);
    int noteIdx = 0;

    for (int w = 0; w < words.size(); ++w) {
        auto it = rxSyllable.globalMatch(words[w]);
        QStringList wordSyllables;
        while (it.hasNext()) {
            wordSyllables << it.next().captured(1);
        }

        for (int s = 0; s < wordSyllables.size(); ++s) {
            auto ids = syllabifyToPhonemeIds(wordSyllables[s]);
            if (!ids.empty()) {
                bool isLastSyllableOfPhrase = (w == words.size() - 1) && (s == wordSyllables.size() - 1);
                NoteEvent ev;
                ev.syllable = wordSyllables[s];
                ev.phonemeIds = std::move(ids);
                ev.midiNote = theme[noteIdx % theme.size()];
                ev.durationSec = isLastSyllableOfPhrase ? 0.55f : 0.30f;
                score.push_back(std::move(ev));
                ++noteIdx;
            }
        }

        if (w < words.size() - 1 && m_phonemeToId.contains("SP")) {
            score.push_back({ "SP",{ m_phonemeToId.value("SP") }, 0, 0.045f });
        }
    }

    if (m_phonemeToId.contains("SP")) {
        score.push_back({ "SP",{ m_phonemeToId.value("SP") }, 0, 0.18f });
    }

    return score;
}
std::vector<float> TNeuralSinger::runNeuralInference(const std::vector<NoteEvent>& score)
{
    std::lock_guard<std::mutex> lock(m_engineMutex);
    if (!m_bReady.load() || !m_pAcousticSession || !m_pVocoderSession) {
        return {};
    }

    auto isVowelOrPause = [](int64_t id) {
        return id == 1 || id == 2 ||
            id == 196 || id == 200 || id == 201 ||
            id == 204 || id == 210 || id == 211 || id == 217;
        };

    const double framesPerSec = static_cast<double>(m_cfg.sampleRate) / static_cast<double>(m_cfg.hopSize);

    std::vector<int64_t> tokens;
    std::vector<int64_t> languages;
    std::vector<int64_t> durationsFrames;
    std::vector<float> f0PerFrame;

    for (const auto& note : score) {
        int64_t totalNoteFrames = std::max<int64_t>(
            static_cast<int64_t>(note.phonemeIds.size()) * 4,
            static_cast<int64_t>(std::llround(note.durationSec * framesPerSec)));

        int nConsonants = 0;
        int nVowels = 0;
        for (int64_t id : note.phonemeIds) {
            if (isVowelOrPause(id)) ++nVowels;
            else ++nConsonants;
        }

        const int64_t consFrames = 4;
        int64_t remainingForVowels = std::max<int64_t>(
            nVowels * 6,
            totalNoteFrames - (nConsonants * consFrames));
        int64_t vowelFramesEach = (nVowels > 0) ? (remainingForVowels / nVowels) : consFrames;

        float baseFreqHz = (note.midiNote > 0)
            ? static_cast<float>(440.0 * std::pow(2.0, (static_cast<double>(note.midiNote) - 69.0) / 12.0))
            : 0.0f;

        int64_t frameInNote = 0;
        for (size_t k = 0; k < note.phonemeIds.size(); ++k) {
            int64_t phId = note.phonemeIds[k];
            int64_t phFrames = isVowelOrPause(phId) ? vowelFramesEach : consFrames;

            tokens.push_back(phId);
            languages.push_back(m_cfg.italianLangId);
            durationsFrames.push_back(phFrames);

            for (int64_t f = 0; f < phFrames; ++f) {
                float f0Val = baseFreqHz;
                if (baseFreqHz > 0.0f && frameInNote > 12) {
                    double t = static_cast<double>(frameInNote) / framesPerSec;
                    double vibratoSemitones = 0.15 * std::sin(2.0 * 3.14159265 * 5.5 * t);
                    f0Val = static_cast<float>(baseFreqHz * std::pow(2.0, vibratoSemitones / 12.0));
                }
                f0PerFrame.push_back(f0Val);
                ++frameInNote;
            }
        }
    }

    const int64_t nPhonemes = static_cast<int64_t>(tokens.size());
    const int64_t nFrames = static_cast<int64_t>(f0PerFrame.size());
    if (nPhonemes == 0 || nFrames == 0) {
        return {};
    }

    std::vector<float> breathiness(nFrames, 0.0f);
    std::vector<float> voicing(nFrames, 0.0f);
    std::vector<float> tension(nFrames, 0.15f);
    std::vector<float> gender(nFrames, 0.0f);
    std::vector<float> velocity(nFrames, 1.0f);

    std::vector<float> spkEmbedFrames(nFrames * 384);
    for (int64_t f = 0; f < nFrames; ++f) {
        std::memcpy(&spkEmbedFrames[f * 384], m_speakerEmbed.data(), 384 * sizeof(float));
    }

    int64_t stepsVal = m_cfg.diffusionSteps;

    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    std::vector<int64_t> shapePhonemes = { 1, nPhonemes };
    std::vector<int64_t> shapeFrames = { 1, nFrames };
    std::vector<int64_t> shapeSpk = { 1, nFrames, 384 };

    std::vector<Ort::Value> acousticInputs;
    acousticInputs.reserve(11);
    acousticInputs.push_back(Ort::Value::CreateTensor<int64_t>(memInfo, tokens.data(), tokens.size(), shapePhonemes.data(), shapePhonemes.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<int64_t>(memInfo, languages.data(), languages.size(), shapePhonemes.data(), shapePhonemes.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<int64_t>(memInfo, durationsFrames.data(), durationsFrames.size(), shapePhonemes.data(), shapePhonemes.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, f0PerFrame.data(), f0PerFrame.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, breathiness.data(), breathiness.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, voicing.data(), voicing.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, tension.data(), tension.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, gender.data(), gender.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, velocity.data(), velocity.size(), shapeFrames.data(), shapeFrames.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<float>(memInfo, spkEmbedFrames.data(), spkEmbedFrames.size(), shapeSpk.data(), shapeSpk.size()));
    acousticInputs.push_back(Ort::Value::CreateTensor<int64_t>(memInfo, &stepsVal, 1, nullptr, 0));

    const char* acousticInNames[] = {
        "tokens", "languages", "durations", "f0",
        "breathiness", "voicing", "tension", "gender",
        "velocity", "spk_embed", "steps"
    };
    const char* acousticOutNames[] = { "mel" };

    auto melOutputs = m_pAcousticSession->Run(
        Ort::RunOptions{ nullptr },
        acousticInNames, acousticInputs.data(), acousticInputs.size(),
        acousticOutNames, 1);

    if (melOutputs.empty() || !melOutputs.front().IsTensor()) {
        return {};
    }

    std::vector<Ort::Value> vocoderInputs;
    vocoderInputs.reserve(2);
    vocoderInputs.push_back(std::move(melOutputs.front()));
    vocoderInputs.push_back(Ort::Value::CreateTensor<float>(
        memInfo, f0PerFrame.data(), f0PerFrame.size(), shapeFrames.data(), shapeFrames.size()));

    Ort::AllocatorWithDefaultOptions allocator;
    auto vocOutNameAlloc = m_pVocoderSession->GetOutputNameAllocated(0, allocator);
    const char* vocoderInNames[] = { "mel", "f0" };
    const char* vocoderOutNames[] = { vocOutNameAlloc.get() };

    auto audioOutputs = m_pVocoderSession->Run(
        Ort::RunOptions{ nullptr },
        vocoderInNames, vocoderInputs.data(), vocoderInputs.size(),
        vocoderOutNames, 1);

    if (audioOutputs.empty() || !audioOutputs.front().IsTensor()) {
        return {};
    }

    float* pcmData = audioOutputs.front().GetTensorMutableData<float>();
    size_t sampleCount = audioOutputs.front().GetTensorTypeAndShapeInfo().GetElementCount();

    return std::vector<float>(pcmData, pcmData + sampleCount);
}
QByteArray TNeuralSinger::encodeWavInMemory(const std::vector<float>& pcmFloat) const
{
    const uint32_t numSamples = static_cast<uint32_t>(pcmFloat.size());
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
    for (uint32_t i = 0; i < numSamples; ++i) {
        float scaled = std::max(-1.0f, std::min(1.0f, pcmFloat[i] * gain));
        samplesOut[i] = static_cast<int16_t>(scaled * 32767.0f);
    }

    return wav;
}

void TNeuralSinger::workerSingTask(const QString& rawText, uint64_t jobId)
{
    try {
        if (m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            return;
        }

        QString adaptedText = adaptTextForSinging(rawText);
        qDebug() << "[TNeuralSinger] Canto:" << adaptedText;

        auto score = composeMelody(adaptedText);
        if (score.empty() || m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            if (m_bSinging.exchange(false)) emit singingFinished();
            return;
        }

        std::vector<float> pcm = runNeuralInference(score);
        if (pcm.empty() || m_bStopRequested.load() || m_currentJobId.load() != jobId) {
            if (m_bSinging.exchange(false)) emit singingFinished();
            return;
        }

        QByteArray localWav = encodeWavInMemory(pcm);

        if (!m_bStopRequested.load() && m_currentJobId.load() == jobId) {
            m_wavMemoryBuffer = std::move(localWav);
            PlaySoundA(m_wavMemoryBuffer.constData(), nullptr, SND_MEMORY | SND_SYNC);
        }
    }
    catch (const Ort::Exception& e) {
        qWarning() << "[TNeuralSinger] Errore ONNX:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
    }
    catch (const std::exception& e) {
        qWarning() << "[TNeuralSinger] Errore:" << e.what();
        emit errorOccurred(QString::fromUtf8(e.what()));
    }

    if (m_currentJobId.load() == jobId && m_bSinging.exchange(false)) {
        emit singingFinished();
    }
}
