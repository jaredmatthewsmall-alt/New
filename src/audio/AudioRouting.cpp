#include "AudioRouting.h"

#include "render/MediaLayer.h"

#include <QAudioSink>
#include <QAudioSource>
#include <QMediaDevices>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace AudioDevices {

QList<QAudioDevice> outputs() { return QMediaDevices::audioOutputs(); }
QList<QAudioDevice> inputs() { return QMediaDevices::audioInputs(); }

bool isDante(const QAudioDevice &d) {
    const QString n = d.description();
    return n.contains("Dante", Qt::CaseInsensitive) || n.startsWith("DVS ", Qt::CaseInsensitive);
}

QString key(const QAudioDevice &d) { return QString::fromUtf8(d.id()); }

QAudioDevice find(bool input, const QString &id, const QString &name) {
    const auto list = input ? inputs() : outputs();
    if (!id.isEmpty())
        for (const auto &d : list)
            if (key(d) == id) return d;
    if (!name.isEmpty())
        for (const auto &d : list)
            if (d.description() == name) return d;
    return QAudioDevice();
}

// The device's own layout (on Windows the channel count set for it, e.g. in Dante Virtual Soundcard);
// the most it reports can be more than it will open with
int channels(const QAudioDevice &d) {
    const int pref = d.preferredFormat().channelCount();
    return std::clamp(pref > 0 ? pref : d.maximumChannelCount(), 1, 64);
}

}  // namespace AudioDevices

namespace {

float readSample(const char *p, QAudioFormat::SampleFormat f) {
    switch (f) {
    case QAudioFormat::UInt8: return (float(*reinterpret_cast<const quint8 *>(p)) - 128.f) / 128.f;
    case QAudioFormat::Int16: { qint16 v; std::memcpy(&v, p, 2); return float(v) / 32768.f; }
    case QAudioFormat::Int32: { qint32 v; std::memcpy(&v, p, 4); return float(double(v) / 2147483648.0); }
    case QAudioFormat::Float: { float v; std::memcpy(&v, p, 4); return v; }
    default: return 0;
    }
}

void writeSample(char *p, QAudioFormat::SampleFormat f, float v) {
    v = std::clamp(v, -1.f, 1.f);
    switch (f) {
    case QAudioFormat::UInt8: *reinterpret_cast<quint8 *>(p) = quint8(std::lround(v * 127.f + 128.f)); break;
    case QAudioFormat::Int16: { const qint16 s = qint16(std::lround(v * 32767.f)); std::memcpy(p, &s, 2); break; }
    case QAudioFormat::Int32: { const qint32 s = qint32(std::llround(double(v) * 2147483647.0)); std::memcpy(p, &s, 4); break; }
    case QAudioFormat::Float: std::memcpy(p, &v, 4); break;
    default: break;
    }
}

// 48 kHz like the Dante network, as many channels as the device has, in the best sample format it takes
QAudioFormat formatFor(const QAudioDevice &d) {
    QAudioFormat f;
    f.setSampleRate(48000);
    f.setChannelCount(AudioDevices::channels(d));
    for (auto s : {QAudioFormat::Float, QAudioFormat::Int32, QAudioFormat::Int16}) {
        f.setSampleFormat(s);
        if (d.isFormatSupported(f)) return f;
    }
    QAudioFormat p = d.preferredFormat();
    if (p.sampleFormat() == QAudioFormat::Unknown) p.setSampleFormat(QAudioFormat::Int16);
    return p;
}

QString deviceLabel(const Json &cfg, const char *nameKey, const char *fallback) {
    const QString n = pj::str(cfg, nameKey);
    return n.isEmpty() ? QString(fallback) : n;
}

const Json &routesOf(const Json &audio) {
    static const Json none = Json::array();
    auto it = audio.find("routes");
    return it != audio.end() && it->is_array() ? *it : none;
}

}  // namespace

