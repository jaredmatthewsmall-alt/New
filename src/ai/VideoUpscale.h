// Upscaling a video: every frame is decoded with FFmpeg, enlarged with the Upscaler, and encoded
// again (Intel Quick Sync, Media Foundation or another hardware encoder when there is one). The
// sound is copied as it is, without re-encoding.
#pragma once

#include <QSize>
#include <QString>

#include <functional>

class Upscaler;

namespace VideoUpscale {

// Whether Pillar was built with FFmpeg's libraries for this (and why not)
bool available(QString *why = nullptr);

struct Info {
    bool ok = false;
    QSize size;              // as stored (before any rotation)
    double fps = 0, seconds = 0;
    qint64 frames = 0;       // counted or estimated
    bool audio = false;
    QString videoCodec, audioCodec, error;
};
Info probe(const QString &path, bool countFrames = false);

struct Result {
    bool ok = false, cancelled = false;
    QString path;            // the file made (the extension may change to .mkv when the sound needs it)
    QString encoder;         // FFmpeg's name for the encoder used, e.g. h264_qsv
    qint64 frames = 0;
    QString error;
};
// progress(fraction, text) is called after each frame; returning false cancels and removes the file
Result run(Upscaler &up, const QString &in, const QString &out, QSize target,
           const std::function<bool(double, const QString &)> &progress = {});

// A short clip with moving shapes (and a tone when audio is on), for the self-test
bool makeTestClip(const QString &path, QSize size, int frames, int fps, bool audio, QString *error = nullptr);

}  // namespace VideoUpscale
