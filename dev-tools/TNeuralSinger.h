// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QMap>
#include <QFuture>
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>

namespace Ort {
    struct Env;
    struct Session;
    struct SessionOptions;
}

class TNeuralSinger : public QObject
{
    Q_OBJECT

public:
    enum class Language {
        Italian,
        English
    };
    Q_ENUM(Language)

        enum class Dialect {
        None,
        Barese
    };
    Q_ENUM(Dialect)

        explicit TNeuralSinger(Language lang = Language::Italian,
            Dialect dialect = Dialect::Barese,
            const QString& modelSubDir = QString(),
            QObject* parent = nullptr);
    ~TNeuralSinger() override;

    bool Init();
    bool IsReady() const { return m_bReady.load(); }

    void SetLanguageAndDialect(Language lang, Dialect dialect, const QString& newModelSubDir = QString());
    Language GetLanguage() const { return m_language; }
    Dialect GetDialect() const { return m_dialect; }
    void SetVolume(int volume); // 0 - 100

    void Sing(const QString& text);
    void Stop();

    bool IsSinging() const { return m_bSinging.load(); }

signals:
    void singingStarted();
    void singingFinished();
    void errorOccurred(const QString& reason);

private:
    struct EngineConfig {
        QString relativeModelDir = "models/singer_it";
        QString acousticFile = "acoustic.onnx";
        QString vocoderFile = "vocoder.onnx";
        QString phonemesFile = "phonemes.json";
        QString speakerEmbedFile = "Standard.emb";
        int cpuThreads = 2;
        int sampleRate = 44100;
        int hopSize = 512;
        int64_t italianLangId = 7;
        int64_t diffusionSteps = 10; // Ottimale per CPU su VMware
    };

    struct NoteEvent {
        QString syllable;
        std::vector<int64_t> phonemeIds;
        int64_t midiNote;
        float durationSec;
    };

    QString defaultSubDirFor(Language lang, Dialect dialect) const;
    QString resolveModelDirectory() const;
    bool loadPhonemeDictionary(const QString& jsonPath);
    bool loadSpeakerEmbedding(const QString& embPath);
    QString adaptTextForSinging(const QString& rawText) const;
    std::vector<int64_t> syllabifyToPhonemeIds(const QString& syllable) const;
    std::vector<NoteEvent> composeMelody(const QString& text) const;
    std::vector<float> runNeuralInference(const std::vector<NoteEvent>& score);
    QByteArray encodeWavInMemory(const std::vector<float>& pcmFloat) const;
    void workerSingTask(const QString& rawText, uint64_t jobId);

private:
    EngineConfig m_cfg;
    Language m_language = Language::Italian;
    Dialect m_dialect = Dialect::Barese;
    std::atomic<int> m_volume{ 100 };

    mutable std::mutex m_engineMutex;
    std::unique_ptr<Ort::Env> m_pEnv;
    std::unique_ptr<Ort::SessionOptions> m_pSessionOpts;
    std::unique_ptr<Ort::Session> m_pAcousticSession;
    std::unique_ptr<Ort::Session> m_pVocoderSession;

    QMap<QString, int64_t> m_phonemeToId;
    std::vector<float> m_speakerEmbed; // 384 float da Standard.emb
    QByteArray m_wavMemoryBuffer;

    QFuture<void> m_workerFuture;
    std::atomic<uint64_t> m_currentJobId{ 0 };
    std::atomic<bool> m_bReady{ false };
    std::atomic<bool> m_bSinging{ false };
    std::atomic<bool> m_bStopRequested{ false };
};
