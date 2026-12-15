#include "VideoUpscale.h"

#include "Upscaler.h"

#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPainter>

#include <cmath>

#ifdef PILLAR_VIDEO_UPSCALE

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

namespace {

QString avErr(int e) {
    char buf[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(e, buf, sizeof buf);
    return QString::fromUtf8(buf);
}

// The pixel formats an encoder takes. FFmpeg 7.1 added avcodec_get_supported_config, but Pillar runs
// on Qt's FFmpeg DLLs, which may be 7.0 (Qt 6.8) with the same major version: so within major 61 it
// reads the older field, which every 7.x has.
std::vector<AVPixelFormat> pixFormats(const AVCodec *c) {
    std::vector<AVPixelFormat> out;
    const AVPixelFormat *list = nullptr;
#if LIBAVCODEC_VERSION_MAJOR >= 62
    const void *cfg = nullptr;
    int n = 0;
    if (avcodec_get_supported_config(nullptr, c, AV_CODEC_CONFIG_PIX_FORMAT, 0, &cfg, &n) >= 0 && cfg)
        for (int i = 0; i < n; ++i) out.push_back(static_cast<const AVPixelFormat *>(cfg)[i]);
    (void)list;
#else
    list = c->pix_fmts;
    for (; list && *list != AV_PIX_FMT_NONE; ++list) out.push_back(*list);
#endif
    return out;
}

struct Input {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *dec = nullptr;
    int vi = -1, ai = -1;
    ~Input() {
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
    }
    QString open(const QString &path) {
        int e = avformat_open_input(&fmt, QFile::encodeName(path).constData(), nullptr, nullptr);
        if (e < 0) return QString("Can't open the video: %1").arg(avErr(e));
        if ((e = avformat_find_stream_info(fmt, nullptr)) < 0) return QString("Can't read the video: %1").arg(avErr(e));
        const AVCodec *codec = nullptr;
        vi = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
        if (vi < 0 || !codec) return QString("There's no picture in this file that FFmpeg can decode");
        ai = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, vi, nullptr, 0);
        dec = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(dec, fmt->streams[vi]->codecpar);
        dec->thread_count = 0;
        if ((e = avcodec_open2(dec, codec, nullptr)) < 0) return QString("Can't decode the video: %1").arg(avErr(e));
        return QString();
    }
    AVStream *vs() const { return fmt->streams[vi]; }
    double fps() const {
        const AVRational r = av_guess_frame_rate(fmt, vs(), nullptr);
        return r.num > 0 && r.den > 0 ? av_q2d(r) : 30.0;
    }
    double seconds() const {
        if (vs()->duration > 0) return double(vs()->duration) * av_q2d(vs()->time_base);
        if (fmt->duration > 0) return double(fmt->duration) / AV_TIME_BASE;
        return 0;
    }
};

// Converts frames between pixel formats and sizes, with the right colours for HD video
struct Scaler {
    SwsContext *ctx = nullptr;
    ~Scaler() { sws_freeContext(ctx); }
    void to(int sw, int sh, AVPixelFormat sf, int dw, int dh, AVPixelFormat df, int srcSpace, bool srcFull, int dstSpace, bool dstFull) {
        ctx = sws_getCachedContext(ctx, sw, sh, sf, dw, dh, df, SWS_BICUBIC, nullptr, nullptr, nullptr);
        if (ctx) sws_setColorspaceDetails(ctx, sws_getCoefficients(srcSpace), srcFull ? 1 : 0, sws_getCoefficients(dstSpace), dstFull ? 1 : 0, 0, 1 << 16, 1 << 16);
    }
};

int swsSpace(AVColorSpace s, int height) {
    if (s == AVCOL_SPC_BT709) return SWS_CS_ITU709;
    if (s == AVCOL_SPC_BT2020_NCL || s == AVCOL_SPC_BT2020_CL) return SWS_CS_BT2020;
    if (s == AVCOL_SPC_UNSPECIFIED) return height >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601;
    return SWS_CS_ITU601;
}

}  // namespace