float routeSamples(const char *in, int frames, const QAudioFormat &inFmt, int inFirst, bool mono,
                   char *out, const QAudioFormat &outFmt, int outFirst, float gain) {
    const int inCh = inFmt.channelCount(), outCh = outFmt.channelCount();
    const int inBps = inFmt.bytesPerSample(), outBps = outFmt.bytesPerSample();
    const int inFrame = inFmt.bytesPerFrame(), outFrame = outFmt.bytesPerFrame();
    if (inCh <= 0 || outCh <= 0 || inBps <= 0 || outBps <= 0) return 0;
    const int a = std::clamp(inFirst, 0, inCh - 1), b = mono ? a : std::min(a + 1, inCh - 1);
    const int oa = std::clamp(outFirst, 0, outCh - 1), ob = std::min(oa + 1, outCh - 1);
    float peak = 0;
    for (int i = 0; i < frames; ++i) {
        const char *src = in + qsizetype(i) * inFrame;
        char *dst = out + qsizetype(i) * outFrame;
        const float l = readSample(src + a * inBps, inFmt.sampleFormat());
        const float r = readSample(src + b * inBps, inFmt.sampleFormat());
        peak = std::max({peak, std::fabs(l), std::fabs(r)});
        for (int c = 0; c < outCh; ++c) writeSample(dst + c * outBps, outFmt.sampleFormat(), 0);
        if (oa == ob) {   // a one-channel output: the pair mixed down
            writeSample(dst + oa * outBps, outFmt.sampleFormat(), (l + r) * 0.5f * gain);
        } else {
            writeSample(dst + oa * outBps, outFmt.sampleFormat(), l * gain);
            writeSample(dst + ob * outBps, outFmt.sampleFormat(), r * gain);
        }
    }
    return peak;
}

// ---------------------------------------------------------------------------------------------

AudioRoute::AudioRoute(const Json &cfg, QObject *parent) : QObject(parent), cfg_(cfg) {
    gain_ = float(std::clamp(pj::num(cfg_, "gain", 1), 0.0, 2.0));
    mono_ = pj::boolean(cfg_, "mono");
    if (!pj::boolean(cfg_, "enabled", true)) { status_ = "Off"; return; }
    start();
}

AudioRoute::~AudioRoute() {
    if (source_) source_->stop();
    if (sink_) sink_->stop();
}

void AudioRoute::start() {
    const QAudioDevice inDev = AudioDevices::find(true, pj::str(cfg_, "inDevice"), pj::str(cfg_, "inDeviceName"));
    const QAudioDevice outDev = AudioDevices::find(false, pj::str(cfg_, "outDevice"), pj::str(cfg_, "outDeviceName"));
    if (inDev.isNull()) {
        status_ = pj::str(cfg_, "inDeviceName").isEmpty() ? QString("Choose where the sound comes from")
                                                           : QString("Can't find “%1”").arg(deviceLabel(cfg_, "inDeviceName", ""));
        return;
    }
    if (outDev.isNull()) {
        status_ = pj::str(cfg_, "outDeviceName").isEmpty() ? QString("Choose where the sound goes")
                                                            : QString("Can't find “%1”").arg(deviceLabel(cfg_, "outDeviceName", ""));
        return;
    }
    inFmt_ = formatFor(inDev);
    outFmt_ = formatFor(outDev);
    outFmt_.setSampleRate(inFmt_.sampleRate());   // no resampling: both sides run at the input's rate
    if (!outDev.isFormatSupported(outFmt_)) {
        status_ = QString("“%1” and “%2” run at different sample rates: set both to 48 kHz").arg(inDev.description(), outDev.description());
        return;
    }
    inFirst_ = std::max(0, int(pj::num(cfg_, "inChannel", 1)) - 1);
    outFirst_ = std::max(0, int(pj::num(cfg_, "outChannel", 1)) - 1);
    if (inFirst_ >= inFmt_.channelCount()) {
        status_ = QString("“%1” has %2 channels").arg(inDev.description()).arg(inFmt_.channelCount());
        return;
    }
    if (outFirst_ >= outFmt_.channelCount()) {
        status_ = QString("“%1” has %2 channels").arg(outDev.description()).arg(outFmt_.channelCount());
        return;
    }

    sink_ = new QAudioSink(outDev, outFmt_, this);
    sink_->setBufferSize(outFmt_.bytesForDuration(80000));   // 80 ms of slack
    out_ = sink_->start();
    source_ = new QAudioSource(inDev, inFmt_, this);
    source_->setBufferSize(inFmt_.bytesForDuration(20000));
    in_ = source_->start();
    if (!in_ || !out_ || source_->error() != QAudio::NoError || sink_->error() != QAudio::NoError) {
            status_ = QString("Can't open “%1”").arg(!in_ || source_->error() != QAudio::NoError ? inDev.description() : outDev.description());
        delete source_;
        delete sink_;
        source_ = nullptr;
        sink_ = nullptr;
        in_ = out_ = nullptr;
        return;
    }
    connect(in_, &QIODevice::readyRead, this, &AudioRoute::pump);
    status_ = QString("Passing %1 %2 → %3 %4")
                  .arg(inDev.description(), mono_ ? QString::number(inFirst_ + 1) : QString("%1–%2").arg(inFirst_ + 1).arg(inFirst_ + 2),
                       outDev.description(), QString("%1–%2").arg(outFirst_ + 1).arg(outFirst_ + 2));
}

