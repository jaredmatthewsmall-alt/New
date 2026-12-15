// A scripted run through the main features for checking a build without clicking: set
// PILLAR_SELFTEST_DIR to a folder and Pillar opens a song, goes live, uses the Bible, opens each
// editor, talks to its own phone-remote API, saves screenshots and a report there, then quits.
// Use it with a throw-away library (PILLAR_DATA_DIR) because it changes things.
#include "ControlWindow.h"

#include "ThemeBrowser.h"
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
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>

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

    // NDI, Spout and Blackmagic outputs: each feed draws what's live at its own size, with a transparent
    // background when asked; without the NDI Runtime or Blackmagic's driver they say what's missing
    {
        VideoOutputs *vo = w->screens()->videoOutputs();
        w->S()["videoOutputs"] = Json::array({
            {{"id", "st-ndi"}, {"name", "NDI test"}, {"enabled", true}, {"kind", "ndi"}, {"ndiName", "Pillar Test"}, {"resolution", "1280x720"}, {"fps", "30"}, {"alpha", false}},
            {{"id", "st-ndia"}, {"name", "NDI alpha test"}, {"enabled", true}, {"kind", "ndi"}, {"ndiName", "Pillar Test Alpha"}, {"resolution", "1920x1080"}, {"fps", "29.97"}, {"alpha", true}},
            {{"id", "st-dl"}, {"name", "DeckLink test"}, {"enabled", true}, {"kind", "decklink"}, {"device", ""}, {"mode", "720p59.94"}, {"key", "external"}},
            {{"id", "st-dl2"}, {"name", "DeckLink off"}, {"enabled", false}, {"kind", "decklink"}, {"device", ""}, {"mode", "1080p29.97"}, {"key", "off"}},
            {{"id", "st-sp"}, {"name", "Spout test"}, {"enabled", true}, {"kind", "spout"}, {"spoutName", "Pillar Self-Test"}, {"resolution", "1280x720"}, {"fps", "30"}, {"alpha", false}}});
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
        shootModal(QDir(dir).filePath("22-video-outputs.png"), [&] { w->openVideoOutputs(); }, 1200);
        // the Blackmagic page (only DeckLink outputs left, so it's the one shown)
        Json &outs = w->S()["videoOutputs"];
        outs.erase(outs.begin(), outs.begin() + 2);
        w->pushSettings();
        wait(400);
        shootModal(QDir(dir).filePath("23-video-outputs-blackmagic.png"), [&] { w->openVideoOutputs(); }, 1000);
        outs.erase(outs.begin(), outs.begin() + 2);   // the Spout page
        w->pushSettings();
        wait(400);
        shootModal(QDir(dir).filePath("24-video-outputs-spout.png"), [&] { w->openVideoOutputs(); }, 1000);
        w->S()["videoOutputs"] = Json::array();
        w->pushSettings();
        wait(300);
        check(!vo->running("st-ndi") && !vo->running("st-dl") && !vo->running("st-sp"), "removed outputs stop");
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