namespace VideoUpscale {

bool available(QString *) { return true; }

Info probe(const QString &path, bool countFrames) {
    Info info;
    Input in;
    info.error = in.open(path);
    if (!info.error.isEmpty()) return info;
    info.ok = true;
    info.size = QSize(in.dec->width, in.dec->height);
    info.fps = in.fps();
    info.seconds = in.seconds();
    info.videoCodec = QString::fromUtf8(avcodec_get_name(in.vs()->codecpar->codec_id));
    info.audio = in.ai >= 0;
    if (info.audio) info.audioCodec = QString::fromUtf8(avcodec_get_name(in.fmt->streams[in.ai]->codecpar->codec_id));
    info.frames = in.vs()->nb_frames > 0 ? in.vs()->nb_frames : qint64(std::llround(info.seconds * info.fps));
    if (countFrames) {
        AVPacket *pkt = av_packet_alloc();
        AVFrame *fr = av_frame_alloc();
        qint64 n = 0;
        auto drain = [&] { while (avcodec_receive_frame(in.dec, fr) >= 0) { ++n; av_frame_unref(fr); } };
        while (av_read_frame(in.fmt, pkt) >= 0) {
            if (pkt->stream_index == in.vi && avcodec_send_packet(in.dec, pkt) >= 0) drain();
            av_packet_unref(pkt);
        }
        avcodec_send_packet(in.dec, nullptr);
        drain();
        info.frames = n;
        av_frame_free(&fr);
        av_packet_free(&pkt);
    }
    return info;
}

Result run(Upscaler &up, const QString &inPath, const QString &outPath, QSize target,
           const std::function<bool(double, const QString &)> &progress) {
    Result res;
    Input in;
    res.error = in.open(inPath);
    if (!res.error.isEmpty()) return res;
    const int W = (target.width() + 1) & ~1, H = (target.height() + 1) & ~1;   // encoders want even sizes
    const double fps = in.fps();
    const AVRational frameRate = av_guess_frame_rate(in.fmt, in.vs(), nullptr).num > 0 ? av_guess_frame_rate(in.fmt, in.vs(), nullptr) : AVRational{30, 1};
    const qint64 total = std::max<qint64>(1, in.vs()->nb_frames > 0 ? in.vs()->nb_frames : qint64(std::llround(in.seconds() * fps)));

    // .mp4 unless its sound can't go in one; then .mkv, which takes any sound
    QString path = outPath;
    AVStream *ias = in.ai >= 0 ? in.fmt->streams[in.ai] : nullptr;
    if (ias) {
        const AVOutputFormat *mp4 = av_guess_format(nullptr, QFile::encodeName(path).constData(), nullptr);
        if (!mp4 || avformat_query_codec(mp4, ias->codecpar->codec_id, FF_COMPLIANCE_NORMAL) != 1)
            path = QFileInfo(path).path() + "/" + QFileInfo(path).completeBaseName() + ".mkv";
    }

    AVFormatContext *oc = nullptr;
    int e = avformat_alloc_output_context2(&oc, nullptr, nullptr, QFile::encodeName(path).constData());
    if (e < 0 || !oc) {
        res.error = QString("Can't make the video file: %1").arg(avErr(e));
        return res;
    }
    AVCodecContext *enc = nullptr;
    AVFrame *dframe = av_frame_alloc(), *eframe = av_frame_alloc();
    AVPacket *pkt = av_packet_alloc(), *opkt = av_packet_alloc();
    bool opened = false, headerDone = false;
    auto cleanup = [&](bool removeFile) {
        if (headerDone && !removeFile) av_write_trailer(oc);
        avcodec_free_context(&enc);
        if (opened) avio_closep(&oc->pb);
        avformat_free_context(oc);
        av_frame_free(&dframe);
        av_frame_free(&eframe);
        av_packet_free(&pkt);
        av_packet_free(&opkt);
        if (removeFile) QFile::remove(path);
    };

    // The encoder: the hardware ones first (Intel Quick Sync on Intel graphics, Media Foundation on
    // any Windows PC, NVIDIA, AMD), then software ones
    static const char *const names[] = {"h264_qsv", "h264_mf", "h264_nvenc", "h264_amf", "libopenh264", "libx264", "mpeg4"};
    const bool cappedLevel = W * H > 4096 * 2304;   // beyond what H.264 decoders are guaranteed to play
    for (const char *name : names) {
        if (cappedLevel && QByteArray(name).startsWith("h264")) continue;
        const AVCodec *codec = avcodec_find_encoder_by_name(name);
        if (!codec) continue;
        AVCodecContext *c = avcodec_alloc_context3(codec);
        c->width = W;
        c->height = H;
        c->time_base = av_inv_q(frameRate);
        c->framerate = frameRate;
        c->sample_aspect_ratio = in.dec->sample_aspect_ratio;
        c->gop_size = std::max(1, int(std::lround(fps * 2)));
        c->max_b_frames = 0;
        // about 0.08 bits a pixel: 4K at 30 frames a second is 20 Mbit/s
        c->bit_rate = std::clamp<int64_t>(int64_t(double(W) * H * fps * 0.08), 2'000'000, 80'000'000);
        c->color_primaries = AVCOL_PRI_BT709;
        c->color_trc = AVCOL_TRC_BT709;
        c->colorspace = AVCOL_SPC_BT709;
        c->color_range = AVCOL_RANGE_MPEG;
        const auto fmts = pixFormats(codec);
        c->pix_fmt = AV_PIX_FMT_NONE;
        for (AVPixelFormat want : {AV_PIX_FMT_NV12, AV_PIX_FMT_YUV420P})
            if (c->pix_fmt == AV_PIX_FMT_NONE && std::find(fmts.begin(), fmts.end(), want) != fmts.end()) c->pix_fmt = want;
        if (c->pix_fmt == AV_PIX_FMT_NONE) c->pix_fmt = fmts.empty() ? AV_PIX_FMT_YUV420P : fmts.front();
        if (oc->oformat->flags & AVFMT_GLOBALHEADER) c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        AVDictionary *opts = nullptr;
        if (QByteArray(name) == "h264_mf") {
            av_dict_set(&opts, "hw_encoding", "1", 0);
            av_dict_set(&opts, "rate_control", "quality", 0);
        }
        if (QByteArray(name) == "h264_qsv") av_dict_set(&opts, "preset", "medium", 0);
        if (QByteArray(name) == "mpeg4") c->qmin = 2, c->qmax = 6;
        int ok = avcodec_open2(c, codec, &opts);
        if (ok < 0 && QByteArray(name) == "h264_mf") {   // no hardware encoder: Media Foundation's software one
            avcodec_free_context(&c);
            av_dict_free(&opts);
            continue;
        }
        av_dict_free(&opts);
        if (ok >= 0) {
            enc = c;
            res.encoder = QString::fromLatin1(name);
            break;
        }
        avcodec_free_context(&c);
    }
    if (!enc) {
        res.error = "No video encoder could be opened on this computer";
        cleanup(true);
        return res;
    }

    AVStream *os = avformat_new_stream(oc, nullptr);
    avcodec_parameters_from_context(os->codecpar, enc);
    os->time_base = enc->time_base;
    os->avg_frame_rate = frameRate;
    AVStream *oas = nullptr;
    if (ias) {
        oas = avformat_new_stream(oc, nullptr);
        avcodec_parameters_copy(oas->codecpar, ias->codecpar);
        oas->codecpar->codec_tag = 0;
        oas->time_base = ias->time_base;
    }
    if (!(oc->oformat->flags & AVFMT_NOFILE)) {
        if ((e = avio_open(&oc->pb, QFile::encodeName(path).constData(), AVIO_FLAG_WRITE)) < 0) {
            res.error = QString("Can't write “%1”: %2").arg(path, avErr(e));
            cleanup(false);
            return res;
        }
        opened = true;
    }
    if ((e = avformat_write_header(oc, nullptr)) < 0) {
        res.error = QString("Can't start the video file: %1").arg(avErr(e));
        cleanup(true);
        return res;
    }
    headerDone = true;

    eframe->format = enc->pix_fmt;
    eframe->width = W;
    eframe->height = H;
    av_frame_get_buffer(eframe, 0);
    Scaler toRgb, toEnc;
    int64_t lastPts = AV_NOPTS_VALUE;
    bool cancelled = false;
    QString failure;

    auto writeEncoded = [&]() {
        while (avcodec_receive_packet(enc, opkt) >= 0) {
            av_packet_rescale_ts(opkt, enc->time_base, os->time_base);
            opkt->stream_index = os->index;
            av_interleaved_write_frame(oc, opkt);
        }
    };
    auto processFrame = [&](AVFrame *f) {
        // decoded frame → RGB at its own size → ×4 by the network → the size asked for → the encoder's format
        QImage rgb(f->width, f->height, QImage::Format_RGB888);
        toRgb.to(f->width, f->height, AVPixelFormat(f->format), f->width, f->height, AV_PIX_FMT_RGB24,
                 swsSpace(f->colorspace, f->height), f->color_range == AVCOL_RANGE_JPEG, SWS_CS_ITU709, true);
        uint8_t *dst[4] = {rgb.bits(), nullptr, nullptr, nullptr};
        int dstStride[4] = {int(rgb.bytesPerLine()), 0, 0, 0};
        sws_scale(toRgb.ctx, f->data, f->linesize, 0, f->height, dst, dstStride);
        QImage big = up.upscaleTo(rgb, QSize(W, H));
        if (big.isNull()) { failure = "The upscaler stopped"; return false; }
        big = big.convertToFormat(QImage::Format_RGB888);
        av_frame_make_writable(eframe);
        toEnc.to(W, H, AV_PIX_FMT_RGB24, W, H, enc->pix_fmt, SWS_CS_ITU709, true, SWS_CS_ITU709, false);
        const uint8_t *src[4] = {big.constBits(), nullptr, nullptr, nullptr};
        int srcStride[4] = {int(big.bytesPerLine()), 0, 0, 0};
        sws_scale(toEnc.ctx, src, srcStride, 0, H, eframe->data, eframe->linesize);
        int64_t pts = f->best_effort_timestamp != AV_NOPTS_VALUE ? av_rescale_q(f->best_effort_timestamp - (in.vs()->start_time != AV_NOPTS_VALUE ? in.vs()->start_time : 0), in.vs()->time_base, enc->time_base)
                                                                 : (lastPts == AV_NOPTS_VALUE ? 0 : lastPts + 1);
        if (lastPts != AV_NOPTS_VALUE && pts <= lastPts) pts = lastPts + 1;
        lastPts = pts;
        eframe->pts = pts;
        if (avcodec_send_frame(enc, eframe) < 0) { failure = "The encoder stopped"; return false; }
        writeEncoded();
        ++res.frames;
        if (progress && !progress(std::min(0.999, double(res.frames) / double(total)), QString("%1 / %2").arg(res.frames).arg(total))) {
            cancelled = true;
            return false;
        }
        return true;
    };
    auto drainDecoder = [&]() {
        while (avcodec_receive_frame(in.dec, dframe) >= 0) {
            const bool go = processFrame(dframe);
            av_frame_unref(dframe);
            if (!go) return false;
        }
        return true;
    };

    bool going = true;
    while (going && av_read_frame(in.fmt, pkt) >= 0) {
        if (pkt->stream_index == in.vi) {
            if (avcodec_send_packet(in.dec, pkt) >= 0) going = drainDecoder();
        } else if (oas && pkt->stream_index == in.ai) {
            // the sound, as it is, from the same starting point as the picture
            const int64_t start = in.vs()->start_time != AV_NOPTS_VALUE ? av_rescale_q(in.vs()->start_time, in.vs()->time_base, ias->time_base) : 0;
            if (pkt->pts != AV_NOPTS_VALUE) pkt->pts -= start;
            if (pkt->dts != AV_NOPTS_VALUE) pkt->dts -= start;
            if (pkt->pts == AV_NOPTS_VALUE || pkt->pts >= 0) {
                av_packet_rescale_ts(pkt, ias->time_base, oas->time_base);
                pkt->stream_index = oas->index;
                pkt->pos = -1;
                av_interleaved_write_frame(oc, pkt);
            }
        }
        av_packet_unref(pkt);
    }
    if (going) {
        avcodec_send_packet(in.dec, nullptr);
        going = drainDecoder();
    }
    if (!going) {
        res.cancelled = cancelled;
        res.error = cancelled ? QString("Cancelled") : failure;
        headerDone = false;
        cleanup(true);
        return res;
    }
    avcodec_send_frame(enc, nullptr);
    writeEncoded();
    cleanup(false);
    if (res.frames == 0) {
        QFile::remove(path);
        res.error = "No frames could be decoded";
        return res;
    }
    if (progress) progress(1.0, QString("%1 / %1").arg(res.frames));
    res.ok = true;
    res.path = path;
    return res;
}

bool makeTestClip(const QString &path, QSize size, int frames, int fps, bool audio, QString *error) {
    auto fail = [&](const QString &m) { if (error) *error = m; return false; };
    AVFormatContext *oc = nullptr;
    if (avformat_alloc_output_context2(&oc, nullptr, nullptr, QFile::encodeName(path).constData()) < 0 || !oc) return fail("no muxer");
    const AVCodec *vc = nullptr;
    for (const char *n : {"mpeg4", "libopenh264", "h264_mf", "libx264", "mjpeg"})
        if ((vc = avcodec_find_encoder_by_name(n))) break;
    if (!vc) { avformat_free_context(oc); return fail("no video encoder"); }
    AVCodecContext *v = avcodec_alloc_context3(vc);
    v->width = size.width();
    v->height = size.height();
    v->time_base = {1, fps};
    v->framerate = {fps, 1};
    v->pix_fmt = pixFormats(vc).empty() ? AV_PIX_FMT_YUV420P : pixFormats(vc).front();
    for (AVPixelFormat p : pixFormats(vc)) if (p == AV_PIX_FMT_YUV420P || p == AV_PIX_FMT_YUVJ420P) { v->pix_fmt = p; break; }
    v->bit_rate = 2'000'000;
    if (oc->oformat->flags & AVFMT_GLOBALHEADER) v->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    if (avcodec_open2(v, vc, nullptr) < 0) { avcodec_free_context(&v); avformat_free_context(oc); return fail("can't open the video encoder"); }
    AVStream *vs = avformat_new_stream(oc, nullptr);
    avcodec_parameters_from_context(vs->codecpar, v);
    vs->time_base = v->time_base;

    AVCodecContext *a = nullptr;
    AVStream *as = nullptr;
    if (audio) {
        if (const AVCodec *ac = avcodec_find_encoder(AV_CODEC_ID_AAC)) {
            a = avcodec_alloc_context3(ac);
            a->sample_rate = 48000;
            a->sample_fmt = AV_SAMPLE_FMT_FLTP;
            av_channel_layout_default(&a->ch_layout, 2);
            a->bit_rate = 128000;
            a->time_base = {1, 48000};
            if (oc->oformat->flags & AVFMT_GLOBALHEADER) a->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            if (avcodec_open2(a, ac, nullptr) < 0) avcodec_free_context(&a);
        }
        if (a) {
            as = avformat_new_stream(oc, nullptr);
            avcodec_parameters_from_context(as->codecpar, a);
            as->time_base = a->time_base;
        }
    }
    if (avio_open(&oc->pb, QFile::encodeName(path).constData(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(oc, nullptr) < 0) {
        avcodec_free_context(&v);
        avcodec_free_context(&a);
        if (oc->pb) avio_closep(&oc->pb);
        avformat_free_context(oc);
        return fail("can't write the file");
    }
    AVPacket *pkt = av_packet_alloc();
    auto drain = [&](AVCodecContext *c, AVStream *s) {
        while (avcodec_receive_packet(c, pkt) >= 0) {
            av_packet_rescale_ts(pkt, c->time_base, s->time_base);
            pkt->stream_index = s->index;
            av_interleaved_write_frame(oc, pkt);
        }
    };
    AVFrame *f = av_frame_alloc();
    f->format = v->pix_fmt;
    f->width = v->width;
    f->height = v->height;
    av_frame_get_buffer(f, 0);
    Scaler sc;
    for (int i = 0; i < frames; ++i) {
        QImage img(size, QImage::Format_RGB888);
        img.fill(QColor(20, 30, 60));
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor(250, 200, 40));
        p.setPen(Qt::NoPen);
        const int r = size.height() / 3;
        p.drawEllipse(QPoint(r + (size.width() - 2 * r) * i / std::max(1, frames - 1), size.height() / 2), r, r);
        p.setPen(Qt::white);
        QFont fnt = p.font();
        fnt.setPixelSize(std::max(8, size.height() / 5));
        fnt.setBold(true);
        p.setFont(fnt);
        p.drawText(img.rect(), Qt::AlignRight | Qt::AlignBottom, "Pillar");
        p.end();
        av_frame_make_writable(f);
        sc.to(size.width(), size.height(), AV_PIX_FMT_RGB24, size.width(), size.height(), AVPixelFormat(v->pix_fmt), SWS_CS_ITU601, true, SWS_CS_ITU601, v->pix_fmt == AV_PIX_FMT_YUVJ420P);
        const uint8_t *src[4] = {img.constBits(), nullptr, nullptr, nullptr};
        int stride[4] = {int(img.bytesPerLine()), 0, 0, 0};
        sws_scale(sc.ctx, src, stride, 0, size.height(), f->data, f->linesize);
        f->pts = i;
        avcodec_send_frame(v, f);
        drain(v, vs);
    }
    avcodec_send_frame(v, nullptr);
    drain(v, vs);
    if (a) {   // a 440 Hz tone as long as the picture
        AVFrame *af = av_frame_alloc();
        af->format = a->sample_fmt;
        af->nb_samples = a->frame_size > 0 ? a->frame_size : 1024;
        av_channel_layout_copy(&af->ch_layout, &a->ch_layout);
        af->sample_rate = 48000;
        av_frame_get_buffer(af, 0);
        const int64_t samples = int64_t(48000) * frames / fps;
        for (int64_t s0 = 0; s0 < samples; s0 += af->nb_samples) {
            av_frame_make_writable(af);
            for (int ch = 0; ch < 2; ++ch) {
                float *d = reinterpret_cast<float *>(af->data[ch]);
                for (int k = 0; k < af->nb_samples; ++k) d[k] = 0.3f * float(std::sin(2 * 3.14159265358979 * 440.0 * double(s0 + k) / 48000.0));
            }
            af->pts = s0;
            avcodec_send_frame(a, af);
            drain(a, as);
        }
        avcodec_send_frame(a, nullptr);
        drain(a, as);
        av_frame_free(&af);
    }
    av_write_trailer(oc);
    av_frame_free(&f);
    av_packet_free(&pkt);
    avcodec_free_context(&v);
    avcodec_free_context(&a);
    avio_closep(&oc->pb);
    avformat_free_context(oc);
    return true;
}

}  // namespace VideoUpscale

#else  // built without FFmpeg's libraries

namespace VideoUpscale {
bool available(QString *why) {
    if (why) *why = QString("This copy of Pillar was built without video upscaling (FFmpeg libraries).");
    return false;
}
Info probe(const QString &, bool) {
    Info i;
    available(&i.error);
    return i;
}
Result run(Upscaler &, const QString &, const QString &, QSize, const std::function<bool(double, const QString &)> &) {
    Result r;
    available(&r.error);
    return r;
}
bool makeTestClip(const QString &, QSize, int, int, bool, QString *error) { return available(error); }
}  // namespace VideoUpscale

#endif
