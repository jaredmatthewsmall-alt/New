// A scripted run through the main features for checking a build without clicking: set
// PILLAR_SELFTEST_DIR to a folder and Pillar opens a song, goes live, uses the Bible, opens each
// editor, talks to its own phone-remote API, saves screenshots and a report there, then quits.
// Use it with a throw-away library (PILLAR_DATA_DIR) because it changes things.
#include "ControlWindow.h"

#include "audio/AudioRouting.h"
#include "remote/QlcClient.h"
#include "remote/CompanionClient.h"
#include "remote/OnlineBibleClient.h"
#include <QComboBox>
#include <QFrame>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include "ai/UpscaleJobs.h"
#include "ai/Upscaler.h"
#include "ai/VideoUpscale.h"
#include <QElapsedTimer>
#include <QDialog>
#include <QFileInfo>
#include <QPainter>
#include <QAudioFormat>
#include <QMediaDevices>
#include <cmath>

#include "ThemeBrowser.h"
#include "ThemeEditor.h"
#include <QMouseEvent>
#include <QToolButton>
#include "core/Store.h"
#include "output/OutputWindow.h"
#include "output/ScreenManager.h"
#include "output/VideoOutputs.h"
#include "render/MediaLayer.h"
#include "render/SlideView.h"
#include "render/gpu/Gpu.h"
#include "remote/RemoteServer.h"

#include <QApplication>
#include <QDir>
#include <QCryptographicHash>
#include <QTextBrowser>
#include <QTextEdit>
#include <QTextCursor>
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include "core/Slides.h"
#include "core/BibleRef.h"
#include "core/I18n.h"
#include "core/ProPresenter.h"
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QMenu>
#include <QScreen>
#include "SlideGrid.h"
#include "SelfTestFont.h"
#include "core/FontLibrary.h"
#include "core/Themes.h"
#include "render/SlideRenderer.h"
#include <QFontComboBox>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QSpinBox>
#include "core/Pack.h"
#include <QFontDatabase>

