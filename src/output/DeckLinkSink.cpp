// Blackmagic DeckLink / UltraStudio output with scheduled playback: the card's own clock asks for
// each frame, and gets the newest picture Pillar has drawn. Optional fill and key (8-bit BGRA).
// On Windows the driver is reached through COM (Desktop Video installs it); on Linux and macOS
// the SDK dispatch source loads the installed driver. Nothing from Blackmagic is shipped here
// beyond the SDK's interface files.
#include "VideoSinks.h"

#include <QCoreApplication>
#include <QMutexLocker>

#include <cstring>
#include <vector>

#ifndef PILLAR_DECKLINK

bool DeckLink::available(QString *why) {
    if (why) *why = QString("This build of Pillar was made without Blackmagic DeckLink support.");
    return false;
}
QList<DeckLinkDevice> DeckLink::devices() { return {}; }
struct DeckLinkSink::Impl {};
DeckLinkSink::DeckLinkSink(const QString &, const QString &, const QString &) {
    error_ = QString("This build of Pillar was made without Blackmagic DeckLink support.");
}
DeckLinkSink::~DeckLinkSink() = default;
void DeckLinkSink::push(const QImage &) {}
QString DeckLinkSink::status() const { return error_; }
void DeckLinkSink::frameDone(void *, int) {}
void DeckLinkSink::fill(void *) {}
void DeckLinkSink::stop() {}

#else

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <oleauto.h>
#include "DeckLinkAPI_h.h"
#include "DeckLinkAPI_i.c"
using DLBool = BOOL;
using DLString = BSTR;
static QString takeString(BSTR s) {
    if (!s) return QString();
    QString r = QString::fromWCharArray(s, int(SysStringLen(s)));
    SysFreeString(s);
    return r;
}
static bool sameIid(REFIID a, const IID &b) { return IsEqualIID(a, b); }
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <DeckLinkAPI.h>
#define IID_IUnknown CFUUIDGetUUIDBytes(IUnknownUUID)
using DLBool = bool;
using DLString = CFStringRef;
static QString takeString(CFStringRef s) {
    if (!s) return QString();
    QString r = QString::fromCFString(s);
    CFRelease(s);
    return r;
}
static bool sameIid(REFIID a, REFIID b) { return std::memcmp(&a, &b, sizeof(REFIID)) == 0; }
#else
#include <DeckLinkAPI.h>
using DLBool = bool;
using DLString = const char *;
static QString takeString(const char *s) {
    if (!s) return QString();
    QString r = QString::fromUtf8(s);
    free(const_cast<char *>(s));
    return r;
}
static bool sameIid(REFIID a, REFIID b) { return std::memcmp(&a, &b, sizeof(REFIID)) == 0; }
#endif

namespace {

template <class T> void release(T *&p) {
    if (p) p->Release();
    p = nullptr;
}

IDeckLinkIterator *makeIterator() {
#ifdef _WIN32
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);   // already done by Qt on the GUI thread; harmless
    IDeckLinkIterator *it = nullptr;
    if (FAILED(CoCreateInstance(CLSID_CDeckLinkIterator, nullptr, CLSCTX_ALL, IID_IDeckLinkIterator, reinterpret_cast<void **>(&it)))) return nullptr;
    return it;
#else
    return CreateDeckLinkIteratorInstance();
#endif
}

const QString kNoDriver = "Blackmagic Desktop Video isn't installed. Install it from blackmagicdesign.com/support, then restart Pillar.";

bool supports(IDeckLinkOutput *out, BMDDisplayMode mode, BMDPixelFormat fmt) {
    DLBool ok = false;
    BMDDisplayMode actual = bmdModeUnknown;
    if (out->DoesSupportVideoMode(bmdVideoConnectionUnspecified, mode, fmt, bmdNoVideoOutputConversion, bmdSupportedVideoModeDefault, &actual, &ok) != S_OK) return false;
    return ok;
}

