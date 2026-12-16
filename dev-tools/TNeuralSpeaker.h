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

class TNeuralSpeaker : public QObject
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

        explicit TNeuralSpeaker(Language lang = Language::Italian,
            Dialect dialect = Dialect::None,
            const QString& modelSubDir = "models/speaker_it",
            QObject* parent = nullptr);
    ~TNeuralSpeaker() override;

    bool Init();
    bool IsReady() const { return m_bReady.load(); }

    void Silence(int nMilliseconds);

    void SetLanguageAndDialect(Language lang, Dialect dialect, const QString& newModelSubDir = QString());
    Language GetLanguage() const { return m_language; }
    Dialect GetDialect() const { return m_dialect; }
    void SetVolume(int volume);
    void SetSpeechRate(float rate);

    void Speak(const QString& text);
    void Stop();

    bool IsSpeaking() const { return m_bSpeaking.load(); }

signals:
    void speechStarted();
    void speechFinished();
    void errorOccurred(const QString& reason);

private:
    struct PiperConfig {
        QString relativeModelDir = "models/speaker_it";
        QString modelFile = "tts.onnx";
        QString configFile = "tts.onnx.json";
        int cpuThreads = 2;
        int sampleRate = 22050;
        float noiseScale = 0.667f;
        float lengthScale = 1.0f;
        float noiseW = 0.8f;
    };

    QString resolveModelDirectory() const;
    bool loadPiperConfig(const QString& jsonPath);
    QString adaptTextForSpeech(const QString& rawText) const;
    std::vector<int64_t> textToPiperPhonemeIds(const QString& text) const;
    std::vector<float> runVitsInference(const std::vector<int64_t>& phonemeIds);
    QByteArray encodeWavInMemory(const std::vector<float>& pcmFloat) const;
    void workerSpeakTask(const QString& rawText, uint64_t jobId);

private:
    void stopInternal(bool emitFinishedSignal);
    QString spellCodeLLLNNNNN(const QString& letters, const QString& digits) const;

private:
    PiperConfig m_cfg;
    Language m_language = Language::Italian;
    Dialect m_dialect = Dialect::None;
    std::atomic<int> m_volume{ 100 };
    std::atomic<float> m_speedFactor{ 1.0f };

    mutable std::mutex m_engineMutex;
    std::unique_ptr<Ort::Env> m_pEnv;
    std::unique_ptr<Ort::SessionOptions> m_pSessionOpts;
    std::unique_ptr<Ort::Session> m_pSession;

    QMap<QString, std::vector<int64_t>> m_phonemeIdMap;
    QByteArray m_wavMemoryBuffer;

    QFuture<void> m_workerFuture;
    std::atomic<uint64_t> m_currentJobId{ 0 };
    std::atomic<bool> m_bReady{ false };
    std::atomic<bool> m_bSpeaking{ false };
    std::atomic<bool> m_bStopRequested{ false };
};