namespace {

void wait(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

// Run a function that opens a modal dialog; take a picture of the dialog and close it
void shootModal(const QString &file, const std::function<void()> &open, int settle = 700) {
    QTimer::singleShot(settle, qApp, [file] {
        if (QWidget *m = QApplication::activeModalWidget()) {
            m->grab().save(file);
            m->close();
        }
    });
    open();
}

// Average difference per colour channel (0–255) between two pictures of the same size
double meanDiff(const QImage &a0, const QImage &b0) {
    if (a0.isNull() || b0.isNull() || a0.size() != b0.size()) return 255;
    const QImage a = a0.convertToFormat(QImage::Format_RGB32), b = b0.convertToFormat(QImage::Format_RGB32);
    double sum = 0;
    for (int y = 0; y < a.height(); ++y) {
        const QRgb *ra = reinterpret_cast<const QRgb *>(a.constScanLine(y)), *rb = reinterpret_cast<const QRgb *>(b.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            sum += std::abs(qRed(ra[x]) - qRed(rb[x])) + std::abs(qGreen(ra[x]) - qGreen(rb[x])) + std::abs(qBlue(ra[x]) - qBlue(rb[x]));
    }
    return sum / (3.0 * a.width() * a.height());
}

}  // namespace

void pillarSelfTest(ControlWindow *w, const QString &dir) {
    QDir().mkpath(dir);
    QFile reportFile(QDir(dir).filePath("report.txt"));
    reportFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QTextStream report(&reportFile);
    int failures = 0;
    auto check = [&](bool ok, const QString &what) {
        report << (ok ? "PASS  " : "FAIL  ") << what << "\n";
        report.flush();
        if (!ok) ++failures;
    };
    auto shot = [&](const QString &name) { w->grab().save(QDir(dir).filePath(name + ".png")); };

    // Hardware acceleration: the projector is drawn by the GPU, and its picture matches the CPU
    // renderer's picture of the same moment (media with filters, transforms, blur, and slide text).
    auto gpuChecks = [&]() {
        report << "INFO  drawing: " << (Gpu::enabled() ? "GPU, " : "CPU, ") << Gpu::describe() << "\n";
        if (!Gpu::enabled()) return;
        OutputWindow *out = w->screens()->firstAudience();
        SlideView *sv = out ? out->slideView() : nullptr;
        check(sv && sv->gpuActive(), "projector is drawn by the GPU");
        if (!sv || !sv->gpuActive()) return;
        int n = 0;
        auto compare = [&](const QString &what, double limit) {
            wait(700);
            const QImage g = sv->grabGpuFrame();
            const QImage c = sv->grabFrame(g.size());
            const double d = meanDiff(g, c);
            QImage pair(g.width() * 2 + 8, g.height(), QImage::Format_RGB32);
            pair.fill(Qt::darkGray);
            QPainter pp(&pair);
            pp.drawImage(0, 0, g);
            pp.drawImage(g.width() + 8, 0, c);
            pp.end();
            pair.save(QDir(dir).filePath(QString("20-gpu-vs-cpu-%1.png").arg(++n)));
            check(d < limit, QString("GPU picture matches the CPU one: %1 (difference %2 of 255)").arg(what).arg(d, 0, 'f', 2));
        };
        MediaEngine *eng = w->engine();
        const Json props0 = pj::at(eng->media(), "props");
        compare("picture", 3);
        eng->updateProps(Json{{"fit", "cover"}, {"scale", 80}, {"x", 10}, {"rotation", 12}, {"flipH", true}, {"bg", "#203040"},
                              {"sepia", 60}, {"hue", 40}, {"brightness", 120}, {"contrast", 90}, {"opacity", 0.8}});
        compare("colour filters, zoom, move, rotate, flip", 4);
        eng->updateProps(Json{{"blur", 12}});
        compare("blur", 8);
        eng->updateProps(props0.is_object() ? props0 : Json::object());
        // Video (optional: PILLAR_SELFTEST_VIDEO = a short video whose picture doesn't change)
        const QString vid = qEnvironmentVariable("PILLAR_SELFTEST_VIDEO");
        Json &mediaFolders = pj::arr(w->st(), "media");
        if (!vid.isEmpty() && QFile::exists(vid) && !mediaFolders.empty()) {
            w->addPathsToFolder({vid}, &mediaFolders[0]);
            const Json &files = pj::at(mediaFolders[0], "files");
            if (!files.empty()) {
                w->triggerMedia(files[files.size() - 1], mediaFolders[0]);
                wait(2500);
                check(eng->isVideo() && eng->videoFrame().isValid(), "video plays: decoded frames reach the GPU views");
                compare("video", 4);
                eng->updateProps(Json{{"saturate", 30}, {"rotation", -8}, {"scale", 70}, {"fit", "cover"}});
                compare("video with filters and transform", 5);
                eng->updateProps(Json::object());
            }
        }
        const Json &songList = pj::at(w->st(), "songs");
        if (!songList.empty()) {
            w->openSong(pj::str(songList[0], "id"));
            w->goLive(0);
            compare("slide text over the picture", 4);
            w->clearAll();
        }
    };

    wait(800);
    shot("01-start");

    // a song, live, next slide
    const Json &songs = pj::at(w->st(), "songs");
    check(!songs.empty(), "starter songs are there");
    if (!songs.empty()) {
        w->openSong(pj::str(songs[0], "id"));
        check(w->hasCur() && !w->slides().empty(), "song opens with slides");
        w->goLive(0);
        w->nav("next");
        check(w->liveIdx_ == 1, "next slide goes live");
        check(pj::str(w->lastPayload(), "text") == w->slides()[1].text, "live text is slide 2");
        wait(500);
        shot("02-song-live");
        w->addCurToPlaylist();
        check(!pj::at(*w->playlist(), "items").empty(), "song added to the playlist");
    }

    // the Bible
    w->showBible(true);
    w->bibleSearch_->setText("John 3:16-18");
    w->handleBibleQuery(true);
    check(w->hasCur() && w->cur_.kind == "bible" && w->curTitle().contains("3:16"), "typed reference opens the passage: " + w->curTitle());
    w->bibleCardClicked(0, Qt::NoModifier);
    check(pj::str(w->lastPayload(), "text").contains("God so loved"), "verse 16 goes live");
    wait(500);
    shot("03-bible");
    w->keywordSearch("living water", -1);
    check(w->searchResults_->count() > 2, "word search finds verses");
    wait(300);
    shot("04-bible-search");
    w->showBible(false);

    // the projector in a window, and the stage preview
    {
        Json &aud = w->S()["screens"]["audience"];
        if (aud.is_array() && !aud.empty()) aud[0]["display"] = "window";
        Json &stg = w->S()["screens"]["stage"];
        if (stg.is_array() && !stg.empty()) stg[0]["display"] = "window";
        w->applyScreens();
        w->setGroup("audience", true);
        w->setGroup("stage", true);
        wait(1200);
        OutputWindow *out = w->screens()->firstAudience();
        check(out != nullptr, "audience window opens");
        if (out) {   // a projector that Windows minimizes (switching programs) comes straight back
            out->onDisplay = true;
            out->showMinimized();
            wait(600);
            check(!(out->windowState() & Qt::WindowMinimized) && out->isVisible(), "a minimized projector screen puts itself back");
            out->onDisplay = false;
            out->showNormal();
            wait(300);
        }
        if (out) out->grab().save(QDir(dir).filePath("05-projector.png"));
        w->setPreviewScreen("stage");
        wait(900);
        shot("06-stage-preview");
        w->setPreviewScreen("audience");
        w->setGroup("stage", false);
    }

    // black, logo, clear
    w->toggleBlack();
    check(w->black_, "black on");
    w->toggleBlack();
    w->clearAll();
    check(pj::str(w->lastPayload(), "text").isEmpty(), "clear all empties the slide");

    // right-hand tabs
    for (int i = 1; i < 4; ++i) {
        w->rtabs_->setCurrentIndex(i);
        wait(200);
        shot(QString("07-tab-%1").arg(i));
    }
    w->rtabs_->setCurrentIndex(0);

    // a picture in the media bin
    {
        const QString png = QDir(dir).filePath("sample-media.png");
        QImage img(640, 360, QImage::Format_RGB32);
        QLinearGradient g(0, 0, 640, 360);
        g.setColorAt(0, QColor("#0b3275"));
        g.setColorAt(1, QColor("#c0661c"));
        QPainter p(&img);
        p.fillRect(img.rect(), g);
        p.end();
        img.save(png);
        Json &media = pj::arr(w->st(), "media");
        if (!media.empty()) {
            w->addPathsToFolder({png}, &media[0]);
            const Json &files = pj::at(media[0], "files");
            check(!files.empty(), "picture added to the media bin");
            if (!files.empty()) {
                w->triggerMedia(files[0], media[0]);
                check(w->liveMedia().is_object(), "picture goes live");
                wait(600);
                shot("08-media-live");
                shootModal(QDir(dir).filePath("09-media-inspector.png"), [&] { w->openMediaInspector(Json{{"live", true}}); });
                gpuChecks();
            }
        }
    }

    // editors and dialogs
    if (!songs.empty()) w->openSong(pj::str(songs[0], "id"));
    shootModal(QDir(dir).filePath("10-theme-editor.png"), [&] { w->openThemeEditor("default"); }, 1200);
    shootModal(QDir(dir).filePath("11-settings.png"), [&] { w->openSettings(); });
    shootModal(QDir(dir).filePath("12-screens.png"), [&] { w->openScreens(); });
    shootModal(QDir(dir).filePath("13-stage-layouts.png"), [&] { w->openStageLayouts(); }, 1000);
    shootModal(QDir(dir).filePath("14-clear-groups.png"), [&] { w->openClearGroups(); });
    const Json &macros = pj::at(w->st(), "macros");
    if (!macros.empty()) shootModal(QDir(dir).filePath("15-macro.png"), [&] { w->editMacro(pj::str(macros[3], "id")); });
    w->toggleThemeBrowser();
    wait(1200);
    if (w->themeBrowser_) w->themeBrowser_->grab().save(QDir(dir).filePath("16-theme-browser.png"));
    check(w->themeBrowser_ && w->themeBrowser_->isVisible(), "theme browser opens");
    w->toggleThemeBrowser();

    // macros and timers
    if (macros.size() > 3) {
        const Json m = macros[3];   // Teaching countdown: speaker layout, restart the sermon timer
        w->runMacro(m);
        const Json *tm = pj::findById(pj::at(w->st(), "timers"), "tm4");
        check(tm && pj::boolean(*tm, "running"), "macro starts the sermon timer");
        check(pj::str(w->st(), "stageTimerId") == "tm4", "macro puts the timer on stage");
    }

    // the phone remote, over HTTP like the app does it
    {
        Json &r = w->remoteCfg();
        r["enabled"] = true;
        r["port"] = 18789;
        r["pin"] = "4321";
        w->applyRemote();
        wait(700);
        shootModal(QDir(dir).filePath("17-remote.png"), [&] { w->openRemote(); });
        QNetworkAccessManager net;
        auto request = [&](const QString &path, const QByteArray &pin, const QByteArray &post = QByteArray()) {
            QNetworkRequest q(QUrl("http://127.0.0.1:18789" + path));
            if (!pin.isEmpty()) q.setRawHeader("X-PIN", pin);
            q.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
            QNetworkReply *rep = post.isNull() ? net.get(q) : net.post(q, post);
            QEventLoop loop;
            QObject::connect(rep, &QNetworkReply::finished, &loop, &QEventLoop::quit);
            QTimer::singleShot(4000, &loop, &QEventLoop::quit);
            loop.exec();
            const int code = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = rep->readAll();
            rep->deleteLater();
            return std::pair{code, body};
        };
        auto [c1, b1] = request("/api/hello", QByteArray());
        check(c1 == 200 && b1.contains("Pillar"), QString("remote hello answers (%1)").arg(c1));
        auto [c2, b2] = request("/api/state", "0000");
        check(c2 == 401 || c2 == 403, QString("wrong PIN is refused (%1)").arg(c2));
        auto [c3, b3] = request("/api/state", "4321");
        Json state = Json::parse(b3.toStdString(), nullptr, false);
        check(c3 == 200 && pj::boolean(state, "ready"), QString("state with the PIN (%1)").arg(c3));
        auto [c4, b4] = request("/api/cmd", "4321", R"({"cmd":"bibleRef","q":"Psalm 23:1"})");
        check(c4 == 200 && b4.contains("\"ok\":true"), "remote opens Psalm 23:1: " + QString::fromUtf8(b4.left(120)));
        check(pj::str(w->lastPayload(), "text").contains("shepherd"), "Psalm 23:1 is live");
        auto [c5, b5] = request("/api/preview.jpg?w=480", "4321");
        check(c5 == 200 && b5.startsWith("\xFF\xD8"), QString("remote preview picture (%1 bytes)").arg(b5.size()));
        QFile jpg(QDir(dir).filePath("18-remote-preview.jpg"));
        if (jpg.open(QIODevice::WriteOnly)) jpg.write(b5);
    }

    // NDI, Spout, Syphon and Blackmagic outputs: each feed draws what's live at its own size, with a transparent
    // background when asked; without the NDI Runtime or Blackmagic's driver they say what's missing
    {
        VideoOutputs *vo = w->screens()->videoOutputs();
        Json outputConfigs = Json::array({
            {{"id", "st-ndi"}, {"name", "NDI test"}, {"enabled", true}, {"kind", "ndi"}, {"ndiName", "Pillar Test"}, {"resolution", "1280x720"}, {"fps", "30"}, {"alpha", false}},
            {{"id", "st-ndia"}, {"name", "NDI alpha test"}, {"enabled", true}, {"kind", "ndi"}, {"ndiName", "Pillar Test Alpha"}, {"resolution", "1920x1080"}, {"fps", "29.97"}, {"alpha", true}},
            {{"id", "st-dl"}, {"name", "DeckLink test"}, {"enabled", true}, {"kind", "decklink"}, {"device", ""}, {"mode", "720p59.94"}, {"key", "external"}},
            {{"id", "st-dl2"}, {"name", "DeckLink off"}, {"enabled", false}, {"kind", "decklink"}, {"device", ""}, {"mode", "1080p29.97"}, {"key", "off"}},
            {{"id", "st-sp"}, {"name", "Spout test"}, {"enabled", true}, {"kind", "spout"}, {"spoutName", "Pillar Self-Test"}, {"resolution", "1280x720"}, {"fps", "30"}, {"alpha", false}}});
#ifdef PILLAR_SYPHON
        outputConfigs.push_back({{"id", "st-sy"}, {"name", "Syphon test"}, {"enabled", true}, {"kind", "syphon"}, {"syphonName", "Pillar Self-Test"}, {"resolution", "1280x720"}, {"fps", "30"}, {"alpha", false}});
#endif
        w->S()["videoOutputs"] = std::move(outputConfigs);
        w->pushSettings();
        wait(2000);
        QString why;
        if (Ndi::available(&why)) {
            report << "INFO  NDI runtime: " << Ndi::runtimeInfo() << "\n";
            check(vo->running("st-ndi") && vo->framesSent("st-ndi") >= 30, QString("NDI output sends frames (%1 in 2 s): %2").arg(vo->framesSent("st-ndi")).arg(vo->status("st-ndi")));
            const QImage f = vo->lastFrame("st-ndi");
            check(f.size() == QSize(1280, 720), QString("NDI frame is the size asked for (%1×%2)").arg(f.width()).arg(f.height()));
            int opaque = 0, clear = 0, lit = 0;
            const QImage a = vo->lastFrame("st-ndia");
            for (int y = 0; y < a.height(); y += 16)
                for (int x = 0; x < a.width(); x += 16) {
                    const QColor c = a.pixelColor(x, y);
                    if (c.alpha() == 0) ++clear;
                    else if (c.alpha() == 255) ++opaque;
                    if (c.alpha() > 0 && c.lightness() > 160) ++lit;
                }
            check(a.size() == QSize(1920, 1080) && clear > opaque && lit > 0, QString("transparent NDI output: background clear, words kept (%1 clear, %2 opaque, %3 bright samples)").arg(clear).arg(opaque).arg(lit));
            if (OutputWindow *out = w->screens()->firstAudience()) {
                const double dd = meanDiff(f, out->slideView()->grabFrame(QSize(1280, 720)));
                check(dd < 3, QString("NDI picture matches the projector (difference %1 of 255)").arg(dd, 0, 'f', 2));
            }
        } else {
            report << "INFO  NDI: " << why << "\n";
            check(!vo->running("st-ndi") && vo->status("st-ndi").contains("NDI Runtime"), "without the NDI Runtime, the NDI output says how to get it");
        }
        if (DeckLink::available(&why) && !DeckLink::devices().isEmpty()) {
            const auto cards = DeckLink::devices();
            report << "INFO  DeckLink: " << cards[0].name << " (" << cards[0].model << "), " << cards[0].modes.size() << " modes\n";
            check(vo->running("st-dl") && vo->status("st-dl").startsWith("Playing 720p59.94"), "DeckLink output plays 720p59.94 with fill and key: " + vo->status("st-dl"));
            check(!vo->running("st-dl2"), "a DeckLink output that's turned off doesn't start");
        } else {
            report << "INFO  DeckLink: " << why << "\n";
            check(!vo->running("st-dl") && !vo->status("st-dl").isEmpty(), "without a Blackmagic card, the DeckLink output says why: " + vo->status("st-dl"));
        }
        if (Spout::available(&why)) {
            check(vo->running("st-sp") && vo->framesSent("st-sp") >= 30, QString("Spout output sends frames (%1 in 2 s): %2").arg(vo->framesSent("st-sp")).arg(vo->status("st-sp")));
            const QImage got = Spout::receive("Pillar Self-Test");
            const QImage sent = vo->lastFrame("st-sp");
            const double dd = got.isNull() ? 255 : meanDiff(got.convertToFormat(QImage::Format_RGB32), sent.convertToFormat(QImage::Format_RGB32));
            check(got.size() == QSize(1280, 720) && dd < 3, QString("a Spout receiver gets the live picture (%1×%2, difference %3 of 255)").arg(got.width()).arg(got.height()).arg(dd, 0, 'f', 2));
        } else {
            report << "INFO  Spout: " << why << "\n";
            check(!vo->running("st-sp") && !vo->status("st-sp").isEmpty(), "where Spout can't run, the Spout output says why: " + vo->status("st-sp"));
        }
#ifdef PILLAR_SYPHON
        if (Syphon::available(&why)) {
            check(vo->running("st-sy") && vo->framesSent("st-sy") >= 30,
                  QString("Syphon output publishes frames (%1 in 2 s): %2").arg(vo->framesSent("st-sy")).arg(vo->status("st-sy")));
        } else {
            report << "INFO  Syphon: " << why << "\n";
            check(!vo->running("st-sy") && !vo->status("st-sy").isEmpty(), "where Syphon can't run, the output says why: " + vo->status("st-sy"));
        }
#endif
        shootModal(QDir(dir).filePath("22-video-outputs.png"), [&] { w->openVideoOutputs(); }, 1200);
        // the Blackmagic page (only DeckLink outputs left, so it's the one shown)
        Json &outs = w->S()["videoOutputs"];
        outs.erase(outs.begin(), outs.begin() + 2);
        w->pushSettings();
        wait(400);
        shootModal(QDir(dir).filePath("23-video-outputs-blackmagic.png"), [&] { w->openVideoOutputs(); }, 1000);
#ifdef PILLAR_SYPHON
        outs.erase(outs.begin(), outs.begin() + 3);   // leave Syphon selected for its page
#else
        outs.erase(outs.begin(), outs.begin() + 2);   // leave Spout selected for its page
#endif
        w->pushSettings();
        wait(400);
#ifdef PILLAR_SYPHON
        shootModal(QDir(dir).filePath("24-video-outputs-syphon.png"), [&] { w->openVideoOutputs(); }, 1000);
#else
        shootModal(QDir(dir).filePath("24-video-outputs-spout.png"), [&] { w->openVideoOutputs(); }, 1000);
#endif
        w->S()["videoOutputs"] = Json::array();
        w->pushSettings();
        wait(300);
        check(!vo->running("st-ndi") && !vo->running("st-dl") && !vo->running("st-sp")
#ifdef PILLAR_SYPHON
              && !vo->running("st-sy")
#endif
              , "removed outputs stop");
    }

    // Audio and Dante: the channel picking, media sound sent to a Dante device, and a route
    // bringing a Dante input pair through to an output pair (real devices when the machine has them)
    {
        QAudioFormat i16, f32;
        i16.setSampleRate(48000);
        i16.setChannelCount(4);
        i16.setSampleFormat(QAudioFormat::Int16);
        f32.setSampleRate(48000);
        f32.setChannelCount(2);
        f32.setSampleFormat(QAudioFormat::Float);
        const qint16 in[8] = {100, 200, 16384, -16384, 1, 2, 8192, -8192};   // two frames of 4 channels
        float out[4] = {9, 9, 9, 9};
        const float peak = routeSamples(reinterpret_cast<const char *>(in), 2, i16, 2, false, reinterpret_cast<char *>(out), f32, 0, 1.0f);
        check(std::fabs(out[0] - 0.5f) < 0.001f && std::fabs(out[1] + 0.5f) < 0.001f && std::fabs(out[2] - 0.25f) < 0.001f && std::fabs(peak - 0.5f) < 0.001f,
              QString("audio routing picks channels 3–4 into 1–2 (%1, %2, %3, %4)").arg(out[0]).arg(out[1]).arg(out[2]).arg(out[3]));

        QAudioDevice danteOut, danteIn, plainOut;
        for (const auto &dev : AudioDevices::outputs()) {
            if (AudioDevices::isDante(dev) && danteOut.isNull()) danteOut = dev;
            if (!AudioDevices::isDante(dev) && plainOut.isNull()) plainOut = dev;
        }
        for (const auto &dev : AudioDevices::inputs())
            if (AudioDevices::isDante(dev) && !dev.description().startsWith("Monitor of") && danteIn.isNull()) danteIn = dev;
        if (!AudioDevices::isDante(QMediaDevices::defaultAudioOutput()) && !QMediaDevices::defaultAudioOutput().isNull()) plainOut = QMediaDevices::defaultAudioOutput();
        report << "INFO  sound devices: " << AudioDevices::outputs().size() << " outputs, " << AudioDevices::inputs().size() << " inputs\n";
        Json &audio = pj::obj(w->S(), "audio");
        if (!danteOut.isNull()) {
            audio["mediaDevice"] = ss(AudioDevices::key(danteOut));
            audio["mediaDeviceName"] = ss(danteOut.description());
            w->pushSettings();
            check(w->engine()->audioDevice().description() == danteOut.description(), "media sound goes to the Dante device: " + w->audioRouter()->mediaDeviceName());
        }
        if (!danteIn.isNull() && !plainOut.isNull()) {
            audio["routes"] = Json::array({{{"id", "st-route"}, {"name", "From the desk"}, {"enabled", true}, {"inDevice", ss(AudioDevices::key(danteIn))}, {"inDeviceName", ss(danteIn.description())},
                                             {"inChannel", 3}, {"mono", false}, {"outDevice", ss(AudioDevices::key(plainOut))}, {"outDeviceName", ss(plainOut.description())}, {"outChannel", 1}, {"gain", 1.0}}});
            w->pushSettings();
            wait(1500);
            AudioRoute *r = w->audioRouter()->route("st-route");
            const float lvl = r ? r->level() : 0;
            check(r && r->running() && r->framesPassed() > 24000, QString("a Dante input route passes sound (%1 frames, level %2): %3").arg(r ? r->framesPassed() : 0).arg(lvl, 0, 'f', 2).arg(w->audioRouter()->status("st-route")));
            if (qEnvironmentVariableIsSet("PILLAR_SELFTEST_TONE")) check(lvl > 0.2f, QString("the tone on Dante channels 3–4 arrives (level %1)").arg(lvl, 0, 'f', 2));
        } else {
            audio["routes"] = Json::array({{{"id", "st-route"}, {"name", "From the desk"}, {"enabled", true}, {"inDeviceName", "DVS Receive 1-2 (Dante Virtual Soundcard)"}, {"inChannel", 1}, {"outDeviceName", ""}, {"outChannel", 1}}});
            w->pushSettings();
            const QString st = w->audioRouter()->status("st-route");
            check(!w->audioRouter()->route("st-route")->running() && st.contains("Can't find"), "without Dante Virtual Soundcard, a route says what's missing: " + st);
        }
        shootModal(QDir(dir).filePath("25-audio-dante.png"), [&] { w->openAudio(); }, 1200);
        audio = Json::object();
        w->pushSettings();
        check(!w->audioRouter()->route("st-route"), "removed audio routes stop");
    }

    // Lighting (QLC+): connect to QLC+'s web interface, then macros start and stop a function, press a
    // virtual console button and set a DMX channel, each read back from QLC+ (or, without QLC+, the
    // connection says what's wrong)
    {
        QlcClient *q = w->qlc();
        const int qport = qEnvironmentVariableIntValue("PILLAR_SELFTEST_QLC_PORT");
        w->S()["qlc"] = {{"enabled", true}, {"host", "127.0.0.1"}, {"port", qport > 0 ? qport : 9999}};
        w->pushSettings();
        for (int i = 0; i < 40 && !(q->connected() && !q->functions().isEmpty()) && !q->status().startsWith("Nothing"); ++i) wait(100);
        wait(400);   // the function and widget types arrive one by one
        auto askNow = [&](const QString &cmd, const QStringList &args) {
            QStringList got;
            bool done = false;
            q->ask(cmd, args, [&](const QStringList &r) { got = r; done = true; });
            for (int i = 0; i < 30 && !done; ++i) wait(50);
            return got;
        };
        if (q->connected()) {
            report << "INFO  QLC+: " << q->functions().size() << " functions, " << q->widgets().size() << " widgets\n";
            check(!q->functions().isEmpty() && !q->widgets().isEmpty(), "QLC+ lists its functions and virtual console widgets");
            int fid = -1, bid = -1;
            QString fname, bname;
            for (const auto &f : q->functions())
                if (f.type == "Scene" && fid < 0) { fid = f.id; fname = f.name; }
            for (const auto &wd : q->widgets())
                if (wd.type == "Button" && bid < 0 && !wd.name.isEmpty()) { bid = wd.id; bname = wd.name; }
            auto macro = [&](const Json &action) { w->runMacro({{"id", "st-qlc"}, {"name", "Lights"}, {"actions", Json::array({action})}}); wait(300); };
            macro({{"type", "qlcFunction"}, {"function", fid}, {"functionName", ss(fname)}, {"mode", "start"}});
            const QString s1 = askNow("getFunctionStatus", {QString::number(fid)}).value(0);
            macro({{"type", "qlcFunction"}, {"function", fid}, {"functionName", ss(fname)}, {"mode", "toggle"}});
            const QString s2 = askNow("getFunctionStatus", {QString::number(fid)}).value(0);
            check(s1 == "Running" && s2 == "Stopped", QString("a macro starts the QLC+ scene “%1”, and toggles it off again (%2, %3)").arg(fname, s1, s2));
            QStringList r0 = askNow("getWidgetStatus", {QString::number(bid)});
            const QString b0 = r0.isEmpty() ? QString("?") : r0.last();
            macro({{"type", "qlcWidget"}, {"widget", bid}, {"widgetName", ss(bname)}, {"widgetType", "Button"}, {"value", "press"}});
            QStringList r1 = askNow("getWidgetStatus", {QString::number(bid)});
            const QString b1 = r1.isEmpty() ? QString("?") : r1.last();
            macro({{"type", "qlcWidget"}, {"widget", bid}, {"widgetName", ss(bname)}, {"widgetType", "Button"}, {"value", "press"}});
            check(b0 != b1, QString("a macro presses the QLC+ button “%1” (status %2 → %3)").arg(bname, b0, b1));
            macro({{"type", "qlcChannel"}, {"address", 3}, {"value", 123}});
            const QStringList ch = askNow("getChannelsValues", {"1", "1", "4"});
            check(ch.size() >= 9 && ch[6] == "3" && ch[7] == "123", "a macro sets DMX channel 3 to 123: " + ch.mid(0, 12).join('|'));
            macro({{"type", "qlcChannel"}, {"address", 3}, {"value", 0}});
            askNow("sdResetChannel", {"2"});
        } else {
            report << "INFO  QLC+: " << q->status() << "\n";
            check(q->status().contains("QLC+"), "without QLC+, the connection says what's wrong: " + q->status());
        }
        shootModal(QDir(dir).filePath("26-lighting-qlc.png"), [&] { w->openLighting(); }, 900);
        // a macro with each kind of QLC+ action, in the macro editor
        Json &macros = pj::arr(w->st(), "macros");
        const int fid0 = q->functions().isEmpty() ? 0 : q->functions()[0].id;
        const QString fn0 = q->functions().isEmpty() ? QString("Warm wash") : q->functions()[0].name;
        macros.push_back({{"id", "st-qlc-macro"}, {"name", "Sermon lights"}, {"color", "#7a4a00"},
                          {"actions", Json::array({{{"type", "qlcFunction"}, {"function", fid0}, {"functionName", ss(fn0)}, {"mode", "start"}},
                                                   {{"type", "qlcWidget"}, {"widget", 1}, {"widgetName", "Black"}, {"widgetType", "Button"}, {"value", "press"}},
                                                   {{"type", "qlcChannel"}, {"address", 3}, {"value", 200}}})}});
        shootModal(QDir(dir).filePath("27-macro-qlc.png"), [&] { w->editMacro("st-qlc-macro"); }, 700);
        for (auto it = macros.begin(); it != macros.end(); ++it)
            if (pj::str(*it, "id") == "st-qlc-macro") { macros.erase(it); break; }
        w->renderMacros();
        w->S()["qlc"] = {{"enabled", false}};
        w->pushSettings();
        check(!q->connected() && q->status() == "Off", "turning QLC+ off disconnects");
    }

    // New Song: one blank slide, opened in the slide editor with a live picture of the slide; what's
    // typed there becomes the song. New Presentation: an empty presentation (no text dialog) that a
    // picture dropped on it replaces the blank slide of.
    {
        const size_t songsBefore = pj::at(w->st(), "songs").size();
        w->newSong();
        wait(300);
        const Json &songs2 = pj::at(w->st(), "songs");
        const Json *ns = songs2.size() > songsBefore ? &songs2[songs2.size() - 1] : nullptr;
        check(ns && pj::str(*ns, "title").startsWith(I18n::t("Untitled song")), "New Song makes an untitled song right away");
        check(ns && !QApplication::activeModalWidget() && w->slides_.size() == 1 && w->slides_[0].text.isEmpty() && w->slides_[0].label == "Verse 1",
              "the new song is one blank slide, without a dialog");
        check(ns && !ns->contains("theme") && !ns->contains("themeRef"), "the new song uses the default theme");
        w->grab().save(QDir(dir).filePath("31-new-song.png"));
        // its slide is then edited like any other (right-click ▸ Edit slide…), with a picture of the slide
        bool editorOpen = false, previewDrawn = false;
        QTimer::singleShot(800, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m) return;
            editorOpen = true;
            if (auto *pic = m->findChild<QLabel *>("slidePreview")) previewDrawn = !pic->pixmap().isNull();
            const auto edits = m->findChildren<QPlainTextEdit *>();
            if (!edits.isEmpty()) edits.first()->setPlainText("Amazing love\nHow can it be");
            wait(300);
            m->grab().save(QDir(dir).filePath("31b-new-song-slide-editor.png"));
            for (auto *b : m->findChildren<QPushButton *>())
                if (b->text() == I18n::t("Save")) { b->click(); break; }
        });
        w->slideCtxAction("edit", 0);
        wait(300);
        check(editorOpen && previewDrawn, "Edit slide… on the new song's slide opens the editor, with a picture of the slide");
        check(ns && w->slides_.size() == 1 && w->slides_[0].text == "Amazing love\nHow can it be" && w->slides_[0].label == "Verse 1",
              "what's typed on the first slide becomes the song (" + (ns ? pj::str(*ns, "lyrics").replace('\n', " / ") : QString()) + ")");
        const QString songId = ns ? pj::str(*ns, "id") : QString();

        const size_t presBefore = pj::at(w->st(), "presentations").size();
        w->editPres(QString(), false);
        wait(200);
        const Json &pres = pj::at(w->st(), "presentations");
        const Json *np = pres.size() > presBefore ? &pres[pres.size() - 1] : nullptr;
        check(np && !QApplication::activeModalWidget() && w->slides_.size() == 1 && Slides::isBlank(w->slides_[0]),
              "New Presentation makes an empty presentation with one blank slide, without the text dialog");
        check(np && pj::str(w->presTarget_, "presId") == pj::str(*np, "id"), "the Bible's Add to current presentation goes to the new presentation");
        const QString picPath = QDir(dir).filePath("new-pres-picture.png");
        {
            QImage img(320, 180, QImage::Format_RGB32);
            img.fill(QColor(40, 90, 160));
            img.save(picPath);
        }
        w->mediaDropped(-1, -1, true, picPath);
        wait(300);
        check(w->slides_.size() == 1 && w->slides_[0].hasMedia(), "a picture dropped on the new presentation takes the blank slide's place");
        w->grab().save(QDir(dir).filePath("32-new-presentation.png"));
        if (np) {
            const QString pid = pj::str(*np, "id");
            Json &pl = pj::arr(w->st(), "presentations");
            for (auto i = pl.begin(); i != pl.end(); ++i) if (pj::str(*i, "id") == pid) { pl.erase(i); break; }
            w->renderLibraries();
        }
        if (!songId.isEmpty()) {
            Json &sl = pj::arr(w->st(), "songs");
            for (auto i = sl.begin(); i != sl.end(); ++i) if (pj::str(*i, "id") == songId) { sl.erase(i); break; }
            w->cur_ = ControlWindow::Cur();
            w->slides_.clear();
            w->renderSlides();
            w->renderSongList();
        }
    }

