// Audio routing, built for Dante: Dante Virtual Soundcard (and Dante AVIO adapters) appear in Windows
// as ordinary sound devices, so Pillar can
//   - play its media sound (videos, songs) into Dante, by picking the device media sound goes to, and
//   - bring audio in from Dante: each "route" takes a channel pair of an input device (say Dante
//     channels 3–4 from the sound desk) and plays it out of a channel pair of an output device.
// settings.audio = { mediaDevice: id, mediaDeviceName,
//                    routes: [{ id, name, enabled, inDevice, inDeviceName, inChannel (1-based first channel),
//                               mono, outDevice, outDeviceName, outChannel, gain (0..2) }] }
// Devices are kept by id and found again by name when the id changes (Dante Virtual Soundcard
// restarted, a USB adapter moved to another port).
#pragma once

#include "core/Common.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QHash>
#include <QList>
#include <QObject>
#include <QTimer>

#include <memory>
#include <vector>

class MediaEngine;
class QAudioSink;
class QAudioSource;
class QIODevice;

namespace AudioDevices {
QList<QAudioDevice> outputs();
QList<QAudioDevice> inputs();
// Dante Virtual Soundcard ("DVS Receive 1-2 (Dante Virtual Soundcard)", …) or a Dante adapter
bool isDante(const QAudioDevice &d);
QString key(const QAudioDevice &d);                  // id as saved in settings
// by id, then by name; a null device when neither is there
QAudioDevice find(bool input, const QString &id, const QString &name);
int channels(const QAudioDevice &d);                 // most channels the device offers (at least 1)
}

// Picks channels out of one interleaved buffer and writes them into another, whatever the sample
// formats (unsigned 8-bit, 16-bit, 32-bit, float). inFirst/outFirst are 0-based. Returns the peak level.
float routeSamples(const char *in, int frames, const QAudioFormat &inFmt, int inFirst, bool mono,
                   char *out, const QAudioFormat &outFmt, int outFirst, float gain);

class AudioRoute : public QObject {
    Q_OBJECT
public:
    explicit AudioRoute(const Json &cfg, QObject *parent = nullptr);
    ~AudioRoute() override;
    bool running() const { return source_ != nullptr; }
    QString status() const { return status_; }
    float level();                  // input peak since the last call, 0..1
    qint64 framesPassed() const { return frames_; }
    const Json &cfg() const { return cfg_; }
    void setGain(float g) { gain_ = g; }

private:
    void start();
    void pump();
    Json cfg_;
    QString status_;
    QAudioSource *source_ = nullptr;
    QAudioSink *sink_ = nullptr;
    QIODevice *in_ = nullptr, *out_ = nullptr;
    QAudioFormat inFmt_, outFmt_;
    int inFirst_ = 0, outFirst_ = 0;
    bool mono_ = false;
    float gain_ = 1, peak_ = 0;
    qint64 frames_ = 0;
    QByteArray inBuf_, outBuf_;
};

class AudioRouter : public QObject {
    Q_OBJECT
public:
    explicit AudioRouter(MediaEngine *engine, QObject *parent = nullptr);
    ~AudioRouter() override;
    void setSettings(const Json &audio);
    QString mediaDeviceName() const;                 // where media sound is going now
    AudioRoute *route(const QString &id) const;
    QString status(const QString &id) const;

signals:
    void devicesChanged();

private:
    void apply();
    MediaEngine *engine_;
    Json cfg_;
    std::vector<std::unique_ptr<AudioRoute>> routes_;
    QTimer settle_;
    bool applied_ = false;
};
