// A stand-in for the NDI runtime (libndi.so), for testing Pillar's NDI output without NDI installed:
// it accepts senders and frames, checks each frame, and with FAKE_NDI_REPORT set writes a line per
// sender to that file when the sender is destroyed. Point Pillar at it with PILLAR_NDI_LIB.
#include <cstddef>
#include <cstdint>
#include <Processing.NDI.Lib.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {

struct Sender {
    std::string name;
    long frames = 0, bad = 0;
    int w = 0, h = 0;
    NDIlib_FourCC_video_type_e fourcc = NDIlib_FourCC_video_type_BGRX;
    int rateN = 0, rateD = 0;
    long lit = 0, clear = 0, partial = 0;
    const uint8_t *pending = nullptr;   // the frame NDI may still be reading
    std::vector<uint8_t> copy;          // what it held when it was sent
};

std::mutex gLock;

void check(Sender &s, const NDIlib_video_frame_v2_t *f) {
    // the previous frame must still hold what it held when it was sent (async sends read it later)
    if (s.pending && !s.copy.empty() && std::memcmp(s.pending, s.copy.data(), s.copy.size()) != 0) ++s.bad;
    s.pending = nullptr;
    if (!f) return;
    ++s.frames;
    s.w = f->xres;
    s.h = f->yres;
    s.fourcc = f->FourCC;
    s.rateN = f->frame_rate_N;
    s.rateD = f->frame_rate_D;
    if (f->line_stride_in_bytes < f->xres * 4 || !f->p_data) { ++s.bad; return; }
    long lit = 0, clear = 0, partial = 0;
    for (int y = 0; y < f->yres; y += 8)
        for (int x = 0; x < f->xres; x += 8) {
            const uint8_t *px = f->p_data + size_t(y) * f->line_stride_in_bytes + size_t(x) * 4;
            if (px[0] > 128 || px[1] > 128 || px[2] > 128) ++lit;
            if (f->FourCC == NDIlib_FourCC_video_type_BGRA) {
                if (px[3] == 0) ++clear;
                else if (px[3] < 255) ++partial;
            }
        }
    s.lit = lit;
    s.clear = clear;
    s.partial = partial;
    s.pending = f->p_data;
    s.copy.assign(f->p_data, f->p_data + size_t(f->line_stride_in_bytes) * f->yres);
}

bool initialize() { return true; }
void destroy() {}

NDIlib_send_instance_t send_create(const NDIlib_send_create_t *c) {
    auto *s = new Sender;
    s->name = c && c->p_ndi_name ? c->p_ndi_name : "";
    return reinterpret_cast<NDIlib_send_instance_t>(s);
}

void send_destroy(NDIlib_send_instance_t p) {
    auto *s = reinterpret_cast<Sender *>(p);
    if (const char *path = std::getenv("FAKE_NDI_REPORT"))
        if (FILE *fp = std::fopen(path, "a")) {
            std::fprintf(fp, "ndi name=%s frames=%ld size=%dx%d fourcc=%s rate=%d/%d lit=%ld clear=%ld partial=%ld bad=%ld\n", s->name.c_str(), s->frames, s->w, s->h,
                         s->fourcc == NDIlib_FourCC_video_type_BGRA ? "BGRA" : "BGRX", s->rateN, s->rateD, s->lit, s->clear, s->partial, s->bad);
            std::fclose(fp);
        }
    delete s;
}

void send_video_async(NDIlib_send_instance_t p, const NDIlib_video_frame_v2_t *f) {
    std::lock_guard<std::mutex> l(gLock);
    check(*reinterpret_cast<Sender *>(p), f);
}

int send_get_no_connections(NDIlib_send_instance_t, uint32_t) { return 1; }

}  // namespace

extern "C" __attribute__((visibility("default"))) const NDIlib_v5 *NDIlib_v5_load(void) {
    static NDIlib_v5 api = [] {
        NDIlib_v5 a;
        std::memset(&a, 0, sizeof a);
        a.initialize = initialize;
        a.destroy = destroy;
        a.send_create = send_create;
        a.send_destroy = send_destroy;
        a.send_send_video_async_v2 = send_video_async;
        a.send_get_no_connections = send_get_no_connections;
        return a;
    }();
    return &api;
}