    // A motion background on a song slide keeps playing: going to the next slide and back doesn't
    // start it again
    {
        QString vwhy, cerr;
        const QString clip = QDir(dir).filePath("motion-background.mp4");
        if (VideoUpscale::available(&vwhy) && VideoUpscale::makeTestClip(clip, QSize(160, 90), 120, 12, false, &cerr)) {
            const QString id = qs(uid());
            pj::arr(w->st(), "songs").push_back({{"id", ss(id)}, {"title", "Motion test"}, {"author", ""},
                                                  {"lyrics", "[Verse 1]\nFirst line here\n\nSecond line here\n\nThird line here"}});
            w->openSong(id);
            wait(150);
            w->mediaDropped(-1, 0, false, clip);   // the video onto slide 1, as its background
            wait(150);
            MediaEngine *eng = w->engine();
            w->goLive(0);
            wait(2500);
            const double t1 = eng->position();
            w->goLive(1);
            wait(1200);
            const double t2 = eng->position();
            w->goLive(0);
            wait(600);
            const double t3 = eng->position();
            w->goLive(2);
            wait(300);
            w->goLive(0);
            wait(300);
            const double t4 = eng->position();
            report << "INFO  motion background position: " << t1 << " → " << t2 << " → " << t3 << " → " << t4 << "\n";
            check(eng->isVideo() && t1 > 1.0 && t2 > t1 && t3 > t2 && t4 > t3,
                  QString("a slide's motion background keeps going when you come back to the slide (%1 s → %2 s → %3 s → %4 s)").arg(t1).arg(t2).arg(t3).arg(t4));
            w->clearAll();
            wait(600);
            // a video slide of its own (a presentation's): back to it from a words slide, it keeps going
            const QString pid = qs(uid());
            Json &libs = pj::arr(w->st(), "libraries");
            pj::arr(w->st(), "presentations").push_back({{"id", ss(pid)}, {"libId", libs.empty() ? Json("") : libs[0]["id"]}, {"title", "Motion slides"},
                                                          {"text", ss("@media " + clip + "\n\nWelcome")}});
            w->openPres(pid);
            wait(150);
            w->goLive(0);
            wait(2000);
            const double p1 = eng->position();
            w->goLive(1);
            wait(800);
            w->goLive(0);
            wait(400);
            const double p2 = eng->position();
            check(eng->isVideo() && p1 > 1.0 && p2 > p1 + 0.8, QString("a video slide keeps going when you come back to it (%1 s → %2 s)").arg(p1).arg(p2));
            w->clearAll();
            wait(600);
            w->goLive(0);
            wait(300);
            check(eng->position() < p2, QString("after Clear, the video slide starts again (%1 s)").arg(eng->position()));
            w->clearAll();
            Json &pl = pj::arr(w->st(), "presentations");
            for (auto k = pl.begin(); k != pl.end(); ++k) if (pj::str(*k, "id") == pid) { pl.erase(k); break; }
            Json &sl = pj::arr(w->st(), "songs");
            for (auto k = sl.begin(); k != sl.end(); ++k) if (pj::str(*k, "id") == id) { sl.erase(k); break; }
            w->cur_ = ControlWindow::Cur();
            w->slides_.clear();
            w->renderSlides();
            w->renderSongList();
        } else {
            report << "INFO  motion background: no test clip (" << vwhy << cerr << ")\n";
        }
    }