void AudioRoute::pump() {
    if (!in_ || !out_) return;
    inBuf_ += in_->readAll();
    const int inFrame = inFmt_.bytesPerFrame(), outFrame = outFmt_.bytesPerFrame();
    const int frames = int(inBuf_.size() / inFrame);
    if (frames <= 0) return;
    outBuf_.resize(qsizetype(frames) * outFrame);
    peak_ = std::max(peak_, routeSamples(inBuf_.constData(), frames, inFmt_, inFirst_, mono_, outBuf_.data(), outFmt_, outFirst_, gain_));
    inBuf_.remove(0, qsizetype(frames) * inFrame);
    // Keep the delay short: when the output falls behind, drop what doesn't fit instead of queueing it
    const qsizetype room = sink_->bytesFree() / outFrame * outFrame;
    const qsizetype n = std::min<qsizetype>(room, outBuf_.size());
    if (n > 0) out_->write(outBuf_.constData(), n);
    frames_ += frames;
}

float AudioRoute::level() {
    const float p = peak_;
    peak_ = 0;
    return std::min(1.f, p);
}

// ---------------------------------------------------------------------------------------------

AudioRouter::AudioRouter(MediaEngine *engine, QObject *parent) : QObject(parent), engine_(engine) {
    // Dante Virtual Soundcard started (or stopped) after Pillar: find the devices again
    auto *md = new QMediaDevices(this);
    settle_.setSingleShot(true);
    settle_.setInterval(800);
    connect(&settle_, &QTimer::timeout, this, [this] { apply(); emit devicesChanged(); });
    connect(md, &QMediaDevices::audioOutputsChanged, &settle_, qOverload<>(&QTimer::start));
    connect(md, &QMediaDevices::audioInputsChanged, &settle_, qOverload<>(&QTimer::start));
}

AudioRouter::~AudioRouter() = default;

void AudioRouter::setSettings(const Json &audio) {
    const Json next = audio.is_object() ? audio : Json::object();
    if (applied_ && next == cfg_) return;
    // only the gain moved: don't reopen the devices (that would click)
    bool gainOnly = !routes_.empty() && pj::str(next, "mediaDevice") == pj::str(cfg_, "mediaDevice") &&
                    pj::str(next, "mediaDeviceName") == pj::str(cfg_, "mediaDeviceName");
    const Json nr = routesOf(next);
    if (gainOnly && nr.size() == routes_.size()) {
        for (size_t i = 0; i < nr.size() && gainOnly; ++i) {
            Json a = nr[i], b = routes_[i]->cfg();
            a.erase("gain");
            b.erase("gain");
            a.erase("name");
            b.erase("name");
            if (a != b) gainOnly = false;
        }
    } else {
        gainOnly = false;
    }
    cfg_ = next;
    if (gainOnly) {
        for (size_t i = 0; i < nr.size(); ++i) routes_[i]->setGain(float(std::clamp(pj::num(nr[i], "gain", 1), 0.0, 2.0)));
        return;
    }
    apply();
}

void AudioRouter::apply() {
    applied_ = true;
    engine_->setAudioDevice(AudioDevices::find(false, pj::str(cfg_, "mediaDevice"), pj::str(cfg_, "mediaDeviceName")));
    routes_.clear();
    for (const Json &r : routesOf(cfg_)) routes_.push_back(std::make_unique<AudioRoute>(r, this));
}

QString AudioRouter::mediaDeviceName() const { return engine_->audioDevice().description(); }

AudioRoute *AudioRouter::route(const QString &id) const {
    for (const auto &r : routes_)
        if (pj::str(r->cfg(), "id") == id) return r.get();
    return nullptr;
}

QString AudioRouter::status(const QString &id) const {
    AudioRoute *r = route(id);
    return r ? r->status() : QString();
}