// The callback the card calls on its own thread each time a scheduled frame has gone out
class OutCallback : public IDeckLinkVideoOutputCallback {
public:
    explicit OutCallback(DeckLinkSink *s) : sink(s) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, LPVOID *ppv) override {
        if (!ppv) return E_POINTER;
#ifdef _WIN32
        const bool unk = sameIid(iid, IID_IUnknown);
#elif defined(__APPLE__)
        const REFIID iu = CFUUIDGetUUIDBytes(IUnknownUUID);
        const bool unk = sameIid(iid, iu);
#else
        const REFIID iu = IID_IUnknown;
        const bool unk = sameIid(iid, iu);
#endif
        if (unk || sameIid(iid, IID_IDeckLinkVideoOutputCallback)) {
            *ppv = static_cast<IDeckLinkVideoOutputCallback *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG r = --refs;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE ScheduledFrameCompleted(IDeckLinkVideoFrame *frame, BMDOutputFrameCompletionResult result) override {
        if (DeckLinkSink *s = sink.load()) s->frameDone(frame, int(result));
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ScheduledPlaybackHasStopped() override { return S_OK; }

    std::atomic<DeckLinkSink *> sink;
    std::atomic<ULONG> refs{1};
};

IDeckLink *findCard(const QString &name, IDeckLinkOutput **outOut) {
    IDeckLinkIterator *it = makeIterator();
    if (!it) return nullptr;
    IDeckLink *card = nullptr, *found = nullptr;
    while (!found && it->Next(&card) == S_OK) {
        IDeckLinkOutput *out = nullptr;
        if (card->QueryInterface(IID_IDeckLinkOutput, reinterpret_cast<void **>(&out)) == S_OK) {
            DLString s = nullptr;
            QString nm;
            if (card->GetDisplayName(&s) == S_OK) nm = takeString(s);
            if (name.isEmpty() || nm == name) {
                found = card;
                *outOut = out;
                continue;
            }
            release(out);
        }
        release(card);
    }
    it->Release();
    return found;
}

}  // namespace

bool DeckLink::available(QString *why) {
    IDeckLinkIterator *it = makeIterator();
    if (!it) {
        if (why) *why = kNoDriver;
        return false;
    }
    it->Release();
    return true;
}

QList<DeckLinkDevice> DeckLink::devices() {
    QList<DeckLinkDevice> list;
    IDeckLinkIterator *it = makeIterator();
    if (!it) return list;
    IDeckLink *card = nullptr;
    while (it->Next(&card) == S_OK) {
        IDeckLinkOutput *out = nullptr;
        if (card->QueryInterface(IID_IDeckLinkOutput, reinterpret_cast<void **>(&out)) != S_OK) { release(card); continue; }
        DeckLinkDevice d;
        DLString s = nullptr;
        if (card->GetDisplayName(&s) == S_OK) d.name = takeString(s);
        s = nullptr;
        if (card->GetModelName(&s) == S_OK) d.model = takeString(s);
        IDeckLinkProfileAttributes *attr = nullptr;
        if (card->QueryInterface(IID_IDeckLinkProfileAttributes, reinterpret_cast<void **>(&attr)) == S_OK) {
            DLBool f = false;
            if (attr->GetFlag(BMDDeckLinkSupportsInternalKeying, &f) == S_OK) d.keyInternal = f;
            f = false;
            if (attr->GetFlag(BMDDeckLinkSupportsExternalKeying, &f) == S_OK) d.keyExternal = f;
            release(attr);
        }
        IDeckLinkDisplayModeIterator *mi = nullptr;
        if (out->GetDisplayModeIterator(&mi) == S_OK) {
            IDeckLinkDisplayMode *m = nullptr;
            while (mi->Next(&m) == S_OK) {
                if (supports(out, m->GetDisplayMode(), bmdFormat8BitBGRA) || supports(out, m->GetDisplayMode(), bmdFormat8BitYUV)) {
                    DeckLinkMode dm;
                    DLString mn = nullptr;
                    if (m->GetName(&mn) == S_OK) dm.name = takeString(mn);
                    dm.size = QSize(int(m->GetWidth()), int(m->GetHeight()));
                    BMDTimeValue dur = 0;
                    BMDTimeScale scale = 0;
                    m->GetFrameRate(&dur, &scale);
                    dm.rateN = int(scale);
                    dm.rateD = int(std::max<BMDTimeValue>(1, dur));
                    if (!dm.name.isEmpty()) d.modes << dm;
                }
                release(m);
            }
            release(mi);
        }
        if (!d.name.isEmpty()) list << d;
        release(out);
        release(card);
    }
    it->Release();
    return list;
}

struct DeckLinkSink::Impl {
    IDeckLink *card = nullptr;
    IDeckLinkOutput *out = nullptr;
    IDeckLinkKeyer *keyer = nullptr;
    OutCallback *cb = nullptr;
    std::vector<IDeckLinkMutableVideoFrame *> frames;
    BMDTimeValue duration = 1001, next = 0;
    BMDTimeScale scale = 30000;
    BMDPixelFormat fmt = bmdFormat8BitBGRA;
    bool enabled = false, playing = false;
    std::atomic<bool> stopping{false};
};

DeckLinkSink::DeckLinkSink(const QString &device, const QString &mode, const QString &key) : d(std::make_unique<Impl>()) {
    if (!DeckLink::available(&error_)) return;
    d->card = findCard(device, &d->out);
    if (!d->card) {
        error_ = device.isEmpty() ? QString("No Blackmagic card with an output was found.") : QString("“%1” isn't connected.").arg(device);
        return;
    }
    // the display mode, by name ("1080p29.97"); a default when none is set
    IDeckLinkDisplayModeIterator *mi = nullptr;
    IDeckLinkDisplayMode *chosen = nullptr;
    if (d->out->GetDisplayModeIterator(&mi) == S_OK) {
        IDeckLinkDisplayMode *m = nullptr;
        while (!chosen && mi->Next(&m) == S_OK) {
            DLString mn = nullptr;
            QString name;
            if (m->GetName(&mn) == S_OK) name = takeString(mn);
            if (name == (mode.isEmpty() ? QString("1080p29.97") : mode)) chosen = m;
            else release(m);
        }
        release(mi);
    }
    if (!chosen) {
        error_ = QString("This card can't play %1.").arg(mode.isEmpty() ? QString("1080p29.97") : mode);
        return;
    }
    const BMDDisplayMode modeId = chosen->GetDisplayMode();
    modeName_ = mode.isEmpty() ? QString("1080p29.97") : mode;
    size_ = QSize(int(chosen->GetWidth()), int(chosen->GetHeight()));
    chosen->GetFrameRate(&d->duration, &d->scale);
    n_ = int(d->scale);
    d_ = int(std::max<BMDTimeValue>(1, d->duration));
    release(chosen);

    const bool wantKey = key == "external" || key == "internal";
    if (supports(d->out, modeId, bmdFormat8BitBGRA)) d->fmt = bmdFormat8BitBGRA;
    else if (!wantKey && supports(d->out, modeId, bmdFormat8BitYUV)) d->fmt = bmdFormat8BitYUV;
    else {
        error_ = wantKey ? QString("This card can't key in %1.").arg(modeName_) : QString("This card can't play %1.").arg(modeName_);
        return;
    }
    if (wantKey) {
        IDeckLinkProfileAttributes *attr = nullptr;
        DLBool can = false;
        if (d->card->QueryInterface(IID_IDeckLinkProfileAttributes, reinterpret_cast<void **>(&attr)) == S_OK) {
            attr->GetFlag(key == "external" ? BMDDeckLinkSupportsExternalKeying : BMDDeckLinkSupportsInternalKeying, &can);
            release(attr);
        }
        if (!can || d->card->QueryInterface(IID_IDeckLinkKeyer, reinterpret_cast<void **>(&d->keyer)) != S_OK) {
            error_ = key == "external" ? QString("This card can't send fill and key.") : QString("This card can't key over its input.");
            return;
        }
    }
    if (d->out->EnableVideoOutput(modeId, bmdVideoOutputFlagDefault) != S_OK) {
        error_ = QString("The card is busy (another program may be using it).");
        return;
    }
    d->enabled = true;
    if (d->keyer) {
        d->keyer->Enable(key == "external");
        d->keyer->SetLevel(255);
    }
    const int rowBytes = d->fmt == bmdFormat8BitBGRA ? size_.width() * 4 : size_.width() * 2;
    for (int i = 0; i < 5; ++i) {
        IDeckLinkMutableVideoFrame *f = nullptr;
        if (d->out->CreateVideoFrame(size_.width(), size_.height(), rowBytes, d->fmt, bmdFrameFlagDefault, &f) != S_OK) {
            error_ = QString("The card has no memory for video frames.");
            return;
        }
        d->frames.push_back(f);
        fill(f);
    }
    d->cb = new OutCallback(this);
    d->out->SetScheduledFrameCompletionCallback(d->cb);
    // preroll: queue every frame, then start the clock
    for (IDeckLinkMutableVideoFrame *f : d->frames) {
        d->out->ScheduleVideoFrame(f, d->next, d->duration, d->scale);
        d->next += d->duration;
    }
    if (d->out->StartScheduledPlayback(0, d->scale, 1.0) != S_OK) {
        error_ = QString("The card wouldn't start playing.");
        return;
    }
    d->playing = true;
    ok_ = true;
}

DeckLinkSink::~DeckLinkSink() { stop(); }

void DeckLinkSink::stop() {
    if (!d) return;
    d->stopping = true;
    if (d->out) {
        if (d->playing) d->out->StopScheduledPlayback(0, nullptr, 0);
        d->out->SetScheduledFrameCompletionCallback(nullptr);
        if (d->keyer) d->keyer->Disable();
        if (d->enabled) d->out->DisableVideoOutput();
    }
    if (d->cb) {
        d->cb->sink = nullptr;
        d->cb->Release();
        d->cb = nullptr;
    }
    for (auto *f : d->frames) f->Release();
    d->frames.clear();
    release(d->keyer);
    release(d->out);
    release(d->card);
    d->playing = d->enabled = false;
}

void DeckLinkSink::push(const QImage &frame) {
    QMutexLocker l(&lock_);
    latest_ = frame;
}

void DeckLinkSink::frameDone(void *frame, int result) {
    if (d->stopping) return;
    auto *f = static_cast<IDeckLinkVideoFrame *>(frame);
    if (result == bmdOutputFrameDisplayedLate) {
        ++late_;
        d->next += d->duration;   // fell behind the card's clock: skip a slot to catch up
    } else if (result == bmdOutputFrameDropped) {
        ++dropped_;
        d->next += d->duration;
    } else if (result == bmdOutputFrameFlushed) {
        return;
    }
    ++played_;
    fill(f);
    d->out->ScheduleVideoFrame(f, d->next, d->duration, d->scale);
    d->next += d->duration;
}

void DeckLinkSink::fill(void *frame) {
    auto *f = static_cast<IDeckLinkVideoFrame *>(frame);
    void *bytes = nullptr;
#ifdef __APPLE__
    IDeckLinkVideoBuffer *videoBuffer = nullptr;
    if (f->QueryInterface(IID_IDeckLinkVideoBuffer, reinterpret_cast<void **>(&videoBuffer)) != S_OK || !videoBuffer) return;
    const HRESULT getBytes = videoBuffer->GetBytes(&bytes);
    videoBuffer->Release();
    if (getBytes != S_OK || !bytes) return;
#else
    if (f->GetBytes(&bytes) != S_OK || !bytes) return;
#endif
    const int w = int(f->GetWidth()), h = int(f->GetHeight());
    const long rowBytes = f->GetRowBytes();
    QImage img;
    {
        QMutexLocker l(&lock_);
        img = latest_;
    }
    if (!img.isNull() && img.size() != QSize(w, h)) img = img.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (!img.isNull() && img.format() != QImage::Format_ARGB32_Premultiplied) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    auto *dst = static_cast<uint8_t *>(bytes);
    if (f->GetPixelFormat() == bmdFormat8BitBGRA) {
        // premultiplied ("shaped") fill: what a linear keyer set to pre-multiplied expects
        for (int y = 0; y < h; ++y) {
            uint8_t *row = dst + y * rowBytes;
            if (img.isNull()) std::memset(row, 0, size_t(w) * 4);
            else std::memcpy(row, img.constScanLine(y), size_t(w) * 4);
        }
        return;
    }
    // 8-bit 4:2:2 (UYVY), limited range: BT.709 for HD and up, BT.601 for SD
    const bool hd = h >= 720;
    for (int y = 0; y < h; ++y) {
        uint8_t *row = dst + y * rowBytes;
        if (img.isNull()) {
            for (int x = 0; x + 1 < w; x += 2) { row[2 * x] = 128; row[2 * x + 1] = 16; row[2 * x + 2] = 128; row[2 * x + 3] = 16; }
            continue;
        }
        const auto *src = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x + 1 < w; x += 2) {
            const int r0 = qRed(src[x]), g0 = qGreen(src[x]), b0 = qBlue(src[x]);
            const int r1 = qRed(src[x + 1]), g1 = qGreen(src[x + 1]), b1 = qBlue(src[x + 1]);
            const int r = (r0 + r1) / 2, g = (g0 + g1) / 2, b = (b0 + b1) / 2;
            int y0, y1, u, v;
            if (hd) {
                y0 = 16 + ((47 * r0 + 157 * g0 + 16 * b0 + 128) >> 8);
                y1 = 16 + ((47 * r1 + 157 * g1 + 16 * b1 + 128) >> 8);
                u = 128 + ((-26 * r - 86 * g + 112 * b + 128) >> 8);
                v = 128 + ((112 * r - 102 * g - 10 * b + 128) >> 8);
            } else {
                y0 = 16 + ((66 * r0 + 129 * g0 + 25 * b0 + 128) >> 8);
                y1 = 16 + ((66 * r1 + 129 * g1 + 25 * b1 + 128) >> 8);
                u = 128 + ((-38 * r - 74 * g + 112 * b + 128) >> 8);
                v = 128 + ((112 * r - 94 * g - 18 * b + 128) >> 8);
            }
            row[2 * x] = uint8_t(std::clamp(u, 16, 240));
            row[2 * x + 1] = uint8_t(std::clamp(y0, 16, 235));
            row[2 * x + 2] = uint8_t(std::clamp(v, 16, 240));
            row[2 * x + 3] = uint8_t(std::clamp(y1, 16, 235));
        }
    }
}

QString DeckLinkSink::status() const {
    if (!ok_) return error_;
    QString s = QString("Playing %1").arg(modeName_);
    const qint64 bad = late_ + dropped_;
    if (bad > 0) s += QString(" · %1 late frames").arg(bad);
    return s;
}

#endif