    // Groups and slide labels (right-click a slide): Group ▸ changes only that slide's group, Group
    // colour ▸ recolours that group everywhere, Slide label ▸ adds "Repeat" etc. at the caption's right
    {
        auto addSong = [&](const QString &lyrics, const QString &arr) {
            const QString id = qs(uid());
            pj::arr(w->st(), "songs").push_back({{"id", ss(id)}, {"title", "Label test"}, {"author", ""}, {"lyrics", ss(lyrics)}, {"arrangement", ss(arr)}});
            w->openSong(id);
            wait(150);
            return id;
        };
        auto captions = [&]() {
            QStringList out;
            if (!w->grid_->sections().empty())
                for (const auto &c : w->grid_->sections()[0].cards) out << c.caption + (c.tag.isEmpty() ? QString() : "|" + c.tag);
            return out.join(", ");
        };
        auto songText = [&](const QString &id) { Json *x = w->findSong(id); return x ? pj::str(*x, "lyrics") : QString(); };
        auto songArr = [&](const QString &id) { Json *x = w->findSong(id); return x ? pj::str(*x, "arrangement") : QString(); };
        auto chk = [&](bool ok, const QString &what, const QString &got) { check(ok, what + (ok ? QString() : " -> " + got)); };
        QStringList made;
        made << addSong("[Verse 1]\nLine one\n\nLine two\n\nLine three\n\n[Chorus]\nLine four", "");
        chk(captions() == "Verse 1, Verse 1, Verse 1, Chorus", "every slide shows its group", captions());
        w->setSlideGroup(1, "Bridge");
        chk(captions() == "Verse 1, Bridge, Verse 1, Chorus", "Group ▸ Bridge changes only that slide", captions());
        w->setSlideTag(2, "Repeat");
        chk(captions() == "Verse 1, Bridge, Verse 1|Repeat, Chorus" && songText(made.last()).contains("@label Repeat"),
              "Slide label ▸ Repeat shows beside the group", captions());
        w->setGroupColor("Bridge", QColor("#16808a"));
        wait(300);
        w->grab().save(QDir(dir).filePath("34b-slide-captions.png"));
        check(!w->grid_->sections().empty() && w->grid_->sections()[0].cards[1].group == QColor("#16808a"), "Group colour ▸ recolours the group");
        // the menu, with its Group submenu open
        QTimer::singleShot(600, qApp, [&] {
            if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
                for (QAction *a : menu->actions())
                    if (a->menu() && a->text().contains(I18n::t("Group")) && !a->text().contains(I18n::t("Group colour"))) {
                        menu->setActiveAction(a);
                        a->menu()->popup(menu->mapToGlobal(menu->actionGeometry(a).topRight()));
                        break;
                    }
                wait(400);
                if (QScreen *sc = QGuiApplication::primaryScreen()) sc->grabWindow(0).save(QDir(dir).filePath("34-slide-groups-and-labels.png"));
                if (QWidget *pp = QApplication::activePopupWidget()) pp->close();
                if (QWidget *pp = QApplication::activePopupWidget()) pp->close();
            }
        });
        w->slideMenu(0, 2, w->grid_->viewport()->mapToGlobal(w->grid_->cardRect(0, 2).center()));
        wait(300);
        w->setSlideTag(2, QString());
        w->setGroupColor("Bridge", QColor());
        chk(captions() == "Verse 1, Bridge, Verse 1, Chorus" && !songText(made.last()).contains("@label"), "a slide label can be removed", captions());
        // with an arrangement: the group of a group's first slide changes everywhere it's sung
        made << addSong("[Verse 1]\nLine one\n\nLine two\n\n[Chorus]\nLine four", "Verse 1, Chorus, Verse 1, Chorus");
        w->setSlideGroup(0, "Intro");
        chk(songArr(made.last()) == "Intro, Verse 1, Chorus, Intro, Verse 1, Chorus" && w->slides_.size() == 6 && w->slides_[0].text == "Line one" && w->slides_[3].text == "Line one",
              "an arranged song keeps playing every slide after a group change", songArr(made.last()));
        w->setSlideGroup(0, "Verse 1");
        chk(songArr(made.last()) == "Verse 1, Chorus, Verse 1, Chorus" && songText(made.last()).startsWith("[Verse 1]\nLine one\n\nLine two"),
              "and back", songArr(made.last()) + " / " + songText(made.last()).left(20));
        // a slide in the middle of a group: an arrangement can't name both halves, so nothing changes
        made << addSong("[Verse 1]\nLine one\n\nLine two\n\nLine three\n\n[Chorus]\nLine four", "Verse 1, Chorus, Verse 1");
        w->setSlideGroup(1, "Bridge");
        chk(songArr(made.last()) == "Verse 1, Chorus, Verse 1" && !songText(made.last()).contains("Bridge") && w->slides_.size() == 7,
            "an arranged song's group isn't split where its arrangement can't follow", songArr(made.last()));
        Json &sl = pj::arr(w->st(), "songs");
        for (const QString &id : made)
            for (auto k = sl.begin(); k != sl.end(); ++k) if (pj::str(*k, "id") == id) { sl.erase(k); break; }
        w->cur_ = ControlWindow::Cur();
        w->slides_.clear();
        w->renderSlides();
        w->renderSongList();
    }

    // Companion: a stand-in for Companion's HTTP API (answering as Companion's own code does: 200 "ok",
    // 204 for an empty button, 404 for an unknown custom variable, 403 with the API turned off) checks
    // that macros press buttons and set variables, that a slide's macro runs when the slide is shown,
    // and the remote commands and state the Pillar module for Companion uses
    {
        auto chk = [&](bool ok, const QString &what, const QString &got) { check(ok, what + (ok ? QString() : " -> " + got)); };
        QStringList hits;
        bool apiOff = false;
        QTcpServer fake;
        fake.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&fake, &QTcpServer::newConnection, &fake, [&] {
            while (QTcpSocket *sock = fake.nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                QObject::connect(sock, &QTcpSocket::readyRead, sock, [&, sock, buf] {
                    *buf += sock->readAll();
                    for (;;) {
                        const int end = buf->indexOf("\r\n\r\n");
                        if (end < 0) return;
                        const QList<QByteArray> lines = buf->left(end).split('\n');
                        int len = 0;
                        for (const QByteArray &l : lines)
                            if (l.toLower().startsWith("content-length:")) len = l.mid(15).trimmed().toInt();
                        if (buf->size() < end + 4 + len) return;
                        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
                        buf->remove(0, end + 4 + len);
                        const QString method = QString::fromLatin1(first.value(0)), target = QString::fromLatin1(first.value(1));
                        const QString path = target.section('?', 0, 0);
                        int code = 200;
                        QByteArray body = "ok";
                        if (path == "/") body = "<!doctype html><title>Bitfocus Companion</title>";
                        else if (apiOff) { code = 403; body.clear(); }
                        else if (path.startsWith("/api/location/")) { if (path.section('/', 4, 4).toInt() >= 5) { code = 204; body.clear(); } }
                        else if (path.startsWith("/api/custom-variable/")) { if (path.section('/', 3, 3) != "pillar_cue") { code = 404; body = "Not found"; } }
                        else { code = 404; body.clear(); }
                        if (path != "/") hits << method + " " + QUrl::fromPercentEncoding(target.toUtf8());
                        const char *reason = code == 200 ? "OK" : code == 204 ? "No Content" : code == 403 ? "Forbidden" : "Not Found";
                        sock->write("HTTP/1.1 " + QByteArray::number(code) + " " + reason + "\r\nContent-Type: text/html\r\nContent-Length: " +
                                    QByteArray::number(code == 204 ? 0 : body.size()) + "\r\n\r\n" + (code == 204 ? QByteArray() : body));
                    }
                });
                QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });
        w->S()["companion"] = {{"host", "127.0.0.1"}, {"port", fake.serverPort()}};
        w->pushSettings();
        CompanionClient *cc = w->companion();
        auto testNow = [&] {
            bool done = false, ok = false;
            QString msg;
            cc->test([&](bool o, const QString &m) { ok = o; msg = m; done = true; });
            for (int i = 0; i < 60 && !done; ++i) wait(50);
            return std::make_pair(ok, msg);
        };
        auto [ok1, msg1] = testNow();
        chk(ok1, "Companion ▸ Test connection finds Companion", msg1);
        apiOff = true;
        auto [ok2, msg2] = testNow();
        chk(!ok2 && msg2.contains("HTTP Remote Control"), "with Companion's HTTP API off, the test says where to turn it on", msg2);
        apiOff = false;
        auto waitHits = [&](int n) { for (int i = 0; i < 60 && hits.size() < n; ++i) wait(50); };

        // a song with a slide that runs a macro when shown
        const QString sid = qs(uid());
        pj::arr(w->st(), "songs").push_back({{"id", ss(sid)}, {"title", "Cue test"}, {"author", ""}, {"lyrics", "[Verse 1]\nLine one\n\nLine two\n\n[Chorus]\nLine three"}, {"arrangement", ""}});
        w->openSong(sid);
        wait(150);
        Json &macros = pj::arr(w->st(), "macros");
        macros.push_back({{"id", "st-comp"}, {"name", "Camera 2"}, {"color", "#5b2a86"},
                          {"actions", Json::array({{{"type", "companionPress"}, {"page", 1}, {"row", 0}, {"column", 2}, {"op", "press"}},
                                                   {{"type", "companionPress"}, {"page", 2}, {"row", 1}, {"column", 3}, {"op", "step"}, {"step", 3}},
                                                   {{"type", "companionVariable"}, {"name", "pillar_cue"}, {"value", "{title} – {group} {slide} A+B&C"}}})}});
        w->goLive(2);
        hits.clear();
        w->runMacro(macros.back());
        waitHits(3);
        hits.sort();
        chk(hits.size() == 3 && hits[0] == "POST /api/custom-variable/pillar_cue/value?value=Cue test – Chorus 3 A+B&C" && hits[1] == "POST /api/location/1/0/2/press" &&
                hits[2] == "POST /api/location/2/1/3/step?step=3",
            "a macro presses Companion buttons and sets a custom variable to what's live", hits.join(" | "));
        QStringList failures;
        auto conn = QObject::connect(cc, &CompanionClient::failed, w, [&](const QString &m) { failures << m; });
        hits.clear();
        w->runMacro({{"id", "x"}, {"name", "x"},
                     {"actions", Json::array({Json{{"type", "companionPress"}, {"page", 1}, {"row", 7}, {"column", 0}}, Json{{"type", "companionVariable"}, {"name", "nope"}, {"value", "1"}}})}});
        waitHits(2);
        for (int i = 0; i < 40 && failures.size() < 2; ++i) wait(50);
        failures.sort();
        chk(failures.size() == 2 && failures[0].contains("no button at 1/7/0") && failures[1].contains("no custom variable “nope”"),
            "a button that isn't there, and an unknown variable, are reported", failures.join(" | "));
        QObject::disconnect(conn);

        w->setSlideMacro(1, "st-comp");
        chk(!w->grid_->sections().empty() && w->grid_->sections()[0].cards[1].macroMark && !w->grid_->sections()[0].cards[0].macroMark,
            "Run macro when shown marks the slide with ⚡", QString());
        hits.clear();
        w->goLive(0);
        wait(300);
        const int before = int(hits.size());
        w->goLive(1);
        waitHits(3);
        const int shown = int(hits.size());
        w->refreshAfterTheme();   // redrawing the live slide doesn't run its macro again
        wait(400);
        const int redrawn = int(hits.size());
        w->goLive(1);
        waitHits(6);
        chk(before == 0 && shown == 3 && redrawn == 3 && hits.size() == 6, "a slide's macro runs each time the slide is shown, not when it's only redrawn",
            QString("%1 %2 %3 %4").arg(before).arg(shown).arg(redrawn).arg(hits.size()));
        w->grab().save(QDir(dir).filePath("35-slide-macro.png"));

        // the remote API, as the Pillar module for Companion uses it
        auto cmd = [&](const Json &c) { return w->remoteCommand(c); };
        cmd({{"cmd", "black"}, {"on", true}});
        cmd({{"cmd", "black"}, {"on", true}});
        const bool blackOn = w->black_;
        cmd({{"cmd", "black"}, {"on", false}});
        chk(blackOn && !w->black_, "black on/off from Companion sets it, rather than toggling", QString());
        Json r = cmd({{"cmd", "group"}, {"name", "chorus"}});
        chk(pj::boolean(r, "ok") && w->liveIdx_ == 2, "Go to group shows the chorus", QString::fromStdString(r.dump()));
        cmd({{"cmd", "first"}});
        const int firstIdx = w->liveIdx_;
        cmd({{"cmd", "last"}});
        chk(firstIdx == 0 && w->liveIdx_ == 2, "first and last slide", QString("%1 %2").arg(firstIdx).arg(w->liveIdx_));
        r = cmd({{"cmd", "group"}, {"name", "Bridge"}});
        chk(!pj::boolean(r, "ok") && pj::str(r, "error").contains("Bridge"), "a group that isn't there is answered", QString::fromStdString(r.dump()));
        const Json state = w->remoteState();
        const Json &sl = pj::at(state, "slides");
        chk(sl.size() == 3 && pj::str(sl[1], "group") == "Verse 1" && pj::str(sl[2], "group") == "Chorus" && pj::str(sl[2], "color") == "#b3302a" &&
                pj::at(pj::at(state, "live"), "logo").is_boolean() && !pj::str(state, "version").isEmpty(),
            "the remote state has each slide's group and colour, the logo and Pillar's version", QString::fromStdString(sl.dump()).left(300));

        {   // the installer puts the module package in companion\ next to Pillar.exe
            QDir cdir(QDir(QCoreApplication::applicationDirPath()).filePath("companion"));
            const QStringList tgz = cdir.entryList({"*.tgz"}, QDir::Files);
            if (tgz.isEmpty()) report << "INFO  no Companion module package next to Pillar (a development build)\n";
            else check(QFileInfo(cdir.filePath(tgz[0])).size() > 10000, "the Companion module package is next to Pillar: " + tgz[0]);
        }
        shootModal(QDir(dir).filePath("36-companion.png"), [&] { w->openCompanion(); }, 700);
        shootModal(QDir(dir).filePath("37-macro-companion.png"), [&] { w->editMacro("st-comp"); }, 700);
        for (auto it = macros.begin(); it != macros.end(); ++it)
            if (pj::str(*it, "id") == "st-comp") { macros.erase(it); break; }
        Json &songs = pj::arr(w->st(), "songs");
        for (auto k = songs.begin(); k != songs.end(); ++k) if (pj::str(*k, "id") == sid) { songs.erase(k); break; }
        w->clearAll();
        w->cur_ = ControlWindow::Cur();
        w->slides_.clear();
        w->renderSlides();
        w->renderSongList();
        w->renderMacros();
        w->S().erase("companion");
        w->pushSettings();
    }

    // Fonts: a font that turns up while Pillar runs (here: put in Pillar's fonts folder, as a font
    // installed for this user only, or a portable copy's font, would be) is found without restarting,
    // joins the theme editor's font list, and slides that name it are drawn in it
    {
        auto chk = [&](bool ok, const QString &what, const QString &got) { check(ok, what + (ok ? QString() : " -> " + got)); };
        const QString fam = "Pillar Test Font";
        const QString file = QDir(Fonts::pillarFolder()).filePath("PillarTestFont.ttf");
        QFile::remove(file);
        chk(!Fonts::isAvailable(fam), "the test font isn't there to begin with", QString());
        Json theme = Themes::normTheme(pj::at(w->S(), "theme"));
        pj::setPath(theme, "text.font", ss(fam));
        Json payload = Themes::sampleFor(ss("lyrics"));
        payload["idx"] = 0;
        payload["theme"] = theme;
        Json rs = w->previewSettings();
        rs["transition"] = 0;
        const QImage before = SlideRenderer::renderImage(QSize(640, 360), payload, rs);

        const Json savedTheme = pj::at(w->S(), "theme");
        w->S()["theme"] = theme;   // the default theme names the font, which isn't installed yet
        QStringList got;
        bool gotFirst = true;
        auto conn = QObject::connect(&FontLibrary::instance(), &FontLibrary::fontsAdded, w, [&](const QStringList &l, bool first) {
            got += l;
            gotFirst = first;
        });
        bool warnBefore = false, warnAfter = true, listed = false, inListBefore = true;
        QString warnText;
        QTimer::singleShot(1200, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m) return;
            auto *combo = m->findChild<QFontComboBox *>("fontCombo");
            auto *warn = m->findChild<QLabel *>("fontMissing");
            if (combo) inListBefore = combo->findText(fam) >= 0;
            if (warn) { warnBefore = warn->isVisible(); warnText = warn->text(); }
            m->grab().save(QDir(dir).filePath("38-font-missing.png"));
            // the font arrives while the editor is open: the folder watcher finds it by itself
            QFile f(file);
            if (f.open(QIODevice::WriteOnly)) f.write(QByteArray::fromBase64(kSelfTestFontBase64));
            f.close();
            for (int i = 0; i < 100 && !got.contains(fam); ++i) wait(100);
            wait(300);
            if (combo) listed = combo->findText(fam) >= 0 && combo->currentText() == fam;
            if (warn) warnAfter = warn->isVisible();
            m->grab().save(QDir(dir).filePath("39-font-found.png"));
            m->close();
        });
        w->openThemeEditor("default", QString(), Json(), true);
        QObject::disconnect(conn);
        const QString kept = pj::toQString(pj::path(pj::at(w->S(), "theme"), "text.font"));
        chk(kept == fam, "the theme keeps its font while the font list is rebuilt", kept);
        chk(!inListBefore && warnBefore && warnText.contains(fam), "the theme editor says when the theme's font isn't installed", warnText);
        chk(got.contains(fam) && !gotFirst, "a font put in a font folder while Pillar runs is found by itself", got.join(", "));
        chk(Fonts::isAvailable(fam) && QFontDatabase::families().contains(fam), "the found font can be drawn with", QString());
        chk(listed && !warnAfter, "the new font is in the theme editor's font list, and the warning goes", QString("listed %1 warning %2").arg(listed).arg(warnAfter));
        const QImage after = SlideRenderer::renderImage(QSize(640, 360), payload, rs);
        const double d = meanDiff(before, after);
        chk(d > 1.0, QString("a slide in the new font is drawn in it (difference %1 of 255)").arg(d, 0, 'f', 2), QString::number(d));
        after.save(QDir(dir).filePath("40-font-slide.png"));
        QStringList again = {"?"};
        bool done = false;
        FontLibrary::instance().rescan([&](const QStringList &l) { again = l; done = true; });
        for (int i = 0; i < 100 && !done; ++i) wait(100);
        chk(done && again.isEmpty(), "looking again finds nothing new", again.join(", "));
        QString err;
        const QStringList viaAdd = FontLibrary::instance().addFiles({file}, &err);
        chk(viaAdd == QStringList{fam} && err.isEmpty(), "Add a font file gives the font's family", viaAdd.join(", ") + " " + err);
        QString err2;
        chk(FontLibrary::instance().addFiles({QDir(dir).filePath("report.txt")}, &err2).isEmpty() && !err2.isEmpty(), "a file that isn't a font is refused", err2);
        w->S()["theme"] = savedTheme;
        w->pushSettings();
        QFile::remove(file);
    }

    // Advanced Edit (like ProPresenter's editor): a slide's own font and size, a change to every
    // slide, the words, and a picture slide's own stretch and colour settings; then sharing: export a
    // song (with its theme, media and font) and import it back as another Pillar user would
    {
        auto chk = [&](bool ok, const QString &what, const QString &got) { check(ok, what + (ok ? QString() : " -> " + got)); };
        const QString fam = "Pillar Test Font";
        const QString fontFile = QDir(Fonts::pillarFolder()).filePath("PillarTestFont.ttf");
        { QFile f(fontFile); if (f.open(QIODevice::WriteOnly)) f.write(QByteArray::fromBase64(kSelfTestFontBase64)); }
        FontLibrary::instance().addFiles({fontFile});
        // a picture to put on a presentation slide
        const QString pic = QDir(dir).filePath("ae-picture.png");
        {
            QImage img(640, 360, QImage::Format_RGB32);
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) img.setPixel(x, y, qRgb(40 + x / 4, 90 + y / 3, 200 - x / 5));
            img.save(pic);
        }
        const QString sid = qs(uid()), pid = qs(uid());
        pj::arr(w->st(), "songs").push_back({{"id", ss(sid)}, {"title", "Advanced Edit test"},
                                             {"lyrics", "[Verse 1]\nFirst slide words\n\n[Chorus]\nSecond slide words\n\n[Bridge]\nThird slide words"}});
        Json &libs = pj::arr(w->st(), "libraries");
        pj::arr(w->st(), "presentations").push_back({{"id", ss(pid)}, {"libId", libs.empty() ? Json("") : libs[0]["id"]}, {"title", "Advanced Edit pictures"},
                                                     {"text", ss("@media " + pic + "\n\nWelcome")}});
        w->openSong(sid);
        wait(200);
        auto songJ = [&]() -> Json & { return *w->findSong(sid); };
        auto textOf = [&](int i) { return pj::at(Themes::normTheme(w->themeForSlide(*w->curItem(), i)), "text"); };
        const double size0 = pj::num(textOf(0), "size");

        QString wordsAfter;
        double sizeOn1 = 0, sizeOn0 = 0;
        bool boldAll = false, fontOn1 = false, perSlideGone = false;
        QImage before1, after1;
        bool aeFits = false, aeOnScreen = false;
        QString aeSizes;
        QTimer::singleShot(900, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != "advancedEdit") return;
            auto *list = m->findChild<QListWidget *>("aeSlides");
            auto *sizeBox = m->findChild<QSpinBox *>("aeSize");
            auto *font = m->findChild<QFontComboBox *>("aeFont");
            auto *words = m->findChild<QPlainTextEdit *>("aeWords");
            auto *all = m->findChild<QRadioButton *>("aeScopeAll");
            auto *one = m->findChild<QRadioButton *>("aeScopeSlide");
            auto *bold = m->findChild<QPushButton *>("ae_bold");
            auto *preview = m->findChild<QLabel *>("aePreview");
            if (!list || !sizeBox || !font || !words || !all || !one || !bold || !preview) return;
            before1 = preview->pixmap().toImage();
            {   // with display scaling the slide picture fits its box, and the window fits the screen
                const QSizeF ps = preview->pixmap().deviceIndependentSize();
                const QRect scr = m->screen() ? m->screen()->availableGeometry() : QRect();
                aeFits = ps.width() <= preview->width() + 1 && ps.height() <= preview->height() + 1 && ps.width() > preview->width() * 0.6;
                aeOnScreen = scr.isNull() || scr.contains(m->frameGeometry().adjusted(2, 2, -2, -2));
                aeSizes = QString("picture %1×%2 in %3×%4, window %5 on screen %6 (scale %7)")
                              .arg(ps.width()).arg(ps.height()).arg(preview->width()).arg(preview->height())
                              .arg(QString("%1,%2 %3×%4").arg(m->frameGeometry().x()).arg(m->frameGeometry().y()).arg(m->frameGeometry().width()).arg(m->frameGeometry().height()))
                              .arg(QString("%1×%2").arg(scr.width()).arg(scr.height())).arg(m->devicePixelRatioF());
            }
            // slide 2 only: font and size
            sizeBox->setValue(60);
            emit font->textActivated(fam);
            wait(300);
            sizeOn1 = pj::num(textOf(1), "size");
            sizeOn0 = pj::num(textOf(0), "size");
            fontOn1 = pj::str(textOf(1), "font") == fam && pj::str(textOf(0), "font") != fam;
            after1 = preview->pixmap().toImage();
            m->grab().save(QDir(dir).filePath("41-advanced-edit-text.png"));
            // every slide: bold
            all->setChecked(true);
            bold->click();
            wait(200);
            boldAll = pj::boolean(textOf(0), "bold") && pj::boolean(textOf(2), "bold");
            // every slide: a size, which wins over slide 2's own
            sizeBox->setValue(80);
            wait(200);
            perSlideGone = pj::num(textOf(1), "size") == 80 && pj::num(textOf(0), "size") == 80;
            one->setChecked(true);
            // the words of slide 2
            words->setFocus();
            words->setPlainText("Second slide, new words");
            wait(1200);
            wordsAfter = pj::str(songJ(), "lyrics");
            m->close();
        });
        w->openAdvancedEdit(1);
        chk(sizeOn1 == 60 && sizeOn0 == size0 && fontOn1, "Advanced Edit: one slide's font and size", QString("%1 %2 %3").arg(sizeOn1).arg(sizeOn0).arg(fontOn1));
        report << "INFO  Advanced Edit: " << aeSizes << "\n";
        chk(aeFits, "Advanced Edit's slide picture fits its box (display scaling)", aeSizes);
        chk(aeOnScreen, "Advanced Edit fits on the screen", aeSizes);
        chk(meanDiff(before1, after1) > 1.0, "the editor's picture of the slide changes with it", QString::number(meanDiff(before1, after1)));
        chk(boldAll, "a change to all slides applies to every slide", QString::fromStdString(pj::at(songJ(), "textStyle").dump()));
        chk(perSlideGone, "a change to all slides wins over one slide's own", QString::fromStdString(songJ().dump()).left(300));
        chk(wordsAfter.contains("Second slide, new words") && wordsAfter.contains("First slide words"), "the words typed in Advanced Edit are saved in the song", wordsAfter);
        // the live screen follows: slide 2 drawn in the song's style
        w->goLive(1);
        wait(300);
        chk(pj::num(pj::at(pj::at(w->lastPayload_, "theme"), "text"), "size") == 80, "the live slide has the edited size", QString::fromStdString(pj::at(w->lastPayload_, "theme").dump()).left(200));

        // a picture slide: stretched and more saturated on this slide only
        w->openPres(pid);
        wait(200);
        auto thumbOf = [&](int i) {
            const Slide &sl = w->slides_[i];
            Json payload = sl.hasMedia() && sl.text.isEmpty() ? Json{{"text", ""}} : sl.renderPayload(i);
            payload["theme"] = w->themeForSlide(*w->curItem(), i);
            return SlideRenderer::renderImage(QSize(320, 180), payload, w->previewSettings(), QImage(), SlideRenderer::loadImage(pj::str(sl.media, "path")), sl.media);
        };
        QString fitAfter;
        double satAfter = 0;
        bool videoTabHidden = false;
        QImage thumbBefore = thumbOf(0), thumbAfter;
        QTimer::singleShot(900, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != "advancedEdit") return;
            auto *tabs = m->findChild<QTabWidget *>("aeTabs");
            auto *fit = m->findChild<QComboBox *>("mp_fit");
            auto *sat = m->findChild<QDoubleSpinBox *>("mpn_saturate");
            auto *mute = m->findChild<QCheckBox *>("mp_mute");
            if (!tabs || !fit || !sat) return;
            tabs->setCurrentIndex(1);
            fit->setCurrentIndex(fit->findData("fill"));
            emit fit->activated(fit->currentIndex());
            sat->setValue(250);
            wait(400);
            const Json a = w->slideAction(*w->curItem(), 0);
            fitAfter = pj::str(pj::at(a, "mediaProps"), "fit");
            satAfter = pj::num(pj::at(a, "mediaProps"), "saturate");
            videoTabHidden = mute && !mute->isVisibleTo(m);
            m->grab().save(QDir(dir).filePath("42-advanced-edit-media.png"));
            m->close();
        });
        w->openAdvancedEdit(0);
        wait(200);
        thumbAfter = thumbOf(0);
        chk(fitAfter == "fill" && satAfter == 250, "Advanced Edit: a picture slide's own stretch and saturation", fitAfter + " " + QString::number(satAfter));
        chk(pj::str(pj::at(w->slides_[0].media, "props"), "fit") == "fill", "the slide shows the picture with its own settings", QString::fromStdString(w->slides_[0].media.dump()).left(200));
        chk(meanDiff(thumbBefore, thumbAfter) > 2.0, "the slide's thumbnail changes", QString::number(meanDiff(thumbBefore, thumbAfter)));
        chk(videoTabHidden, "a picture has no video and audio settings to change", QString());

        // ---- text boxes over a slide (a prayer list), moved with the mouse; one slide's own look ----
        {
            const QString prid = qs(uid());
            pj::arr(w->st(), "presentations").push_back({{"id", ss(prid)}, {"libId", libs.empty() ? Json("") : libs[0]["id"]}, {"title", "Advanced Edit prayer list"},
                                                         {"text", "Prayer list\n\nSecond slide\n\nThird slide"}});
            w->openPres(prid);
            wait(200);
            // a slide's text boxes: added on it (its own objects), or from before slides had their own objects
            auto boxesAt = [&](int i) {
                Json out = Json::array();
                const Json a = w->slideAction(*w->curItem(), i);
                for (const auto &b : pj::at(a, "boxes")) out.push_back(b);
                for (const auto &o : pj::at(pj::at(a, "theme"), "objects"))
                    if (pj::boolean(o, "own") && pj::str(o, "type") == "text") out.push_back(o);
                return out;
            };
            QString typed;
            double xBefore = -1, xAfter = -1;
            bool editorBoxShown = false;
            bool inlineShown = false, inlineClosed = false, wordsInline = false, newBoxTopLeft = false, listSet = false;
            double listDiff = 0;
            QString inlineTyped, wordsTyped;
            QImage aeBefore, aeAfter;
            QTimer::singleShot(1200, qApp, [&] {
                QWidget *m = QApplication::activeModalWidget();
                if (!m || m->objectName() != "advancedEdit") return;
                auto *text = m->findChild<QPlainTextEdit *>("aeBoxText");
                auto *preview = m->findChild<QLabel *>("aePreview");
                auto *boxes = m->findChild<QListWidget *>("aeBoxes");
                if (!text || !preview || !boxes) return;
                aeBefore = preview->pixmap().toImage();
                text->setFocus();
                text->setPlainText("Jim Smith\nMary Jones");
                wait(900);
                typed = boxesAt(0).size() == 1 ? pj::str(boxesAt(0)[0], "content") : QString();
                aeAfter = preview->pixmap().toImage();
                editorBoxShown = boxes->count() >= 2 && boxes->item(0)->text().contains("Jim Smith");   // on top of the slide's other objects
                // drag the box 20% of the slide to the right
                const Json bx = pj::at(boxesAt(0)[0], "box");
                xBefore = pj::num(bx, "x");
                const QSizeF ps = preview->pixmap().deviceIndependentSize();
                const QRectF sr(QPointF((preview->width() - ps.width()) / 2.0, (preview->height() - ps.height()) / 2.0), ps);
                const QPointF c(sr.left() + (pj::num(bx, "x") + pj::num(bx, "w") / 2) * sr.width() / 100.0,
                                sr.top() + (pj::num(bx, "y") + pj::num(bx, "h") / 2) * sr.height() / 100.0);
                const QPointF to = c + QPointF(sr.width() * 0.2, 0);
                auto send = [&](QEvent::Type ty, QPointF at, Qt::MouseButtons bs) {
                    QMouseEvent ev(ty, at, preview->mapToGlobal(at), Qt::LeftButton, bs, Qt::NoModifier);
                    QApplication::sendEvent(preview, &ev);
                };
                send(QEvent::MouseButtonPress, c, Qt::LeftButton);
                send(QEvent::MouseMove, (c + to) / 2, Qt::LeftButton);
                send(QEvent::MouseMove, to, Qt::LeftButton);
                send(QEvent::MouseButtonRelease, to, Qt::NoButton);
                wait(300);
                xAfter = pj::num(pj::at(boxesAt(0)[0], "box"), "x");
                m->grab().save(QDir(dir).filePath("45-text-boxes.png"));
                // typing on the slide itself: double-click the box, then the slide's words
                auto dbl = [&](QPointF at) {
                    QMouseEvent ev(QEvent::MouseButtonDblClick, at, preview->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(preview, &ev);
                };
                auto esc = [&](QWidget *wgt) {
                    QKeyEvent k(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                    QApplication::sendEvent(wgt, &k);
                };
                dbl(to);
                wait(200);
                auto *inl = m->findChild<QTextEdit *>("aeInline");
                inlineShown = inl && inl->isVisible() && inl->toPlainText() == "Jim Smith\nMary Jones";
                if (inl) {
                    inl->moveCursor(QTextCursor::End);
                    inl->insertPlainText("\nAnn Lee");
                }
                wait(900);
                inlineTyped = pj::str(boxesAt(0)[0], "content");
                m->grab().save(QDir(dir).filePath("45b-typing-on-slide.png"));
                if (inl) esc(inl);
                wait(200);
                inlineClosed = inl && !inl->isVisible();
                dbl(QPointF(sr.left() + sr.width() * 0.12, sr.top() + sr.height() * 0.12));
                wait(200);
                const QString origWords = inl ? inl->toPlainText() : QString();
                wordsInline = inl && inl->isVisible();
                if (inl) inl->setPlainText("Welcome everyone");
                wait(1200);
                wordsTyped = w->slides_.empty() ? QString() : w->slides_[0].text;
                if (inl) {
                    inl->setPlainText(origWords);
                    wait(1000);
                    esc(inl);
                }
                // align and list settings of the box
                newBoxTopLeft = pj::str(pj::at(boxesAt(0)[0], "text"), "valign") == "top" && pj::str(pj::at(boxesAt(0)[0], "text"), "align") == "left";
                if (boxes) boxes->setCurrentRow(0);
                wait(100);
                auto pick = [&](const char *name, const QString &val) {
                    auto *cb = m->findChild<QComboBox *>(name);
                    if (!cb || cb->findData(val) < 0) return;
                    cb->setCurrentIndex(cb->findData(val));
                    emit cb->activated(cb->currentIndex());
                };
                const QImage noList = preview->pixmap().toImage();
                pick("aeBoxVAlign", "middle");
                pick("aeBoxList", "number");
                wait(300);
                const Json tx = pj::at(boxesAt(0)[0], "text");
                listSet = pj::str(tx, "list") == "number" && pj::str(tx, "valign") == "middle";
                listDiff = meanDiff(noList, preview->pixmap().toImage());
                m->grab().save(QDir(dir).filePath("45c-numbered-list.png"));
                m->close();
            });
            w->openAdvancedEdit(0, true);
            wait(200);
            chk(typed == "Jim Smith\nMary Jones" && editorBoxShown, "Advanced Edit: a text box typed into is kept with the slide", typed);
            chk(meanDiff(aeBefore, aeAfter) > 0.3, "the editor's picture shows the typed names", QString::number(meanDiff(aeBefore, aeAfter)));
            chk(xAfter > xBefore + 15 && xAfter < xBefore + 25, "a text box can be dragged to a new place", QString("%1 -> %2").arg(xBefore).arg(xAfter));
            chk(inlineShown, "double-clicking a text box opens it for typing on the slide", QString());
            chk(inlineTyped == "Jim Smith\nMary Jones\nAnn Lee" && inlineClosed, "typed on the slide, the box keeps it; Esc finishes", inlineTyped);
            chk(wordsInline && wordsTyped == "Welcome everyone", "double-clicking the slide types its own words on it", wordsTyped);
            chk(newBoxTopLeft, "a new text box starts at the top left, like a list", QString());
            chk(listSet && listDiff > 0.05, "a box's text can be put in the middle and numbered", QString::number(listDiff));
            chk(SlideRenderer::listed("Jim\n\nMary", "number") == "1.  Jim\n\n2.  Mary" &&
                    SlideRenderer::listed("Jim", "bullet") == QString::fromUtf8("\u2022  Jim") && SlideRenderer::listed("Jim", "") == "Jim",
                "list markers: numbers skip blank lines, bullets, or none", SlideRenderer::listed("Jim\n\nMary", "number"));
            chk(boxesAt(1).empty() && boxesAt(0).size() == 1 && w->slides_[0].canvas && !w->slides_[1].canvas && pj::at(w->slideAction(*w->curItem(), 0), "boxes").is_null(),
                "the text box is on that slide only, one of the slide's own objects", QString());
            // a picture on the slide takes the place of the theme's black background (text boxes or words over it)
            {
                QImage red(320, 180, QImage::Format_RGB32);
                red.fill(QColor(220, 30, 30));
                const QString redPath = QDir(dir).filePath("red-picture.png");
                red.save(redPath);
                const Json media = {{"path", ss(redPath)}, {"type", "image"}, {"name", "red"}};
                const Json theme = {{"objects", Json::array({Json{{"id", "bg1"}, {"type", "shape"}, {"name", "Background"},
                                                                 {"box", {{"x", 0}, {"y", 0}, {"w", 100}, {"h", 100}, {"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 1}}}}}},
                                                            Json{{"id", "main"}}})},
                                    {"box", {{"fill", {{"on", true}, {"color", "#ffffff"}, {"alpha", 1}}}}}};
                Slide ms;
                ms.media = media;
                ms.boxes = Json::array({Json{{"id", "b1"}, {"type", "text"}, {"content", "Jim"}, {"box", {{"x", 10}, {"y", 10}, {"w", 30}, {"h", 20}}},
                                            {"text", {{"size", 60}, {"color", "#ffffff"}}}}});
                Json bp = ms.renderPayload(0);
                bp["theme"] = theme;
                const QImage frame = SlideRenderer::loadImage(redPath);
                const QImage withBoxes = SlideRenderer::renderImage(QSize(640, 360), bp, w->previewSettings(), QImage(), frame, media);
                withBoxes.save(QDir(dir).filePath("47-picture-with-text-box.png"));
                const QColor c1 = withBoxes.pixelColor(600, 330);
                chk(pj::boolean(bp, "boxesOnly") && c1.red() > 180 && c1.green() < 80,
                    "a picture slide with a text box still shows the picture (not the theme's black)", c1.name());
                Json wp = {{"text", "Welcome"}, {"theme", theme}};
                const QImage withWords = SlideRenderer::renderImage(QSize(640, 360), wp, w->previewSettings(), QImage(), frame, media);
                const QColor c2 = withWords.pixelColor(8, 8);
                chk(c2.red() > 180 && c2.green() < 80, "words over a picture: the picture takes the place of the theme's background", c2.name());
            }
            // Settings ▸ type and format on the slide: no side text box, a format bar over the slide
            {
                w->S()["editOnSlide"] = true;
                bool opened = false, sideHidden = false, barShown = false, stillTyping = false;
                Json made;
                QTimer::singleShot(1200, qApp, [&] {
                    QWidget *m = QApplication::activeModalWidget();
                    if (!m || m->objectName() != "advancedEdit") return;
                    auto *inl = m->findChild<QTextEdit *>("aeInline");
                    auto *bar = m->findChild<QFrame *>("aeFormatBar");
                    auto *side = m->findChild<QPlainTextEdit *>("aeBoxText");
                    opened = inl && inl->isVisible() && inl->hasFocus();
                    sideHidden = side && side->isHidden();
                    barShown = bar && bar->isVisible();
                    if (inl) inl->insertPlainText("Jim\nMary");
                    wait(300);
                    for (const char *b : {"aeFbList_number", "aeFbAlign_center", "aeFbVAlign_middle"})
                        if (auto *tb = m->findChild<QToolButton *>(b)) tb->click();
                    wait(400);
                    stillTyping = inl && inl->isVisible() && inl->hasFocus();
                    if (!boxesAt(0).empty()) made = boxesAt(0)[boxesAt(0).size() - 1];
                    m->grab().save(QDir(dir).filePath("45d-format-bar.png"));
                    if (auto *del = m->findChild<QPushButton *>("aeDelBox")) del->click();
                    wait(200);
                    m->close();
                });
                w->openAdvancedEdit(0, true);
                wait(200);
                w->S()["editOnSlide"] = false;
                const Json tx = pj::at(made, "text");
                chk(opened && sideHidden && barShown, "with Type and format on the slide, a new box opens for typing there, with a format bar and no side box",
                    QString("%1 %2 %3").arg(opened).arg(sideHidden).arg(barShown));
                chk(pj::str(made, "content") == "Jim\nMary" && pj::str(tx, "list") == "number" && pj::str(tx, "align") == "center" &&
                        pj::str(tx, "valign") == "middle" && stillTyping,
                    "the format bar numbers and centres the box while the typing carries on", QString::fromStdString(made.dump()).left(240));
                chk(boxesAt(0).size() == 1, "(the extra box is deleted again)", QString::number(boxesAt(0).size()));
            }
            // live: the box is drawn over the slide
            w->goLive(0);
            wait(300);
            const Json lp = w->lastPayload_;
            auto ownIn = [](const Json &th) {
                int n = 0;
                for (const auto &o : pj::at(th, "objects")) if (pj::boolean(o, "own")) ++n;
                return n;
            };
            chk(ownIn(pj::at(lp, "theme")) == 1, "the live slide carries its text box", QString::fromStdString(lp.dump()).left(200));
            Json noBox = lp;
            {
                Json keep = Json::array();
                for (const auto &o : pj::at(noBox["theme"], "objects")) if (!pj::boolean(o, "own")) keep.push_back(o);
                noBox["theme"]["objects"] = keep;
            }
            const QImage withImg = SlideRenderer::renderImage(QSize(640, 360), lp, w->previewSettings());
            const QImage withoutImg = SlideRenderer::renderImage(QSize(640, 360), noBox, w->previewSettings());
            chk(meanDiff(withImg, withoutImg) > 0.3, "the text box is drawn on the slide", QString::number(meanDiff(withImg, withoutImg)));
            withImg.save(QDir(dir).filePath("46-text-box-slide.png"));
            // right-click → Add text box…
            int onSlide2 = -1;
            QTimer::singleShot(1200, qApp, [&] {
                QWidget *m = QApplication::activeModalWidget();
                if (!m || m->objectName() != "advancedEdit") return;
                onSlide2 = int(boxesAt(1).size());
                m->close();
            });
            w->slideCtxAction("addbox", 1);
            wait(200);
            chk(onSlide2 == 1, "right-click Add text box… adds one to that slide", QString::number(onSlide2));
            // the boxes move with their slides: Duplicate copies, slides after shift down
            w->slideCtxAction("dup", 0);
            wait(200);
            chk(w->slides_.size() == 4 && boxesAt(0).size() == 1 && boxesAt(1).size() == 1 && boxesAt(2).size() == 1 && boxesAt(3).empty(),
                "Duplicate slide keeps the text boxes with their slides",
                QString::fromStdString(pj::at(*w->themeSource(*w->curItem()), "slideActions").dump()).left(300));
            // ---- ProPresenter-style editing: every slide its own canvas of objects ----
            {
                const int before = int(w->slides_.size());
                bool made = false, alphaSet = false, newSlide = false, lineMade = false;
                QTimer::singleShot(1200, qApp, [&] {
                    QWidget *m = QApplication::activeModalWidget();
                    if (!m || m->objectName() != "advancedEdit") return;
                    auto *ell = m->findChild<QAction *>("aeAddEllipse");
                    if (!ell) return;
                    ell->trigger();
                    wait(300);
                    const Json cv = pj::at(w->slideAction(*w->curItem(), 3), "theme");
                    int at = -1;
                    for (int k = 0; k < int(pj::at(cv, "objects").size()); ++k)
                        if (pj::str(cv["objects"][k], "shape") == "ellipse" && pj::boolean(cv["objects"][k], "own")) at = k;
                    made = pj::boolean(cv, "canvas") && at >= 0;
                    if (auto *alpha = m->findChild<QDoubleSpinBox *>("aeShpFillAlpha")) alpha->setValue(50);
                    wait(300);
                    const Json cv2 = pj::at(w->slideAction(*w->curItem(), 3), "theme");
                    if (at >= 0) alphaSet = std::abs(pj::num(pj::path(cv2["objects"][at], "box.fill"), "alpha") - 0.5) < 0.01;
                    if (auto *ln = m->findChild<QAction *>("aeAddLine")) ln->trigger();
                    wait(300);
                    const Json a3 = w->slideAction(*w->curItem(), 3);
                    for (const auto &o : pj::at(pj::at(a3, "theme"), "objects"))
                        if (pj::str(o, "shape") == "line") lineMade = true;
                    m->grab().save(QDir(dir).filePath("48-edit-view-shapes.png"));
                    if (auto *b = m->findChild<QPushButton *>("aeNewSlide")) b->click();
                    wait(400);
                    newSlide = int(w->slides_.size()) == before + 1 && w->slides_[4].text.isEmpty();
                    m->close();
                });
                w->openAdvancedEdit(3);
                wait(200);
                chk(made, "Edit: adding a shape makes the slide's own canvas, with the ellipse on it", QString());
                chk(alphaSet, "the Shape tab sets the picked object's fill", QString());
                chk(lineMade, "a line can be added", QString());
                chk(newSlide, "Edit: + Slide adds an empty slide after this one", QString::number(w->slides_.size()));
                // live, the ellipse is drawn as an ellipse (its box's corner stays clear)
                w->goLive(3);
                wait(300);
                const QImage li = SlideRenderer::renderImage(QSize(640, 360), w->lastPayload_, w->previewSettings());
                li.save(QDir(dir).filePath("48b-ellipse-live.png"));
                const QColor in = li.pixelColor(320, 90), corner = li.pixelColor(int(640 * 0.36), int(360 * 0.21));
                chk(in.blue() > 60 && in.blue() > in.red() + 30 && corner.blue() < in.blue() - 30, "an ellipse is drawn round, at half opacity",
                    in.name() + " " + corner.name());
                // a line across its box
                {
                    const Json lp2 = {{"text", " "}, {"noMain", true},
                                      {"theme", {{"objects", Json::array({Json{{"id", "main"}}, Json{{"id", "l1"}, {"type", "shape"}, {"shape", "line"},
                                                                         {"box", {{"x", 10}, {"y", 45}, {"w", 80}, {"h", 10}, {"stroke", {{"on", true}, {"color", "#ffffff"}, {"width", 20}}}}}}})}}}};
                    const QImage l = SlideRenderer::renderImage(QSize(640, 360), lp2, w->previewSettings());
                    const QColor on = l.pixelColor(320, 180), off = l.pixelColor(320, 165);
                    chk(on.red() > 200 && off.red() < 100, "a line is drawn across the middle of its box", on.name() + " " + off.name());
                }
                // a template put on the slide keeps the objects added on it
                QString ref;
                for (const auto &th : pj::at(w->st(), "themes"))
                    for (const auto &l : pj::at(th, "slides")) if (ref.isEmpty()) ref = pj::str(th, "id") + "/" + pj::str(l, "id");
                if (!ref.isEmpty()) {
                    w->useLayout(ref, 3);
                    const Json cv = pj::at(w->slideAction(*w->curItem(), 3), "theme");
                    int own = 0;
                    for (const auto &o : pj::at(cv, "objects")) if (pj::boolean(o, "own")) ++own;
                    Json lt = Themes::normTheme(pj::at(*w->findLayout(ref), "theme"));
                    chk(pj::boolean(cv, "canvas") && own == 2 && pj::at(cv, "text") == pj::at(lt, "text"),
                        "a new template on a slide gives it the template's look and keeps its own shapes", QString::number(own));
                }
                // a slide with its own objects and no words still shows them (over its picture, too)
                Slide cs;
                cs.canvas = true;
                const Json cp = cs.renderPayload(0);
                chk(pj::boolean(cp, "noMain") && pj::str(cp, "text") == " ", "a slide of only objects is still drawn, without an empty words box", QString());
            }
            {
                Json o = {{"slideActions", {{"0", {{"a", 0}}}, {"1", {{"a", 1}}}, {"2", {{"a", 2}}}}}};
                ControlWindow::shiftSlideActions(o, 1, -1);
                chk(pj::num(o["slideActions"]["1"], "a") == 2 && o["slideActions"].size() == 2, "deleting a slide takes its settings with it", QString::fromStdString(o.dump()));
            }
            // Shape, box & objects… from Advanced Edit: this slide only
            const double other0 = pj::num(pj::at(Themes::normTheme(w->themeForSlide(*w->curItem(), 0)), "text"), "size");
            bool slideScope = false;
            QTimer::singleShot(900, qApp, [&] {
                auto *ed = qobject_cast<ThemeEditor *>(QApplication::activeModalWidget());
                if (!ed) return;
                for (auto *c : ed->findChildren<QComboBox *>())
                    if (c->currentText().contains("slide 3")) slideScope = true;
                ed->T()["text"]["size"] = 123;
                ed->changed(true);
                ed->grab().save(QDir(dir).filePath("47-one-slide-theme.png"));
                ed->close();
            });
            Json smp = w->slides_[2].renderPayload(2);
            w->openThemeEditor("slide", QString(), smp, false, 2);
            wait(200);
            const Json own = pj::at(w->slideAction(*w->curItem(), 2), "theme");
            chk(slideScope, "Shape, box & objects… opens on this slide only", QString());
            chk(pj::num(pj::at(own, "text"), "size") == 123, "a change there is kept with that slide", QString::fromStdString(own.dump()).left(200));
            chk(pj::num(pj::at(Themes::normTheme(w->themeForSlide(*w->curItem(), 2)), "text"), "size") == 123 &&
                    pj::num(pj::at(Themes::normTheme(w->themeForSlide(*w->curItem(), 0)), "text"), "size") == other0 &&
                    !pj::at(*w->findPres(prid), "theme").is_object(),
                "the other slides of the presentation are unchanged", QString::number(other0));
            w->clearAll();
        }

        // ---- the theme each kind of item starts with: songs, presentations & sermons, Bible verses ----
        {
            const Json savedFor = pj::at(w->S(), "themeFor"), savedRef = pj::at(w->S(), "bibleRef");
            w->S()["bibleRef"] = "theme";
            QStringList refs;
            for (const auto &th : pj::at(w->st(), "themes"))
                for (const auto &l : pj::at(th, "slides")) refs << pj::str(th, "id") + "/" + pj::str(l, "id");
            QStringList names;
            for (const QString &r : refs) names << pj::str(*w->findLayout(r), "name");
            QString bibleRef;   // one whose name no other layout has, to find it in the menu by name
            for (int i = refs.size() - 1; i >= 0 && bibleRef.isEmpty(); --i) if (names.count(names[i]) == 1) bibleRef = refs[i];
            const QString songRef = refs.value(1) == bibleRef ? refs.value(2) : refs.value(1);
            auto layoutTheme = [&](const QString &ref) { Json *l = w->findLayout(ref); return Themes::normTheme(l ? pj::at(*l, "theme") : Json()); };
            // Bible panel ▸ Theme: pick from its menu
            w->showBible(true);
            wait(200);
            auto *btn = w->findChild<QToolButton *>("bibleTheme");
            bool picked = false;
            if (btn && btn->menu()) {
                emit btn->menu()->aboutToShow();
                std::function<void(QMenu *)> walk = [&](QMenu *m) {
                    for (QAction *a : m->actions()) {
                        if (a->menu()) walk(a->menu());
                        else if (!picked && a->isCheckable() && a->text().contains(pj::str(*w->findLayout(bibleRef), "name"))) {
                            // the menu lists the layouts; pick the one named like bibleRef's (check it's the right one after)
                            a->trigger();
                            picked = pj::str(pj::at(w->S(), "themeFor"), "bible") == bibleRef;
                        }
                    }
                };
                walk(btn->menu());
            }
            if (!picked) w->setDefaultLayout("bible", bibleRef);
            chk(btn != nullptr && picked, "the Bible panel's Theme menu picks the theme Bible verses use", btn ? btn->text() : QString("no button"));
            chk(btn && btn->text().contains(pj::str(*w->findLayout(bibleRef), "name")), "the button shows the chosen theme", btn ? btn->text() : QString());
            w->openPassage(42, 3, 16, 16);
            wait(200);
            chk(Themes::normTheme(w->themeForSlide(*w->curItem(), 0)) == layoutTheme(bibleRef), "a Bible passage uses the Bible theme", w->layoutName(bibleRef));
            if (btn) btn->window()->grab().save(QDir(dir).filePath("48-bible-theme.png"));
            w->showBible(false);
            // songs one theme, presentations another
            w->setDefaultLayout("song", songRef);
            w->setDefaultLayout("pres", QString());
            const QString nsid = qs(uid()), npid = qs(uid());
            pj::arr(w->st(), "songs").push_back({{"id", ss(nsid)}, {"title", "Advanced Edit new song"}, {"lyrics", "[Verse 1]\nWords"}});
            pj::arr(w->st(), "presentations").push_back({{"id", ss(npid)}, {"libId", libs.empty() ? Json("") : libs[0]["id"]}, {"title", "Advanced Edit sermon"}, {"text", "Point one"}});
            w->openSong(nsid);
            wait(100);
            const bool songOk = Themes::normTheme(w->themeForSlide(*w->curItem(), 0)) == layoutTheme(songRef);
            w->openPres(npid);
            wait(100);
            const Json presTh = w->themeForSlide(*w->curItem(), 0);   // none of its own: the main theme
            const bool presOk = (!presTh.is_object() || Themes::normTheme(presTh) == Themes::normTheme(pj::at(w->S(), "theme"))) &&
                                Themes::normTheme(presTh.is_object() ? presTh : pj::at(w->S(), "theme")) != layoutTheme(songRef);
            chk(songOk && presOk, "a new song starts with the songs' theme, a presentation with its own default", QString("%1 %2").arg(songOk).arg(presOk));
            // Settings ▸ Default themes
            bool three = false;
            QTimer::singleShot(700, qApp, [&] {
                QWidget *m = QApplication::activeModalWidget();
                if (!m) return;
                three = m->findChild<QToolButton *>("defTheme_song") && m->findChild<QToolButton *>("defTheme_pres") && m->findChild<QToolButton *>("defTheme_bible");
                m->grab().save(QDir(dir).filePath("49-default-themes.png"));
                m->close();
            });
            w->openSettings();
            chk(three, "Settings has a default theme for songs, presentations & sermons and Bible verses", QString());
            w->S()["themeFor"] = savedFor;
            w->S()["bibleRef"] = savedRef;
            w->pushSettings();
            w->clearAll();
        }

        // ---- the audience and stage screens' on/off buttons under the live preview ----
        {
            auto *aud = w->findChild<QPushButton *>("audienceOnOff");
            auto *stg = w->findChild<QPushButton *>("stageOnOff");
            const bool aWas = w->outputOpen_, sWas = w->stageOpen_;
            bool flips = false, labels = false;
            if (aud && stg) {
                aud->click();
                wait(300);
                const bool a1 = w->outputOpen_ != aWas && aud->text().contains(w->outputOpen_ ? "On" : "Off");
                stg->click();
                wait(300);
                const bool s1 = w->stageOpen_ != sWas && stg->text().contains(w->stageOpen_ ? "On" : "Off");
                labels = a1 && s1;
                aud->click();
                stg->click();
                wait(300);
                flips = w->outputOpen_ == aWas && w->stageOpen_ == sWas;
            }
            chk(aud && stg && labels && flips, "the buttons under the live preview turn the audience and stage screens on and off",
                QString("%1 %2 %3 %4").arg(aud != nullptr).arg(stg != nullptr).arg(labels).arg(flips));
            chk(pj::boolean(w->S(), "audienceOn") == w->outputOpen_ && pj::boolean(w->S(), "stageOn") == w->stageOpen_,
                "whether the screens are on is remembered for next time", QString());
        }

        // ---- Get more Bibles…: the optional translations, added and removed from inside Pillar ----
        {
            const QString base = QUrl::fromLocalFile(BibleLibrary::optionalDir() + "/").toString();
            qputenv("PILLAR_BIBLES_URL", base.toUtf8());   // the files in the source tree, in place of GitHub
            const QString keep = w->bible_ ? w->bible_->id : QString("KJV");
            chk(w->bibleSelect_->findData("__more__") >= 0, "the translation list has Get more Bibles…", QString());
            w->openMoreBibles();
            QWidget *d = w->moreBiblesDlg_;
            QListWidget *list = d ? d->findChild<QListWidget *>("moreBiblesList") : nullptr;
            for (int i = 0; i < 50 && list && list->count() == 0; ++i) wait(100);
            chk(list && list->count() >= 20, "it lists the optional Bibles", QString::number(list ? list->count() : -1));
            auto item = [&](const QString &id) -> QListWidgetItem * {
                for (int i = 0; list && i < list->count(); ++i)
                    if (list->item(i)->data(Qt::UserRole).toString() == id) return list->item(i);
                return nullptr;
            };
            QPushButton *inst = d ? d->findChild<QPushButton *>("moreBiblesInstall") : nullptr;
            QLabel *status = d ? d->findChild<QLabel *>("moreBiblesStatus") : nullptr;
            bool installed = false;
            if (inst && item("ASV") && item("BKR") && item("LSV")) {
                for (const char *id : {"ASV", "BKR", "LSV"}) item(id)->setCheckState(Qt::Checked);
                inst->click();
                for (int i = 0; i < 100 && !QFileInfo::exists(BibleLibrary::importDir() + "/LSV.json"); ++i) wait(100);
                wait(300);
                installed = QFileInfo::exists(BibleLibrary::importDir() + "/ASV.json") && QFileInfo::exists(BibleLibrary::importDir() + "/BKR.json") &&
                            w->bibleSelect_->findData("ASV") >= 0 && w->bibleSelect_->findData("BKR") >= 0;
                if (d) d->grab().save(QDir(dir).filePath("50-more-bibles.png"));
            }
            chk(installed, "ticked Bibles are downloaded and join the translation list", status ? status->text() : QString());
            w->loadBible("BKR");
            BibleRef::Ref ref;
            chk(w->bible_ && w->bible_->id == "BKR" && BibleRef::parse("Jan 3:16", ref) && ref.book == 42,
                "a Czech Bible's own book names can be typed (Jan 3:16)", w->bible_ ? w->bible_->id : QString());
            w->loadBible("LSV");
            chk(w->bibleCredit_ && !w->bibleCredit_->isHidden() && w->bibleCredit_->text().contains("Literal Standard Version"),
                "an openly licensed Bible shows its credit", w->bibleCredit_ ? w->bibleCredit_->text() : QString());
            w->loadBible("ASV");
            chk(w->bible_ && w->bible_->id == "ASV" && w->bibleCredit_->isHidden(), "a public-domain Bible needs no credit", QString());
            // untick to remove
            bool removed = false;
            if (inst && item("ASV")) {
                for (const char *id : {"ASV", "BKR", "LSV"}) if (item(id)) item(id)->setCheckState(Qt::Unchecked);
                inst->click();
                wait(400);
                removed = !QFileInfo::exists(BibleLibrary::importDir() + "/ASV.json") && w->bibleSelect_->findData("ASV") < 0 && w->bible_ && w->bible_->id == "KJV";
            }
            chk(removed, "unticking one removes it (and the panel goes back to the KJV)", w->bible_ ? w->bible_->id : QString());
            if (d) d->close();
            for (const char *id : {"ASV", "BKR", "LSV"}) QFile::remove(BibleLibrary::importDir() + "/" + id + ".json");
            qunsetenv("PILLAR_BIBLES_URL");
            w->fillBibleSelect();
            w->loadBible(keep);
        }

        // ---- Updates: a newer release on GitHub (a file here in its place), skipped, then downloaded and checked ----
        {
            QDir(dir).mkpath("update");
            const QString setup = QDir(dir).filePath("update/Pillar-Setup-9.9.0.exe");
            QByteArray payload(300000, 'P');
            { QFile f(setup); f.open(QIODevice::WriteOnly); f.write(payload); }
            const QString sha = QString::fromLatin1(QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
            auto writeRel = [&](const QString &tag, const QString &digest) {
                Json rel = {{"tag_name", ss(tag)}, {"html_url", "https://example.invalid/release"},
                            {"body", "## What's new in 9.9\n- **Something new** for the test\n\n## What's new in 1.3\n- the old notes\n"},
                            {"assets", Json::array({Json{{"name", "Pillar-Setup-9.9.0.exe"}, {"digest", ss(digest)},
                                                         {"browser_download_url", ss(QUrl::fromLocalFile(setup).toString())}}})}};
                QFile f(QDir(dir).filePath("update/latest.json"));
                f.open(QIODevice::WriteOnly | QIODevice::Truncate);
                f.write(QByteArray::fromStdString(rel.dump()));
            };
            writeRel("v9.9.0", "sha256:" + sha);
            qputenv("PILLAR_UPDATE_URL", QUrl::fromLocalFile(QDir(dir).filePath("update/latest.json")).toString().toUtf8());
            w->S()["updates"] = Json::object();
            auto upd = [&]() -> QDialog * { return w->updateDlg_ && w->updateDlg_->isVisible() ? w->updateDlg_.data() : nullptr; };
            auto checkNow = [&](bool manual) {
                w->checkForUpdates(manual);
                for (int i = 0; i < 50 && w->updateChecking_; ++i) wait(100);
                wait(200);
            };
            checkNow(false);
            QDialog *d = upd();
            QTextBrowser *notes = d ? d->findChild<QTextBrowser *>("updateNotes") : nullptr;
            chk(d && notes && notes->toPlainText().contains("Something new") && !notes->toPlainText().contains("old notes"),
                "a newer release opens the update window with its notes", notes ? notes->toPlainText().left(80) : QString());
            if (d) d->grab().save(QDir(dir).filePath("51-update.png"));
            QPushButton *skip = d ? d->findChild<QPushButton *>("updateSkip") : nullptr;
            if (skip) skip->click();
            wait(300);
            chk(!upd() && w->updateBtn_ && !w->updateBtn_->isHidden() && w->updateBtn_->text().contains("9.9.0") &&
                    pj::str(pj::at(w->S(), "updates"), "skipped") == "9.9.0",
                "Skip for now closes it and puts an Update button at the top", w->updateBtn_ ? w->updateBtn_->text() : QString());
            shot("52-update-button");
            checkNow(false);
            chk(!upd() && !w->updateBtn_->isHidden(), "a skipped version doesn't ask again by itself; the button stays", QString());
            // as if Pillar were opened again, before it has reached the internet
            w->update_ = Json();
            w->paintUpdateButton();
            w->restorePendingUpdate();
            chk(!upd() && !w->updateBtn_->isHidden() && w->updateBtn_->text().contains("9.9.0"),
                "after a restart the skipped update's button is there straight away", w->updateBtn_->text());
            w->updateBtn_->click();
            wait(200);
            d = upd();
            chk(d != nullptr, "the Update button opens the update window", QString());
            QPushButton *go = d ? d->findChild<QPushButton *>("updateInstall") : nullptr;
            if (go) go->click();
            for (int i = 0; i < 50 && d && upd() && d->property("installer").toString().isEmpty(); ++i) wait(100);
            const QString got = (upd() && d) ? d->property("installer").toString() : QString();
            QFile gf(got);
            chk(!got.isEmpty() && gf.open(QIODevice::ReadOnly) && gf.readAll() == payload,
                "Download and install gets the installer and checks it", d ? d->findChild<QLabel *>("updateStatus")->text() : QString());
            gf.close();
            QFile::remove(got);
            if (upd()) upd()->close();
            wait(200);
            // a file that isn't the one GitHub lists is never run
            writeRel("v9.9.0", "sha256:" + QString(64, '0'));
            w->update_ = Json();
            w->S()["updates"] = Json::object();
            checkNow(false);
            d = upd();
            go = d ? d->findChild<QPushButton *>("updateInstall") : nullptr;
            if (go) go->click();
            QLabel *st = d ? d->findChild<QLabel *>("updateStatus") : nullptr;
            for (int i = 0; i < 50 && st && !st->text().contains("GitHub"); ++i) wait(100);
            chk(st && st->text().contains("GitHub") && d->property("installer").toString().isEmpty() && go->isEnabled(),
                "a download that doesn't match is refused", st ? st->text() : QString());
            if (upd()) upd()->close();
            wait(200);
            // up to date: the button goes away
            writeRel("v1.0.0", "sha256:" + sha);
            checkNow(false);
            chk(!upd() && w->updateBtn_->isHidden(), "when Pillar is up to date there's no Update button", QString());
            qunsetenv("PILLAR_UPDATE_URL");
            w->S()["updates"] = Json::object();
        }

        // ---- sharing ----
        pj::setPath(songJ(), "textStyle.font", ss(fam));   // the song uses the added font
        const QString packFile = QDir(dir).filePath("Advanced Edit test.pillarpack");
        QFile::remove(packFile);
        QTimer::singleShot(700, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != "exportPack") return;
            m->grab().save(QDir(dir).filePath("43-export.png"));
            if (auto *b = m->findChild<QPushButton *>("packSave")) b->click();
        });
        Pack::Selection sel;
        sel.songs << sid;
        sel.presentations << pid;
        w->exportPack(sel, packFile);
        const Pack::ReadResult rd = Pack::read(packFile, QDir(dir).filePath("pack-check"));
        chk(rd.ok && pj::at(rd.manifest, "songs").size() == 1 && pj::at(rd.manifest, "presentations").size() == 1 && rd.fonts.size() == 1,
            "Export makes a .pillarpack with the song, the presentation and the font", rd.error + " " + QString::fromStdString(rd.manifest.dump()).left(200));
        chk(pj::str(pj::at(rd.manifest, "presentations")[0], "text").contains("pack-check/media/"), "the presentation's picture is in the file", pj::str(pj::at(rd.manifest, "presentations")[0], "text"));

        const size_t songsBefore = pj::at(w->st(), "songs").size();
        QTimer::singleShot(700, qApp, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != "importPack") return;
            m->grab().save(QDir(dir).filePath("44-import.png"));
            if (auto *b = m->findChild<QPushButton *>("packImport")) b->click();
        });
        w->importPack(packFile);
        bool copyFound = false;
        QString copyFont;
        for (const auto &x : pj::at(w->st(), "songs"))
            if (pj::str(x, "title") == "Advanced Edit test (2)") { copyFound = true; copyFont = pj::str(pj::at(x, "textStyle"), "font"); }
        chk(w->lastImport_.songs == 1 && w->lastImport_.presentations == 1 && pj::at(w->st(), "songs").size() == songsBefore + 1 && copyFound && copyFont == fam,
            "Import adds the shared song and presentation alongside (Keep both)", QString("%1 %2 %3").arg(w->lastImport_.songs).arg(w->lastImport_.presentations).arg(copyFound));
        w->importPack(packFile, int(Pack::Clash::Skip));
        chk(w->lastImport_.skipped == 2 && pj::at(w->st(), "songs").size() == songsBefore + 1, "Import again with Skip leaves the library as it is", QString::number(w->lastImport_.skipped));
        pj::setPath(songJ(), "lyrics", "changed here");
        w->importPack(packFile, int(Pack::Clash::Replace));
        chk(w->lastImport_.replaced >= 1 && pj::str(songJ(), "lyrics").contains("Second slide, new words"), "Import with Replace updates the song in place", pj::str(songJ(), "lyrics"));

        // tidy up
        w->clearAll();
        for (const char *k : {"songs", "presentations"}) {
            Json &arr = pj::arr(w->st(), k);
            for (auto i = arr.begin(); i != arr.end();)
                if (pj::str(*i, "title").startsWith("Advanced Edit")) i = arr.erase(i);
                else ++i;
        }
        w->cur_ = ControlWindow::Cur();
        w->slides_.clear();
        w->renderSlides();
        w->renderItems();
        QFile::remove(fontFile);
    }

    // ProPresenter: a ProPresenter 7 song becomes a song (groups, arrangement, CCLI), and a bundle a
    // presentation whose picture is unpacked and shown (the files are tests/data/propresenter's)
    {
        const QString songFile = QDir(dir).filePath("Amazing Grace.pro"), bundleFile = QDir(dir).filePath("Welcome bundle.proBundle");
        auto put = [](const QString &path, const char *b64) {
            QFile f(path);
            if (f.open(QIODevice::WriteOnly)) f.write(QByteArray::fromBase64(b64));
        };
        put(songFile,
            "CgIIAhImCiQyQUU2QkUzMS0yMzRELTQ5MjUtOTEzMi0wMDhENTQ5NTg1MTEaDUFtYXppbmcgR3JhY2VSJgokMjU1OEUxN0MtNDI2Qy00NzBFLUE3RkEtM0FG"
            "RjZDRkUzNDA0WtABCiYKJDI1NThFMTdDLTQyNkMtNDcwRS1BN0ZBLTNBRkY2Q0ZFMzQwNBIGU3VuZGF5GiYKJEVBMTE1MTYyLTc0RUUtNDY2QS04QTAwLTA0"
            "RDY3QjQwMjY2RhomCiQ4REI4MDEzQy00MzZGLTQ2NDgtQTEzQy00MjNBODMzRTU2NjcaJgokOEJCMkEzRjQtNDVFMi00MkY4LThBMUItQjEyNUQwMUExOTNG"
            "GiYKJDhEQjgwMTNDLTQzNkYtNDY0OC1BMTNDLTQyM0E4MzNFNTY2N2KDAQoxCiYKJEVBMTE1MTYyLTc0RUUtNDY2QS04QTAwLTA0RDY3QjQwMjY2RhIHVmVy"
            "c2UgMRImCiRCQUY4OTgzOC1FNzhDLTRFMEMtOEYwMi0zRjhBNzYyRURBOTgSJgokOUIwOTRDMEQtMzY2Qy00MUE1LUIyQzAtNkE2QUM1OUY0RURBYloKMAom"
            "CiQ4REI4MDEzQy00MzZGLTQ2NDgtQTEzQy00MjNBODMzRTU2NjcSBkNob3J1cxImCiQ2RkFFRjVCQy0xOTU4LTQ5NEYtQUUzNy0zRTU2MTZEMjU4NzdiWwox"
            "CiYKJDhCQjJBM0Y0LTQ1RTItNDJGOC04QTFCLUIxMjVEMDFBMTkzRhIHVmVyc2UgMhImCiRFMzZCMjcyRC1DNzA3LTQ1NzYtQkVBMS1BN0UyN0MxRTY1QkZq"
            "9QUKJgokQkFGODk4MzgtRTc4Qy00RTBDLThGMDItM0Y4QTc2MkVEQTk4UsgFCiYKJEU4MEQ5MDI0LUJBRkMtNDY2QS1CNUZBLThBMDRBMTk1MDM3OTABSAu6"
            "AZgFEpUFCv0CCvoCCvcCCiYKJDE1MUNBNkM1LThGQUItNDk4Qi05RDdGLUEzMjQ1OTRDRUNEOBIGTHlyaWNzasQCKsECe1xydGYxXGFuc2lcYW5zaWNwZzEy"
            "NTJcY29jb2FydGYyODcwClxjb2NvYXRleHRzY2FsaW5nMFxjb2NvYXBsYXRmb3JtMHtcZm9udHRibFxmMFxmc3dpc3NcZmNoYXJzZXQwIEFyaWFsLUJsYWNr"
            "O30Ke1xjb2xvcnRibDtccmVkMjU1XGdyZWVuMjU1XGJsdWUyNTU7fQp7XCpcZXhwYW5kZWRjb2xvcnRibDs7fQpccGFyZFx0eDU2MFx0eDExMjBccGFyZGly"
            "bmF0dXJhbFxxY1xwYXJ0aWdodGVuZmFjdG9yMAoKXGYwXGJcZnMxMjAgXGNmMSBcc3Ryb2tlYzAgQW1hemluZyBncmFjZSBob3cgc3dlZXQgdGhlIHNvdW5k"
            "XApUaGF0IHNhdmVkIGEgd3JldGNoIGxpa2UgbWV9EpICCo8Ce1xydGYxXGFuc2lcYW5zaWNwZzEyNTJcY29jb2FydGYyODcwClxjb2NvYXRleHRzY2FsaW5n"
            "MFxjb2NvYXBsYXRmb3JtMHtcZm9udHRibFxmMFxmc3dpc3NcZmNoYXJzZXQwIEFyaWFsLUJsYWNrO30Ke1xjb2xvcnRibDtccmVkMjU1XGdyZWVuMjU1XGJs"
            "dWUyNTU7fQp7XCpcZXhwYW5kZWRjb2xvcnRibDs7fQpccGFyZFx0eDU2MFx0eDExMjBccGFyZGlybmF0dXJhbFxxY1xwYXJ0aWdodGVuZmFjdG9yMAoKXGYw"
            "XGJcZnMxMjAgXGNmMSBcc3Ryb2tlYzAgU3RhcnQgc29mdGx5fWABat8DCiYKJDlCMDk0QzBELTM2NkMtNDFBNS1CMkMwLTZBNkFDNTlGNEVEQVKyAwomCiRE"
            "RTg0QzcxNC1FQUYzLTQyRDUtQTY4Ri0zNzRBQThBMjU0MTAwAUgLugGCAxL/Agr8Agr5Agr2AgomCiQxMzA2RTc1Qi01Q0JDLTQyOEMtODA1Ri1CMkNFQzFD"
            "OEREMzISBkx5cmljc2rDAirAAntccnRmMVxhbnNpXGFuc2ljcGcxMjUyXGNvY29hcnRmMjg3MApcY29jb2F0ZXh0c2NhbGluZzBcY29jb2FwbGF0Zm9ybTB7"
            "XGZvbnR0YmxcZjBcZnN3aXNzXGZjaGFyc2V0MCBBcmlhbC1CbGFjazt9CntcY29sb3J0Ymw7XHJlZDI1NVxncmVlbjI1NVxibHVlMjU1O30Ke1wqXGV4cGFu"
            "ZGVkY29sb3J0Ymw7O30KXHBhcmRcdHg1NjBcdHgxMTIwXHBhcmRpcm5hdHVyYWxccWNccGFydGlnaHRlbmZhY3RvcjAKClxmMFxiXGZzMTIwIFxjZjEgXHN0"
            "cm9rZWMwIEkgb25jZSB3YXMgbG9zdCBidXQgbm93IElcJzkybSBmb3VuZFwKV2FzIGJsaW5kIGJ1dCBub3cgSSBzZWV9YAFqywMKJgokNkZBRUY1QkMtMTk1"
            "OC00OTRGLUFFMzctM0U1NjE2RDI1ODc3Up4DCiYKJEU3OUZBMUM2LTVDOUQtNDAzOC04OEMxLUI1MTNFRTBFOUI4OTABSAu6Ae4CEusCCugCCuUCCuICCiYK"
            "JDA5RUJFNzY1LUMxNDctNDUxRC1BNTU3LUY2REExMzUwMzEwRhIGTHlyaWNzaq8CKqwCe1xydGYxXGFuc2lcYW5zaWNwZzEyNTJcY29jb2FydGYyODcwClxj"
            "b2NvYXRleHRzY2FsaW5nMFxjb2NvYXBsYXRmb3JtMHtcZm9udHRibFxmMFxmc3dpc3NcZmNoYXJzZXQwIEFyaWFsLUJsYWNrO30Ke1xjb2xvcnRibDtccmVk"
            "MjU1XGdyZWVuMjU1XGJsdWUyNTU7fQp7XCpcZXhwYW5kZWRjb2xvcnRibDs7fQpccGFyZFx0eDU2MFx0eDExMjBccGFyZGlybmF0dXJhbFxxY1xwYXJ0aWdo"
            "dGVuZmFjdG9yMAoKXGYwXGJcZnMxMjAgXGNmMSBcc3Ryb2tlYzAgTXkgY2hhaW5zIGFyZSBnb25lXApJXCc5MnZlIGJlZW4gc2V0IGZyZWV9YAFqvwQKJgok"
            "RTM2QjI3MkQtQzcwNy00NTc2LUJFQTEtQTdFMjdDMUU2NUJGUpIECiYKJDBFQjNBNkE1LTgxNkItNDZCNy1BNThBLTdCRkYyRkZCMkY3RDABSAu6AeIDEt8D"
            "CtwDCtkDCtYDCiYKJDNEMEFDQzE5LTQzRUMtNEUzRC05MDAyLTIwRkE0RDhCMTQ0ORIGTHlyaWNzaqMDKqADe1xydGYxXGFuc2lcYW5zaWNwZzEyNTJcY29j"
            "b2FydGYyODcwClxjb2NvYXRleHRzY2FsaW5nMFxjb2NvYXBsYXRmb3JtMHtcZm9udHRibFxmMFxmc3dpc3NcZmNoYXJzZXQwIEFyaWFsLUJsYWNrO30Ke1xj"
            "b2xvcnRibDtccmVkMjU1XGdyZWVuMjU1XGJsdWUyNTU7fQp7XCpcZXhwYW5kZWRjb2xvcnRibDs7fQpccGFyZFx0eDU2MFx0eDExMjBccGFyZGlybmF0dXJh"
            "bFxxY1xwYXJ0aWdodGVuZmFjdG9yMAoKXGYwXGJcZnMxMjAgXGNmMSBcc3Ryb2tlYzAgXHUtMjAwOTY/XHUtMTg1NjQ/XHUtMTQ2Njg/IFx1LTE0NTI4P1x1"
            "LTEwNzI0PyBcdS0yMDMyOD8gXHUtMjE0Nzk/XHUtMTQ1Mjg/IFx1LTE0MTQwP1x1LTE0NDcyPyB7XHVjMFx1LTEwMTc5IFx1LTg2MjUgfVwKXHUtMTYyMDQ/"
            "XHUtMTgwMDQ/XHUtMTU2NDg/IFx1LTE0MDg0P31gAXIjCgtKb2huIE5ld3RvbiINUHVibGljIERvbWFpbijzDTCJrAE=");
        put(bundleFile,
            "UEsDBBQAAAAIAKqKj13ZYaTVnwMAAMkGAAALAAAAV2VsY29tZS5wcm/tlTuLJFUUx+ka2V1qszYQNmpERAbv9H0/dqP7RMQFGRBFKtiamuqZnu2uaqtqHssw"
            "iYYmgoK5GPgZBANBFBdF8MuYeqp72WiDwdik+ta5/3v63HN+51Se3cumb+dvMceMp8og6UhEPKaANMMe4eCdMYooLfGDux/Xq6pd10fPJ/k7OZxKyifKBUHC"
            "J404owzZ5GGFkwqRWh2lGL1rZaUWBCNLqQfvmiPHXESWx+gwDcEqOuqiToTEKBATASMeVEIuJIqSxZwzpg1JbuuPUGm1Z0hayRAXKSEbOUPCamuT5Mzy7f9a"
            "5RnoJHKCCPAHOpM4uI8Ba5mo8haffZHltwzx8N1RSaISQoqIlIoGrqoUctQQhD0Zw1HSaYon790//GEyym1kymFGkOJUIu4hEKPglbvolQmBU+5Ann03ebZ/"
            "OR4QmBANmUWRMQr+bUQaYwGXY4EoxW1SZvo4p4vlqn44n88/6uuun/dQl7ap5x8uq+G8q/v55a5WaLMzHGyakzffuHdn+vorNp5Mzr5/Lb9lAQ7/2RulOAVB"
            "tPVISQ01SEIhQ0JELCWJfeAEYzOm4cfJb3vTX/byn/fyP7P8+TbZKXoqtDMoJAa0UUOhfkCQEpoKFolzhk7vfPCsW1b92bfZ/jfZddENC1KUTb/cPqrNCaGC"
            "FlVbtSVsUa1wvnsb6quhr8rVsjnBO8tmVQ6Ltlvj62LRNsNwtCoWuFj0l8u+LxbVadn19YBntluWK+RWZfX00U1+DWdXbQfiR0VXH1MhipOurptxcbQ6r+F3"
            "q9ov6qtN2RzXxy/1YC82ZXdcDFdCYngSQvHWsuyaEpJerorPqtEwLE9Oh7pZlNXQdjjPx7iOIDLQz4pqQWZFP3Tt07rCsxe9NxvaWXV63lWnN3mbr7fZFMwa"
            "liKiEQNXmmhkXVLIO2+wwk5qx6d3X4Dx/sMHcsr/Cz2zCWDy0xaT2/Tf4edbTIiOFFsqAH8LREUDfZWMQoIB9tbwoKXeYfJ3Nv0ry//I8t+z/NctJiQkRezI"
            "FNMBaIT+sQRax1i4lnE2aMZfYvJ1tv/V/5jMbNO0501Vr+tm6G8Ov9zOIK2ZTwEzFByHGSQcR4ZyjZJMlmosnfVxN4OK/U/HAzLoYGEPGTfOAT6uNPdIe5gD"
            "GkanCm6K84NXU/S4vVgCQ2vIG2QXXSyP6/Zg3V4AP5/ktxzLu1nLiXFeOhjIfPysBGBBKymRF0ITYIlTPQ7P+08m/wJQSwMEFAAAAAgAqoqPXYX9etNoAAAA"
            "jAAAACoAAABVc2Vycy9zb21lb25lL1BpY3R1cmVzL3dlbGNvbWUtcGljdHVyZS5wbmfrDPBz5+WS4mJgYOD19HAJAtIOQKzCwQQkt+WtPgqkgj1dHEMq5rw9"
            "H8jJoCBy4ID4cZ9lxqsU/1i0HGS6k/b2c+lhVt4MR+aoCw1iJguIYR5MFm9aZjTdfMl+Z6DxDJ6ufi7rnBKaAFBLAQIUAxQAAAAIAKqKj13ZYaTVnwMAAMkG"
            "AAALAAAAAAAAAAAAAACAAQAAAABXZWxjb21lLnByb1BLAQIUAxQAAAAIAKqKj12F/XrTaAAAAIwAAAAqAAAAAAAAAAAAAACAAcgDAABVc2Vycy9zb21lb25l"
            "L1BpY3R1cmVzL3dlbGNvbWUtcGljdHVyZS5wbmdQSwUGAAAAAAIAAgCRAAAAeAQAAAAA");
        check(ProPresenter::isProPresenterFile(songFile) && ProPresenter::isProPresenterFile(bundleFile), "ProPresenter files are recognised");
        const size_t songsBefore = pj::at(w->st(), "songs").size(), presBefore = pj::at(w->st(), "presentations").size(),
                     libsBefore = pj::at(w->st(), "libraries").size();
        w->importProPresenterFiles({songFile, bundleFile});
        wait(400);
        const Json &songs = pj::at(w->st(), "songs");
        const Json *ns = songs.size() == songsBefore + 1 ? &songs[songs.size() - 1] : nullptr;
        check(ns && pj::str(*ns, "title") == "Amazing Grace" && pj::str(*ns, "author") == "John Newton" && pj::str(*ns, "ccli") == "22025"
                  && pj::str(*ns, "arrangement") == "Verse 1, Chorus, Verse 2, Chorus",
              "a ProPresenter song is imported with its arrangement and CCLI details");
        const Json &pres = pj::at(w->st(), "presentations");
        const Json *np = pres.size() == presBefore + 1 ? &pres[pres.size() - 1] : nullptr;
        check(np && pj::str(*np, "title") == "Welcome" && w->cur_.on && w->slides_.size() == 4 && w->slides_[0].hasMedia()
                  && QFileInfo(pj::str(w->slides_[0].media, "path")).isFile() && w->slides_[1].text == "Welcome to church",
              "a ProPresenter bundle becomes a presentation with its picture");
        wait(500);
        w->grab().save(QDir(dir).filePath("33-propresenter-import.png"));
        if (ns) {
            const QString id = pj::str(*ns, "id");
            Json &sl = pj::arr(w->st(), "songs");
            for (auto i = sl.begin(); i != sl.end(); ++i) if (pj::str(*i, "id") == id) { sl.erase(i); break; }
        }
        if (np) {
            const QString id = pj::str(*np, "id");
            Json &pl = pj::arr(w->st(), "presentations");
            for (auto i = pl.begin(); i != pl.end(); ++i) if (pj::str(*i, "id") == id) { pl.erase(i); break; }
        }
        Json &libs = pj::arr(w->st(), "libraries");
        if (libs.size() > libsBefore) libs.erase(libs.begin() + long(libsBefore), libs.end());
        w->cur_ = ControlWindow::Cur();
        w->slides_.clear();
        w->view_ = "playlist";
        w->renderSlides();
        w->renderSongList();
        w->renderLibraries();
        w->renderPlaylists();
        QDir(QDir(Store::dataDir()).filePath("ProPresenter media")).removeRecursively();
    }

    // AI upscaling: the model enlarges ×4 faithfully and sharper than plain enlarging, without seams
    // between its tiles; a picture in the media bin is upscaled in the background and used in place of
    // the original; a video keeps every frame and its sound; a job can be cancelled
    {
        QString why;
        if (!Upscale::available(&why)) {
            report << "INFO  upscaling: " << why << "\n";
        } else {
            const auto devs = Upscale::devices();
            QStringList names;
            for (const auto &x : devs) names << x.id + " (" + x.label + ")";
            report << "INFO  upscaling devices: " << names.join(", ") << "\n";
            check(!devs.isEmpty(), "an AI engine finds something to run the model on");
            Upscaler up;
            QString err;
            const QString want = qEnvironmentVariable("PILLAR_SELFTEST_UPSCALE_DEVICE", "AUTO");
            QElapsedTimer tm;
            tm.start();
            const bool upOk = up.open(want, &err);
            check(upOk, "the upscaling model is ready on " + up.device() + " in " + QString::number(tm.elapsed()) + " ms " + err);
            // a test picture two tiles wide: text, edges and a gradient
            QImage src(300, 170, QImage::Format_RGB888);
            {
                QPainter p(&src);
                QLinearGradient g(0, 0, 300, 0);
                g.setColorAt(0, QColor(20, 40, 90));
                g.setColorAt(1, QColor(160, 60, 40));
                p.fillRect(src.rect(), g);
                p.setRenderHint(QPainter::Antialiasing);
                p.setBrush(QColor(250, 210, 60));
                p.setPen(QPen(Qt::white, 2));
                p.drawEllipse(QPoint(80, 85), 50, 50);
                QFont f = p.font();
                f.setPixelSize(30);
                f.setBold(true);
                p.setFont(f);
                p.drawText(QRect(140, 40, 160, 90), Qt::AlignCenter, "Grace");
                p.drawLine(0, 160, 300, 150);
            }
            tm.restart();
            const QImage big = up.upscale4(src);
            const qint64 ms = tm.elapsed();
            check(big.size() == QSize(1200, 680), QString("×4 upscale is 1200×680 (%1×%2, %3 ms on %4)").arg(big.width()).arg(big.height()).arg(ms).arg(up.device()));
            const double back = meanDiff(big.scaled(src.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation), src);
            check(back < 8, QString("the upscaled picture is faithful to the original (difference %1 of 255 when shrunk back)").arg(back, 0, 'f', 2));
            auto sharpness = [](const QImage &im) {   // mean size of the second derivative: how crisp the edges are
                const QImage g = im.convertToFormat(QImage::Format_Grayscale8);
                double sum = 0;
                for (int y = 1; y < g.height() - 1; ++y)
                    for (int x = 1; x < g.width() - 1; ++x) {
                        const uchar *r = g.constScanLine(y);
                        sum += std::abs(4 * r[x] - r[x - 1] - r[x + 1] - g.constScanLine(y - 1)[x] - g.constScanLine(y + 1)[x]);
                    }
                return sum / (double(g.width() - 2) * (g.height() - 2));
            };
            const double sAi = sharpness(big), sPlain = sharpness(src.scaled(big.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
            check(sAi > sPlain * 1.15, QString("the AI upscale is sharper than plain enlarging (edge strength %1 vs %2)").arg(sAi, 0, 'f', 2).arg(sPlain, 0, 'f', 2));
            // the seam between the first two tiles (picture column 224 → 896) is no stronger than the columns around it
            auto colStep = [&](int x) {
                double sum = 0;
                for (int y = 0; y < big.height(); ++y) {
                    const uchar *r = big.constScanLine(y);
                    for (int c = 0; c < 3; ++c) sum += std::abs(int(r[x * 3 + c]) - int(r[(x - 1) * 3 + c]));
                }
                return sum / big.height();
            };
            double around = 0;
            for (int dx : {-6, -4, -2, 2, 4, 6}) around += colStep(896 + dx);
            around /= 6;
            check(colStep(896) < around * 1.6 + 1.0, QString("no seam between tiles (step %1 at the joint, %2 around it)").arg(colStep(896), 0, 'f', 2).arg(around, 0, 'f', 2));
            big.save(QDir(dir).filePath("28-upscaled-x4.png"));
            src.save(QDir(dir).filePath("28-upscale-source.png"));
            // ONNX Runtime gives the same picture: DirectML (on the software adapter when there's no
            // graphics card, as on a build server), and on the processor with the float model and the
            // AMD NPU's INT8 model
            bool dmlTried = false;   // one DirectML run is enough (a build server lists the software adapter twice)
            for (const auto &x : Upscale::devices(true)) {
                const bool dml = x.id.startsWith("DML:");
                if (!(x.id.startsWith("ORTCPU") || (dml && !dmlTried && (x.label.contains("Basic Render") || x.label.contains("Microsoft"))))) continue;
                dmlTried |= dml;
                Upscaler o;
                QString oerr;
                tm.restart();
                if (!o.open(x.id, &oerr)) {
                    check(false, "ONNX Runtime on " + x.id + " (" + x.label + ") opens: " + oerr);
                    continue;
                }
                const QImage ob = o.upscale4(src);
                const qint64 oms = tm.elapsed();
                const bool npuModel = x.id.endsWith("-NPU");
                const double diff = ob.size() == big.size() ? meanDiff(ob, big) : 999;
                check(diff < (npuModel ? 4.0 : 1.0),
                      QString("ONNX Runtime on %1 (%2) matches OpenVINO's picture (difference %3 of 255, %4 ms%5)")
                          .arg(dml ? "DirectML " + x.id : x.id, x.label).arg(diff, 0, 'f', 2).arg(oms).arg(npuModel ? ", INT8 NPU model" : ""));
                if (npuModel) ob.save(QDir(dir).filePath("28-upscaled-x4-npu-model.png"));
            }

            // the media bin: right-click ▸ Upscale with AI, in the background, then used in place of the original
            UpscaleJobs *jobs = w->upscaler();
            const QString pic = QDir(dir).filePath("upscale-test.png");
            src.save(pic);
            w->addPathsToFolder({pic}, w->folder());
            QString fileId;
            for (const auto &m : pj::at(*w->folder(), "files"))
                if (pj::str(m, "path") == pic) fileId = pj::str(m, "id");
            shootModal(QDir(dir).filePath("29-upscale-dialog.png"), [&] { w->upscaleMedia(pic, false, "upscale-test"); }, 700);
            auto runJob = [&](UpscaleJob job, int timeoutMs) {
                const QString id = jobs->add(job);
                w->upscaleUse_[id] = true;
                QElapsedTimer t2;
                t2.start();
                while (jobs->job(id).status < UpscaleState::Done && t2.elapsed() < timeoutMs) wait(100);
                wait(200);
                return jobs->job(id);
            };
            UpscaleJob pj1;
            pj1.source = pic;
            pj1.output = QDir(dir).filePath("upscale-test (720p).png");
            pj1.target = QSize(600, 340);
            pj1.name = "upscale-test";
            pj1.device = want;
            const UpscaleState s1 = runJob(pj1, 60000);
            const Json *mf = w->findMediaFile(fileId);
            check(s1.status == UpscaleState::Done && QImage(s1.result).size() == QSize(600, 340) && mf && pj::str(*mf, "path") == s1.result && pj::str(*mf, "originalPath") == pic,
                  "a picture in the media bin is upscaled ×2 and used in its place (" + s1.device + ", " + QString::number(s1.elapsedMs) + " ms) " + s1.detail);

            QString vwhy;
            if (VideoUpscale::available(&vwhy)) {
                const QString clip = QDir(dir).filePath("upscale-clip.mp4");
                QString cerr;
                const bool made = VideoUpscale::makeTestClip(clip, QSize(160, 90), 24, 12, true, &cerr);
                const VideoUpscale::Info ci = VideoUpscale::probe(clip, true);
                check(made && ci.ok && ci.frames == 24, QString("a test clip is made (%1 frames, %2 + %3) %4").arg(ci.frames).arg(ci.videoCodec, ci.audioCodec, cerr));
                UpscaleJob vj;
                vj.video = true;
                vj.source = clip;
                vj.output = QDir(dir).filePath("upscale-clip (2x).mp4");
                vj.target = QSize(320, 180);
                vj.name = "upscale-clip";
                vj.device = want;
                const UpscaleState s2 = runJob(vj, 240000);
                const VideoUpscale::Info oi = VideoUpscale::probe(s2.result, true);
                check(s2.status == UpscaleState::Done && oi.ok && oi.size == QSize(320, 180) && oi.frames == 24 && oi.audio,
                      QString("a video is upscaled ×2 with every frame and its sound (%1×%2, %3 frames, %4, sound %5, encoder %6, %7 ms) %8")
                          .arg(oi.size.width()).arg(oi.size.height()).arg(oi.frames).arg(oi.videoCodec, oi.audio ? oi.audioCodec : QString("missing"), s2.encoder)
                          .arg(s2.elapsedMs).arg(s2.status == UpscaleState::Done ? QString() : s2.detail));
                report << "INFO  video upscale: " << QFileInfo(s2.result).fileName() << ", " << oi.seconds << " s, encoder " << s2.encoder << "\n";
                // cancelling stops the job and leaves no half-made file
                vj.output = QDir(dir).filePath("upscale-clip (cancel).mp4");
                vj.target = QSize(640, 360);
                const QString cid = jobs->add(vj);
                QElapsedTimer t3;
                t3.start();
                while (jobs->job(cid).progress <= 0 && jobs->job(cid).status < UpscaleState::Done && t3.elapsed() < 60000) wait(50);
                jobs->cancel(cid);
                while (jobs->job(cid).status < UpscaleState::Done && t3.elapsed() < 90000) wait(50);
                check(jobs->job(cid).status == UpscaleState::Cancelled && !QFileInfo::exists(vj.output) && !QFileInfo::exists(QDir(dir).filePath("upscale-clip (cancel).mkv")),
                      "cancelling a video upscale stops it and removes the unfinished file");
            } else {
                report << "INFO  video upscaling: " << vwhy << "\n";
            }
            w->showUpscaleJobs();
            wait(400);
            if (w->upscaleWin_) {
                w->upscaleWin_->grab().save(QDir(dir).filePath("30-upscale-jobs.png"));
                w->upscaleWin_->close();
            }
            // back to the original, and the media bin as it was
            Json &files = pj::arr(*w->folder(), "files");
            for (auto it = files.begin(); it != files.end(); ++it)
                if (pj::str(*it, "id") == fileId) { files.erase(it); break; }
            w->renderMedia();
        }
    }

    // Online Bibles: a stand-in for Crossway's ESV service and API.Bible that answers in their documented
    // layouts with made-up words (no real Bible text is fetched here). Checks the keys, the settings
    // window, reading chapters, the 500-verse and half-book limits, the fair-use report, the credits.
    {
        struct Hit { QString path, query, auth, apiKey; };
        QList<Hit> hits;
        QTcpServer fake;
        fake.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&fake, &QTcpServer::newConnection, &fake, [&] {
            while (QTcpSocket *sock = fake.nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                QObject::connect(sock, &QTcpSocket::readyRead, sock, [&, sock, buf] {
                    *buf += sock->readAll();
                    for (;;) {
                        const int end = buf->indexOf("\r\n\r\n");
                        if (end < 0) return;
                        const QList<QByteArray> lines = buf->left(end).split('\n');
                        buf->remove(0, end + 4);
                        Hit h;
                        for (const QByteArray &l : lines) {
                            const QByteArray low = l.toLower();
                            if (low.startsWith("authorization:")) h.auth = QString::fromUtf8(l.mid(14).trimmed());
                            if (low.startsWith("api-key:")) h.apiKey = QString::fromUtf8(l.mid(8).trimmed());
                        }
                        const QUrl url("http://x" + QString::fromLatin1(lines.value(0).trimmed().split(' ').value(1)));
                        h.path = url.path();
                        h.query = QUrl::fromPercentEncoding(url.query().toUtf8());
                        hits << h;
                        const QUrlQuery q(url);
                        int code = 200;
                        Json body;
                        if (h.path == "/v3/passage/text/") {
                            if (h.auth != "Token esv-test-key") { code = 401; body = {{"detail", "Invalid token."}}; }
                            else {
                                const QStringList r = q.queryItemValue("q").split('-');
                                const int a1 = r.value(0).toInt(), a2 = r.value(1, r.value(0)).toInt();
                                QString txt = "Heading\n\n";
                                for (int n = a1 % 1000; n <= a2 % 1000; ++n)
                                    txt += QString("  [%1] Sample ESV words for %2 %3 %4.\n").arg(n).arg(a1 / 1000000).arg(a1 / 1000 % 1000).arg(n);
                                body = {{"query", ss(q.queryItemValue("q"))}, {"passages", Json::array({ss(txt)})}};
                            }
                        } else if (h.path == "/v1/bibles") {
                            if (h.apiKey != "api-test-key") { code = 401; body = {{"statusCode", 401}, {"message", "Unauthorized"}}; }
                            else body = {{"data", Json::array({{{"id", "fake-tlt-01"}, {"abbreviation", "TLT"}, {"abbreviationLocal", "TLT"},
                                                               {"name", "Test Living Translation"}, {"language", {{"id", "eng"}, {"name", "English"}}}},
                                                              {{"id", "fake-other-01"}, {"abbreviation", "KJV"}, {"name", "Another one"},
                                                               {"language", {{"id", "spa"}, {"name", "Spanish"}}}}})}};
                        } else if (h.path.startsWith("/v1/bibles/fake-tlt-01/chapters/")) {
                            const QString ch = h.path.section('/', -1);
                            QString txt;
                            for (int n = 1; n <= 6; ++n) txt += QString("     [%1] Sample TLT line %2 of %3.").arg(n).arg(n).arg(ch);
                            body = {{"data", {{"id", ss(ch)}, {"content", ss(txt)}, {"copyright", "Test Living Translation, test notice"}}},
                                    {"meta", {{"fumsToken", ss("tok-" + ch)}}}};
                        } else if (h.path == "/f3") {
                            body = Json::object();
                        } else {
                            code = 404;
                            body = {{"message", "Not found"}};
                        }
                        const QByteArray b = QByteArray::fromStdString(body.dump());
                        sock->write("HTTP/1.1 " + QByteArray::number(code) + (code == 200 ? " OK" : code == 401 ? " Unauthorized" : " Not Found") +
                                    "\r\nContent-Type: application/json\r\nContent-Length: " + QByteArray::number(b.size()) + "\r\n\r\n" + b);
                    }
                });
                QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });
        const QString base = QString("http://127.0.0.1:%1").arg(fake.serverPort());
        OnlineBibleClient::setEndpoints(base, base, base);
        OnlineBibleClient *ob = w->onlineBibles();
        ob->setConfig(OnlineBible::Config());
        auto until = [&](const std::function<bool()> &f, int ms = 4000) {
            QElapsedTimer tm;
            tm.start();
            while (!f() && tm.elapsed() < ms) wait(30);
            return f();
        };
        auto chk = [&](bool ok, const QString &what, const QString &got) { check(ok, what + (ok ? QString() : " -> " + got)); };

        // the settings window: a wrong key, the right one, and API.Bible's list
        w->openOnlineBibles();
        wait(200);
        QDialog *dlg = w->onlineDlg_;
        check(dlg && dlg->isVisible(), "Online Bibles window opens");
        if (dlg) {
            auto *esvKey = dlg->findChild<QLineEdit *>("esvKey");
            auto *esvSt = dlg->findChild<QLabel *>("esvStatus");
            esvKey->setText("wrong-key");
            dlg->findChild<QPushButton *>("esvTest")->click();
            until([&] { return esvSt->text().contains(QString::fromUtf8("✕")); });
            chk(esvSt->text().contains("wasn't accepted"), "a wrong ESV key is reported", esvSt->text());
            esvKey->setText("esv-test-key");
            dlg->findChild<QPushButton *>("esvTest")->click();
            until([&] { return esvSt->text().contains(QString::fromUtf8("✓")); });
            chk(esvSt->text().contains("works"), "the ESV key test passes", esvSt->text());
            chk(!hits.isEmpty() && hits.last().query.contains("q=43011035") && hits.last().auth == "Token esv-test-key", "the key goes in Crossway's Authorization header",
                hits.isEmpty() ? QString() : hits.last().auth);
            dlg->findChild<QLineEdit *>("apiBibleKey")->setText("api-test-key");
            auto *list = dlg->findChild<QListWidget *>("apiBibleList");
            dlg->findChild<QPushButton *>("apiBibleLoad")->click();
            until([&] { return list->count() == 2; });
            chk(list->count() == 2 && list->item(0)->text().startsWith("TLT") && !hits.isEmpty() && hits.last().apiKey == "api-test-key",
                "API.Bible lists the Bibles the key gives (English first), with the key in its api-key header", QString::number(list->count()));
            if (list->count() == 2) {
                list->item(0)->setCheckState(Qt::Checked);
                list->item(1)->setCheckState(Qt::Checked);   // called "KJV" there: Pillar renames it
            }
            dlg->grab().save(QDir(dir).filePath("31-online-bibles.png"));
            dlg->findChild<QPushButton *>("onlineSave")->click();
            wait(200);
        }
        QStringList ids;
        for (const BibleInfo &bi : w->bibleLib_.list()) if (bi.online) ids << bi.id;
        chk(ids == QStringList({"ESV", "TLT", "KJV-2"}), "the online translations join the list, each with its own name", ids.join(","));
        chk(w->bibleSelect_->findData("ESV") >= 0 && w->bibleSelect_->findData("__online__") >= 0, "the translation list has them and an Online Bibles entry", QString());
        Json cfgFile;
        {
            QFile f(OnlineBible::Config::file());
            f.open(QIODevice::ReadOnly);
            cfgFile = Json::parse(f.readAll().toStdString(), nullptr, false);
        }
        chk(pj::str(pj::at(cfgFile, "esv"), "key") == "esv-test-key" && !QString::fromStdString(w->S().dump()).contains("esv-test-key") &&
                !QString::fromStdString(w->st().dump()).contains("api-test-key"),
            "the keys are kept in their own file, not in the settings or the library", QString());

        // the ESV: a typed reference fetches the chapter and shows it, marked ESV
        w->showBible(true);
        w->loadBible("ESV");
        hits.clear();
        w->bibleSearch_->setText("John 3:16");
        w->handleBibleQuery(true);
        until([&] { return !w->slides().empty(); });
        chk(!w->slides().empty() && w->slides()[0].text == "Sample ESV words for 43 3 16." && w->slides()[0].reference.contains("ESV"),
            "an ESV passage arrives and opens, marked ESV", w->slides().empty() ? QString("no slides") : w->slides()[0].text + " | " + w->slides()[0].reference);
        // (switching translation first reads the chapter the panel was on)
        auto hitFor = [&](const QString &part) {
            for (const Hit &h : hits) if (h.path.contains(part) || h.query.contains(part)) return h;
            return Hit();
        };
        const Hit john3 = hitFor("q=43003001-43003036");
        chk(john3.query.contains("include-headings=false") && john3.query.contains("include-footnotes=false"),
            "the whole chapter is asked for, without headings or footnotes", john3.query);
        chk(!w->bvSlides_.empty() && w->bvSlides_.size() >= 1, "the Bible panel shows it", QString::number(w->bvSlides_.size()));
        chk(w->bibleCredit_->isVisible() && w->bibleCredit_->text().contains("esv.org"), "the panel credits the ESV with a link to esv.org", w->bibleCredit_->text());
        w->goLive(0);
        wait(100);
        chk(pj::str(w->lastPayload(), "text").contains("Sample ESV words"), "the ESV verse goes live", pj::str(w->lastPayload(), "text"));
        // reading on: at most 500 verses kept, and never more than half of a book
        for (int c = 1; c <= 21; ++c) {
            w->showChapter(42, c);
            until([&] { return !w->bvSlides_.empty(); });
        }
        chk(ob->versesKept() <= 500 && !w->bvSlides_.empty(), "after reading all of John, no more than 500 verses are kept", QString::number(ob->versesKept()));
        hits.clear();
        w->showChapter(64, 1);   // Jude, one chapter of 25 verses
        until([&] { return !w->bvSlides_.empty(); });
        chk(!hits.isEmpty() && hits[0].query.contains("q=65001001-65001012") && w->bvSlides_.size() == 12,
            "Jude comes in halves (Crossway allows half a book at a time)", hits.isEmpty() ? QString() : hits[0].query + " " + QString::number(w->bvSlides_.size()));
        // word search needs a translation on this computer
        w->keywordSearch("loved world", -1);
        chk(w->bibleStack_->currentIndex() == 1 && w->searchResults_->count() == 1 && w->searchResults_->item(0)->text().contains("Word search needs"),
            "word search explains it needs a translation on this computer", QString());

        // API.Bible: a chapter, its notice and the fair-use report
        w->loadBible("TLT");
        hits.clear();
        w->bibleSearch_->setText("Psalm 23");
        w->handleBibleQuery(true);
        until([&] { return !w->slides().empty(); });
        // (a report for the chapter shown before can arrive first)
        until([&] { for (const Hit &h : hits) if (h.path == "/f3" && h.query.contains("PSA.23")) return true; return false; }, 6000);
        chk(!w->slides().empty() && w->slides()[0].text == "Sample TLT line 1 of PSA.23." && w->slides()[0].reference.contains("TLT"),
            "an API.Bible chapter arrives and opens", w->slides().empty() ? QString("no slides") : w->slides()[0].text);
        QString fums;
        for (const Hit &h : hits) if (h.path == "/f3" && (fums.isEmpty() || h.query.contains("PSA.23"))) fums = h.query;
        chk(fums.contains("t=tok-PSA.23") && fums.contains("dId=") && fums.contains("sId=") && !fums.contains("uId"),
            "each chapter is reported to API.Bible's fair-use counter (anonymous ids only)", fums);
        const Hit psa = hitFor("/v1/bibles/fake-tlt-01/chapters/PSA.23");
        chk(psa.query.contains("content-type=text") && psa.query.contains("include-notes=false"), "API.Bible is asked for the chapter as text", psa.path + "?" + psa.query);
        chk(w->bibleCredit_->text().contains("api.bible") && w->bibleCredit_->toolTip().contains("test notice"),
            "the panel shows API.Bible's link and the publisher's notice", w->bibleCredit_->text() + " | " + w->bibleCredit_->toolTip());
        shot("32-online-bible");

        // a key that stops working
        OnlineBible::Config bad = ob->config();
        bad.esvKey = "expired";
        ob->setConfig(bad);
        w->loadBible("ESV");
        QString failMsg;
        auto conn = QObject::connect(ob, &OnlineBibleClient::failed, w, [&](const QString &, const QString &m) { failMsg = m; });
        w->showChapter(42, 5);
        until([&] { return !failMsg.isEmpty(); });
        QObject::disconnect(conn);
        chk(failMsg.contains("ESV key wasn't accepted"), "a key that stops working is reported", failMsg);

        // back as it was
        ob->setConfig(OnlineBible::Config());
        OnlineBible::Config().save();
        w->fillBibleSelect();
        w->loadBible("KJV");
        w->bibleSearch_->clear();
        w->showBible(false);
        OnlineBibleClient::setEndpoints("https://api.esv.org", "https://rest.api.bible", "https://fums.api.bible");
    }

    // language switch rebuilds the window
    w->setLanguage("ko");
    wait(800);
    shot("19-korean");
    w->setLanguage("en");

    report << (failures ? QString("%1 check(s) failed\n").arg(failures) : QString("all checks passed\n"));
    report.flush();
    reportFile.close();
    QTimer::singleShot(200, qApp, [failures] { QApplication::exit(failures ? 1 : 0); });
}
