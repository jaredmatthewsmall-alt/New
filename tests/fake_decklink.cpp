// A stand-in for Blackmagic's libDeckLinkAPI.so, for testing Pillar's DeckLink output on a machine
// with no card: one "Fake DeckLink" with two modes, a keyer, and a playback thread that completes
// scheduled frames on a timer like a card does. With FAKE_DECKLINK_REPORT set it writes what it
// played to that file when the output stops. Linux only (the real Windows driver is reached over COM).
#include <DeckLinkAPI.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace {

bool same(REFIID a, REFIID b) { return std::memcmp(&a, &b, sizeof(REFIID)) == 0; }

template <class I> class Ref : public I {
public:
    ULONG AddRef() override { return ++refs_; }
    ULONG Release() override {
        const ULONG r = --refs_;
        if (r == 0) delete this;
        return r;
    }
    HRESULT QueryInterface(REFIID, LPVOID *ppv) override {
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

private:
    std::atomic<ULONG> refs_{1};
};

struct ModeInfo { const char *name; BMDDisplayMode id; long w, h; BMDTimeValue dur; BMDTimeScale scale; };
const ModeInfo kModes[] = {{"1080p29.97", bmdModeHD1080p2997, 1920, 1080, 1001, 30000}, {"720p59.94", bmdModeHD720p5994, 1280, 720, 1001, 60000}};

class Mode : public Ref<IDeckLinkDisplayMode> {
public:
    explicit Mode(const ModeInfo &m) : m_(m) {}
    HRESULT GetName(const char **name) override { *name = strdup(m_.name); return S_OK; }
    BMDDisplayMode GetDisplayMode() override { return m_.id; }
    long GetWidth() override { return m_.w; }
    long GetHeight() override { return m_.h; }
    HRESULT GetFrameRate(BMDTimeValue *d, BMDTimeScale *s) override { *d = m_.dur; *s = m_.scale; return S_OK; }
    BMDFieldDominance GetFieldDominance() override { return bmdProgressiveFrame; }
    BMDDisplayModeFlags GetFlags() override { return 0; }
    ModeInfo m_;
};

class ModeIter : public Ref<IDeckLinkDisplayModeIterator> {
public:
    HRESULT Next(IDeckLinkDisplayMode **m) override {
        if (i_ >= 2) return S_FALSE;
        *m = new Mode(kModes[i_++]);
        return S_OK;
    }
    int i_ = 0;
};

class Frame : public Ref<IDeckLinkMutableVideoFrame> {
public:
    Frame(int w, int h, int rb, BMDPixelFormat f) : w_(w), h_(h), rb_(rb), f_(f), bytes_(size_t(rb) * h) {}
    long GetWidth() override { return w_; }
    long GetHeight() override { return h_; }
    long GetRowBytes() override { return rb_; }
    BMDPixelFormat GetPixelFormat() override { return f_; }
    BMDFrameFlags GetFlags() override { return 0; }
    HRESULT GetBytes(void **b) override { *b = bytes_.data(); return S_OK; }
    HRESULT GetTimecode(BMDTimecodeFormat, IDeckLinkTimecode **) override { return E_NOTIMPL; }
    HRESULT GetAncillaryData(IDeckLinkVideoFrameAncillary **) override { return E_NOTIMPL; }
    HRESULT SetFlags(BMDFrameFlags) override { return S_OK; }
    HRESULT SetTimecode(BMDTimecodeFormat, IDeckLinkTimecode *) override { return E_NOTIMPL; }
    HRESULT SetTimecodeFromComponents(BMDTimecodeFormat, uint8_t, uint8_t, uint8_t, uint8_t, BMDTimecodeFlags) override { return E_NOTIMPL; }
    HRESULT SetAncillaryData(IDeckLinkVideoFrameAncillary *) override { return E_NOTIMPL; }
    HRESULT SetTimecodeUserBits(BMDTimecodeFormat, BMDTimecodeUserBits) override { return E_NOTIMPL; }
    int w_, h_, rb_;
    BMDPixelFormat f_;
    std::vector<uint8_t> bytes_;
};

class Keyer : public Ref<IDeckLinkKeyer> {
public:
    HRESULT Enable(bool external) override { enabled = used = true; this->external = external; return S_OK; }
    HRESULT SetLevel(uint8_t l) override { level = l; return S_OK; }
    HRESULT RampUp(uint32_t) override { return S_OK; }
    HRESULT RampDown(uint32_t) override { return S_OK; }
    HRESULT Disable() override { enabled = false; return S_OK; }
    bool enabled = false, used = false, external = false;
    int level = 0;
};

class Output : public Ref<IDeckLinkOutput> {
public:
    HRESULT DoesSupportVideoMode(BMDVideoConnection, BMDDisplayMode m, BMDPixelFormat f, BMDVideoOutputConversionMode, BMDSupportedVideoModeFlags, BMDDisplayMode *actual, bool *ok) override {
        *ok = (m == bmdModeHD1080p2997 || m == bmdModeHD720p5994) && (f == bmdFormat8BitBGRA || f == bmdFormat8BitYUV);
        if (actual) *actual = m;
        return S_OK;
    }
    HRESULT GetDisplayMode(BMDDisplayMode, IDeckLinkDisplayMode **) override { return E_NOTIMPL; }
    HRESULT GetDisplayModeIterator(IDeckLinkDisplayModeIterator **it) override { *it = new ModeIter; return S_OK; }
    HRESULT SetScreenPreviewCallback(IDeckLinkScreenPreviewCallback *) override { return S_OK; }
    HRESULT EnableVideoOutput(BMDDisplayMode m, BMDVideoOutputFlags) override { mode = m; enabled = true; return S_OK; }
    HRESULT DisableVideoOutput() override {
        enabled = false;
        report();
        return S_OK;
    }
    HRESULT SetVideoOutputFrameMemoryAllocator(IDeckLinkMemoryAllocator *) override { return S_OK; }
    HRESULT CreateVideoFrame(int32_t w, int32_t h, int32_t rb, BMDPixelFormat f, BMDFrameFlags, IDeckLinkMutableVideoFrame **out) override {
        if (!enabled) return E_FAIL;
        *out = new Frame(w, h, rb, f);
        return S_OK;
    }
    HRESULT CreateAncillaryData(BMDPixelFormat, IDeckLinkVideoFrameAncillary **) override { return E_NOTIMPL; }
    HRESULT DisplayVideoFrameSync(IDeckLinkVideoFrame *) override { return S_OK; }
    HRESULT ScheduleVideoFrame(IDeckLinkVideoFrame *f, BMDTimeValue t, BMDTimeValue, BMDTimeScale) override {
        std::lock_guard<std::mutex> l(m_);
        f->AddRef();
        queue_.push_back({f, t});
        cv_.notify_all();
        return S_OK;
    }
    HRESULT SetScheduledFrameCompletionCallback(IDeckLinkVideoOutputCallback *cb) override {
        std::lock_guard<std::mutex> l(cbm_);
        if (cb) cb->AddRef();
        if (cb_) cb_->Release();
        cb_ = cb;
        return S_OK;
    }
    HRESULT GetBufferedVideoFrameCount(uint32_t *n) override { std::lock_guard<std::mutex> l(m_); *n = uint32_t(queue_.size()); return S_OK; }
    HRESULT EnableAudioOutput(BMDAudioSampleRate, BMDAudioSampleType, uint32_t, BMDAudioOutputStreamType) override { return E_NOTIMPL; }
    HRESULT DisableAudioOutput() override { return S_OK; }
    HRESULT WriteAudioSamplesSync(void *, uint32_t, uint32_t *) override { return E_NOTIMPL; }
    HRESULT BeginAudioPreroll() override { return E_NOTIMPL; }
    HRESULT EndAudioPreroll() override { return E_NOTIMPL; }
    HRESULT ScheduleAudioSamples(void *, uint32_t, BMDTimeValue, BMDTimeScale, uint32_t *) override { return E_NOTIMPL; }
    HRESULT GetBufferedAudioSampleFrameCount(uint32_t *) override { return E_NOTIMPL; }
    HRESULT FlushBufferedAudioSamples() override { return S_OK; }
    HRESULT SetAudioCallback(IDeckLinkAudioOutputCallback *) override { return S_OK; }
    HRESULT StartScheduledPlayback(BMDTimeValue, BMDTimeScale, double) override {
        running_ = true;
        thread_ = std::thread([this] { play(); });
        return S_OK;
    }
    HRESULT StopScheduledPlayback(BMDTimeValue, BMDTimeValue *, BMDTimeScale) override {
        running_ = false;
        cv_.notify_all();
        if (thread_.joinable()) thread_.join();
        std::deque<std::pair<IDeckLinkVideoFrame *, BMDTimeValue>> rest;
        {
            std::lock_guard<std::mutex> l(m_);
            rest.swap(queue_);
        }
        for (auto &[f, t] : rest) {
            complete(f, bmdOutputFrameFlushed);
            f->Release();
        }
        return S_OK;
    }
    HRESULT IsScheduledPlaybackRunning(bool *a) override { *a = running_; return S_OK; }
    HRESULT GetScheduledStreamTime(BMDTimeScale, BMDTimeValue *t, double *s) override { *t = 0; *s = 1; return S_OK; }
    HRESULT GetReferenceStatus(BMDReferenceStatus *) override { return E_NOTIMPL; }
    HRESULT GetHardwareReferenceClock(BMDTimeScale, BMDTimeValue *, BMDTimeValue *, BMDTimeValue *) override { return E_NOTIMPL; }
    HRESULT GetFrameCompletionReferenceTimestamp(IDeckLinkVideoFrame *, BMDTimeScale, BMDTimeValue *) override { return E_NOTIMPL; }

    ~Output() override {
        if (thread_.joinable()) { running_ = false; cv_.notify_all(); thread_.join(); }
        if (cb_) cb_->Release();
    }

    BMDDisplayMode mode = 0;
    bool enabled = false;
    Keyer *keyer = nullptr;

private:
    void complete(IDeckLinkVideoFrame *f, BMDOutputFrameCompletionResult r) {
        std::lock_guard<std::mutex> l(cbm_);
        if (cb_) cb_->ScheduledFrameCompleted(f, r);
    }
    // a card shows one frame per frame time, in time order, and hands each back when done
    void play() {
        while (running_) {
            std::pair<IDeckLinkVideoFrame *, BMDTimeValue> item{nullptr, 0};
            {
                std::unique_lock<std::mutex> l(m_);
                cv_.wait_for(l, std::chrono::milliseconds(200), [this] { return !queue_.empty() || !running_; });
                if (!running_) break;
                if (queue_.empty()) { ++underruns_; continue; }
                item = queue_.front();
                queue_.pop_front();
            }
            if (item.second < lastTime_) ++outOfOrder_;
            lastTime_ = item.second;
            std::this_thread::sleep_for(std::chrono::microseconds(mode == bmdModeHD720p5994 ? 16683 : 33367));
            inspect(item.first);
            ++played_;
            complete(item.first, bmdOutputFrameCompleted);
            item.first->Release();
        }
    }
    void inspect(IDeckLinkVideoFrame *f) {
        void *b = nullptr;
        f->GetBytes(&b);
        const auto *p = static_cast<const uint8_t *>(b);
        const long w = f->GetWidth(), h = f->GetHeight(), rb = f->GetRowBytes();
        long lit = 0, clear = 0;
        for (long y = 0; y < h; y += 8)
            for (long x = 0; x < w; x += 8) {
                if (f->GetPixelFormat() == bmdFormat8BitBGRA) {
                    const uint8_t *px = p + y * rb + x * 4;
                    if (px[3] == 0) ++clear;
                    if (px[0] > 128 || px[1] > 128 || px[2] > 128) ++lit;
                } else {
                    const uint8_t yv = p[y * rb + (x / 2) * 4 + 1];
                    if (yv > 128) ++lit;
                }
            }
        lastLit_ = lit;
        lastClear_ = clear;
        lastW_ = w;
        lastH_ = h;
        lastFormat_ = f->GetPixelFormat();
    }
    void report() {
        const char *path = std::getenv("FAKE_DECKLINK_REPORT");
        if (!path) return;
        if (FILE *fp = std::fopen(path, "a")) {
            std::fprintf(fp, "decklink played=%ld size=%ldx%ld format=%s lit=%ld clear=%ld keyer=%s outOfOrder=%ld underruns=%ld\n", long(played_), lastW_, lastH_,
                         lastFormat_ == bmdFormat8BitBGRA ? "BGRA" : "UYVY", lastLit_, lastClear_,
                         keyer && keyer->used ? (keyer->external ? "external" : "internal") : "off", long(outOfOrder_), long(underruns_));
            std::fclose(fp);
        }
    }

    std::mutex m_, cbm_;
    std::condition_variable cv_;
    std::deque<std::pair<IDeckLinkVideoFrame *, BMDTimeValue>> queue_;
    IDeckLinkVideoOutputCallback *cb_ = nullptr;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<long> played_{0}, outOfOrder_{0}, underruns_{0};
    BMDTimeValue lastTime_ = -1;
    long lastLit_ = 0, lastClear_ = 0, lastW_ = 0, lastH_ = 0;
    BMDPixelFormat lastFormat_ = 0;
};

class Attributes : public Ref<IDeckLinkProfileAttributes> {
public:
    HRESULT GetFlag(BMDDeckLinkAttributeID id, bool *v) override {
        *v = id == BMDDeckLinkSupportsInternalKeying || id == BMDDeckLinkSupportsExternalKeying;
        return S_OK;
    }
    HRESULT GetInt(BMDDeckLinkAttributeID, int64_t *) override { return E_NOTIMPL; }
    HRESULT GetFloat(BMDDeckLinkAttributeID, double *) override { return E_NOTIMPL; }
    HRESULT GetString(BMDDeckLinkAttributeID, const char **) override { return E_NOTIMPL; }
};

class Card : public Ref<IDeckLink> {
public:
    HRESULT QueryInterface(REFIID iid, LPVOID *ppv) override {
        if (same(iid, IID_IDeckLinkOutput)) {
            if (!out_) { out_ = new Output; out_->keyer = keyer_; }
            out_->AddRef();
            *ppv = static_cast<IDeckLinkOutput *>(out_);
            return S_OK;
        }
        if (same(iid, IID_IDeckLinkProfileAttributes)) { *ppv = static_cast<IDeckLinkProfileAttributes *>(new Attributes); return S_OK; }
        if (same(iid, IID_IDeckLinkKeyer)) { keyer_->AddRef(); *ppv = static_cast<IDeckLinkKeyer *>(keyer_); return S_OK; }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT GetModelName(const char **n) override { *n = strdup("Fake DeckLink"); return S_OK; }
    HRESULT GetDisplayName(const char **n) override { *n = strdup("Fake DeckLink (1)"); return S_OK; }
    Card() { keyer_ = new Keyer; }
    ~Card() override {
        if (out_) out_->Release();
        keyer_->Release();
    }

private:
    Output *out_ = nullptr;
    Keyer *keyer_ = nullptr;
};

class Iterator : public Ref<IDeckLinkIterator> {
public:
    HRESULT Next(IDeckLink **d) override {
        if (done_) return S_FALSE;
        done_ = true;
        *d = new Card;
        return S_OK;
    }
    bool done_ = false;
};

}  // namespace

extern "C" __attribute__((visibility("default"))) IDeckLinkIterator *CreateDeckLinkIteratorInstance_0004() { return new Iterator; }
