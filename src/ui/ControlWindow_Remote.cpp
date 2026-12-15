// Pillar Remote (phone app): the state summary the phones read, and the commands they send.
// RemoteServer runs the small web server; this side builds the state and carries out commands.
#include "ControlWindow.h"

#include "core/BibleRef.h"
#include "core/Slides.h"
#include "core/I18n.h"
#include "core/StageTimer.h"
#include "remote/RemoteServer.h"
#include "render/MediaLayer.h"
#include "render/SlideView.h"

#include <QCoreApplication>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStyle>
#include <QToolButton>

using I18n::t;

Json &ControlWindow::remoteCfg() {
    Json &r = S()["remote"];
    if (!r.is_object()) r = Json::object();
    if (!pj::at(r, "enabled").is_boolean()) r["enabled"] = false;
    if (pj::integer(r, "port") < 1024) r["port"] = 1789;
    if (pj::str(r, "pin").size() != 4) r["pin"] = ss(QString::number(QRandomGenerator::global()->bounded(1000, 10000)));
    return r;
}

void ControlWindow::wireRemote() {
    remote_->commandHandler = [this](const Json &c) {
        Json r;
        try {
            r = remoteCommand(c);
        } catch (const std::exception &e) {
            r = {{"ok", false}, {"error", e.what()}};
        }
        QTimer::singleShot(30, this, [this] { remoteLast_.clear(); });
        return r;
    };
    remote_->previewProvider = [this](int maxW) {
        const int w = std::clamp(maxW, 160, 1920);
        return preview_ ? preview_->grabFrame(QSize(w, w * 9 / 16)) : QImage();
    };
    connect(remote_, &RemoteServer::changed, this, [this] {
        const bool on = pj::boolean(remote_->info(), "on");
        if (btnRemote_ && btnRemote_->property("on").toBool() != on) {
            btnRemote_->setProperty("on", on);
            btnRemote_->style()->unpolish(btnRemote_);
            btnRemote_->style()->polish(btnRemote_);
        }
    });
    remoteTick_.setInterval(500);   // timers tick and lots of small changes: send only when something changed
    connect(&remoteTick_, &QTimer::timeout, this, [this] {
        if (!pj::boolean(remoteCfg(), "enabled")) return;
        QByteArray json;
        try {
            json = QByteArray::fromStdString(remoteState().dump());
        } catch (...) {
            return;
        }
        if (json != remoteLast_) {
            remoteLast_ = json;
            remote_->setState(json);
        }
    });
    remoteTick_.start();
    applyRemote();
}

void ControlWindow::applyRemote() {
    const Json &r = remoteCfg();
    remote_->configure(pj::boolean(r, "enabled"), pj::integer(r, "port", 1789), pj::str(r, "pin"));
    remoteLast_.clear();
}

Json ControlWindow::remoteState() {
    const Json &store = st();
    Json timerValues = Json::object();
    Json timers = Json::array();
    for (const auto &tm : pj::at(store, "timers")) {
        timerValues[pj::at(tm, "id").get<std::string>()] = StageTimer::value(tm);
        timers.push_back({{"id", pj::at(tm, "id")}, {"name", pj::at(tm, "name")}, {"mode", pj::at(tm, "mode")}, {"running", pj::boolean(tm, "running")},
                          {"duration", pj::num(tm, "duration")}, {"target", ss(pj::str(tm, "target"))}, {"overrun", pj::at(tm, "overrun") != Json(false)}});
    }
    Json layouts = Json::object();
    for (const auto &[k, l] : allLayouts()) layouts[ss(k)] = ss(l);

    Json live = {{"key", ss(liveKey_)}, {"label", ss(!pj::str(lastPayload_, "label").isEmpty() ? pj::str(lastPayload_, "label") : media_.is_object() ? pj::str(media_, "name") : QString())},
                 {"black", black_}, {"hidden", hidden_}, {"media", nullptr},
                 {"logo", logoOn_ || (media_.is_object() && pj::boolean(media_, "logo"))}};
    if (media_.is_object())
        live["media"] = {{"name", ss(pj::str(media_, "name"))}, {"logo", pj::boolean(media_, "logo")}, {"type", ss(pj::str(media_, "type"))}};

    Json cur = nullptr, slides = Json::array();
    if (cur_.on) {
        cur = {{"key", ss(cur_.key)}, {"kind", ss(cur_.kind == "pres" ? "text" : cur_.kind)}, {"title", ss(cur_.title)}, {"sub", ss(cur_.sub)}};
        // group: the group each slide is in (label is only on a group's first slide); color: that group's colour
        Json *it = curItem();
        QString group;
        for (size_t k = 0; k < slides_.size(); ++k) {
            const Slide &sl = slides_[k];
            if (!sl.label.isEmpty()) group = sl.label;
            const QColor gc = group.isEmpty() ? QColor() : Slides::groupColor(group);
            const bool disabled = it && pj::boolean(slideAction(*it, int(k)), "disabled");
            slides.push_back({{"label", ss(sl.label)}, {"text", ss(sl.text)}, {"notes", ss(sl.notes)},
                              {"media", sl.hasMedia() ? Json(ss(pj::str(sl.media, "name", "Media"))) : Json()},
                              {"group", ss(group)}, {"color", gc.isValid() ? Json(ss(gc.name())) : Json()}, {"tag", ss(sl.tag)}, {"disabled", disabled}});
        }
    }
    Json playlists = Json::array();
    for (const auto &p : pj::at(store, "playlists"))
        playlists.push_back({{"id", pj::at(p, "id")}, {"name", pj::at(p, "name")}, {"count", pj::at(p, "items").size()}});
    Json items = Json::array();
    Json *pl = playlist();
    if (pl)
        for (const auto &it : pj::at(*pl, "items")) {
            QString type = pj::str(it, "type");
            items.push_back({{"id", pj::at(it, "id")}, {"title", ss(itemTitle(it))}, {"type", ss(type == "pres" ? "text" : type)}});
        }
    std::vector<const Json *> songs;
    for (const auto &s : pj::at(store, "songs")) songs.push_back(&s);
    std::sort(songs.begin(), songs.end(), [](const Json *a, const Json *b) { return QString::localeAwareCompare(pj::str(*a, "title"), pj::str(*b, "title")) < 0; });
    Json songsJ = Json::array();
    for (const Json *s : songs) songsJ.push_back({{"id", pj::at(*s, "id")}, {"title", ss(pj::str(*s, "title"))}, {"author", ss(pj::str(*s, "author"))}});
    Json mediaJ = Json::array();
    for (const auto &f : pj::at(store, "media")) {
        Json files = Json::array();
        for (const auto &m : pj::at(f, "files")) files.push_back({{"id", pj::at(m, "id")}, {"name", pj::at(m, "name")}, {"type", pj::at(m, "type")}});
        mediaJ.push_back({{"id", pj::at(f, "id")}, {"name", pj::at(f, "name")}, {"mode", ss(pj::str(f, "mode", "foreground"))}, {"files", files}});
    }
    Json bibles = Json::array();
    for (const BibleInfo &bi : bibleLib_.list()) bibles.push_back({{"id", ss(bi.id)}, {"name", ss(bi.name.isEmpty() ? bi.id : bi.name)}});
    Json bibleJ = nullptr;
    if (bible_) {
        Json books = Json::array();
        for (const auto &bk : bible_->books) books.push_back({{"name", ss(bk.name)}, {"chapters", bk.chapters.size()}});
        bibleJ = {{"id", ss(bible_->id)}, {"name", ss(bible_->name.isEmpty() ? bible_->id : bible_->name)}, {"books", books}};
    }
    Json macros = Json::array();
    for (const auto &m : pj::at(store, "macros")) macros.push_back({{"id", pj::at(m, "id")}, {"name", pj::at(m, "name")}, {"color", ss(pj::str(m, "color"))}});
    Json stage = Json::array();
    for (const auto &sc : pj::at(screensCfg(), "stage")) stage.push_back({{"id", pj::at(sc, "id")}, {"name", pj::at(sc, "name")}, {"layout", pj::at(sc, "layout")}});

    return {{"ready", true},
            {"app", "Pillar"},
            {"screens", {{"audience", outputOpen_}, {"stage", stageOpen_}}},
            {"live", live},
            {"cur", cur},
            {"slides", slides},
            {"liveIdx", cur_.on && !liveKey_.isEmpty() && liveKey_ == cur_.key ? liveIdx_ : -1},
            {"playlists", playlists},
            {"plId", ss(plId_)},
            {"items", items},
            {"itemIdx", view_ == "playlist" || itemIdx_ >= 0 ? itemIdx_ : -1},
            {"songs", songsJ},
            {"media", mediaJ},
            {"bibles", bibles},
            {"bible", bibleJ},
            {"timers", timers},
            {"timerValues", timerValues},
            {"stageTimerId", pj::at(store, "stageTimerId")},
            {"message", {{"text", ss(pj::str(stageMsg_, "text"))}, {"on", pj::boolean(stageMsg_, "on")}, {"flash", pj::boolean(stageMsg_, "flash")}}},
            {"macros", macros},
            {"stage", stage},
            {"layouts", layouts},
            {"version", ss(QCoreApplication::applicationVersion())}};
}

Json ControlWindow::remoteCommand(const Json &c) {
    auto ok = [](Json extra = Json::object()) { extra["ok"] = true; return extra; };
    auto fail = [](const QString &e) { return Json{{"ok", false}, {"error", ss(e)}}; };
    const QString cmd = pj::str(c, "cmd");
    if (cmd == "next") { nav("next"); return ok(); }
    if (cmd == "prev") { nav("prev"); return ok(); }
    // black, hide (clear the slide's words) and logo toggle; with "on": true or false they set it instead
    auto setOrToggle = [&](bool now, auto toggle) {
        if (!c.contains("on") || !pj::at(c, "on").is_boolean() || pj::boolean(c, "on") != now) toggle();
        return ok();
    };
    if (cmd == "black") return setOrToggle(black_, [this] { toggleBlack(); });
    if (cmd == "hide") return setOrToggle(hidden_, [this] { toggleHide(); });
    if (cmd == "logo") return setOrToggle(logoOn_, [this] { toggleLogo(); });
    if (cmd == "first" || cmd == "last") {
        if (!cur_.on || slides_.empty()) return fail("Nothing is open.");
        Json *it = curItem();
        const int d = cmd == "first" ? 1 : -1;
        int i = d > 0 ? 0 : int(slides_.size()) - 1;
        while (it && i >= 0 && i < int(slides_.size()) && pj::boolean(slideAction(*it, i), "disabled")) i += d;
        if (i < 0 || i >= int(slides_.size())) return fail("Every slide is disabled.");
        goLive(i);
        return ok();
    }
    if (cmd == "group") {   // the first slide of a group (Chorus, Verse 2, …) in what's open; "n": its 2nd, 3rd … time
        if (!cur_.on) return fail("Nothing is open.");
        const QString want = pj::str(c, "name").trimmed();
        int n = std::max(1, pj::integer(c, "n", 1));
        for (int k = 0; k < int(slides_.size()); ++k)
            if (slides_[k].label.compare(want, Qt::CaseInsensitive) == 0 && --n == 0) { goLive(k); return ok(); }
        return fail(QString::fromUtf8("There's no “%1” here.").arg(want));
    }
    if (cmd == "nextItem" || cmd == "prevItem") {
        Json *pl = playlist();
        const int n = pl ? int(pj::at(*pl, "items").size()) : 0;
        const int i = cmd == "nextItem" ? (itemIdx_ < 0 ? 0 : itemIdx_ + 1) : itemIdx_ - 1;
        if (i < 0 || i >= n) return fail(cmd == "nextItem" ? "That was the last item." : "That was the first item.");
        if (view_ != "playlist") { view_ = "playlist"; renderLibraries(); renderPlaylists(); }
        openItem(i);
        if (pj::boolean(c, "live")) goLive(0);
        return ok();
    }
    if (cmd == "clearAll") { clearAll(); return ok(); }
    if (cmd == "clearMedia") { setMedia(Json()); return ok(); }
    if (cmd == "slide") {
        const int i = pj::integer(c, "i", -1);
        if (!cur_.on || i < 0 || i >= int(slides_.size())) return fail("That slide is gone.");
        goLive(i);
        return ok();
    }
    if (cmd == "item") {
        Json *pl = playlist();
        const int i = pj::integer(c, "i", -1);
        if (!pl || i < 0 || i >= int(pj::at(*pl, "items").size())) return fail("That item is gone.");
        if (view_ != "playlist") { view_ = "playlist"; renderLibraries(); renderPlaylists(); }
        openItem(i);
        if (pj::boolean(c, "live")) goLive(0);
        return ok();
    }
    if (cmd == "song") {
        if (!findSong(pj::str(c, "id"))) return fail("That song is gone.");
        openSong(pj::str(c, "id"));
        if (pj::boolean(c, "live")) goLive(0);
        return ok();
    }
    if (cmd == "playlist") {
        const QString id = pj::str(c, "id");
        if (!pj::findById(pj::at(st(), "playlists"), ss(id))) return fail("That playlist is gone.");
        plId_ = id;
        st()["currentPlaylist"] = ss(id);
        itemIdx_ = -1;
        view_ = "playlist";
        saveSoon();
        renderLibraries();
        renderPlaylists();
        renderItems();
        if (continuousOn()) renderSlides();
        return ok();
    }
    if (cmd == "addToPlaylist") {
        if (!cur_.on) return fail("Open something first.");
        if (itemIdx_ >= 0 && !cur_.itemId.isEmpty()) return fail("It is already in the playlist.");
        addCurToPlaylist();
        return ok();
    }
    if (cmd == "bibleSelect") {
        const QString id = pj::str(c, "id");
        bool found = false;
        for (const BibleInfo &bi : bibleLib_.list()) if (bi.id == id) found = true;
        if (!found) return fail("That Bible is not installed.");
        S()["defaultBible"] = ss(id);
        saveSoon();
        loadBible(id);
        return ok();
    }
    if (!bible_ && (cmd == "chapter" || cmd == "verse" || cmd == "bibleRef" || cmd == "bibleSearch")) return fail("No Bible loaded.");
    if (cmd == "chapter") {
        const int b = pj::integer(c, "book", -1), ch = pj::integer(c, "chapter");
        if (b < 0 || b >= int(bible_->books.size()) || ch < 1 || ch > bible_->chapterCount(b)) return fail("No such chapter.");
        showChapter(b, ch);
        Json verses = Json::array();
        for (const QString &v : bible_->books[b].chapters[ch - 1]) verses.push_back(ss(v));
        return ok({{"verses", verses}});
    }
    if (cmd == "verse") {
        const int b = pj::integer(c, "book", -1), ch = pj::integer(c, "chapter"), v = pj::integer(c, "verse");
        if (b < 0 || b >= int(bible_->books.size()) || !bible_->verse(b, ch, v)) return fail("No such verse.");
        openPassage(b, ch, v, v);
        goLive(0);
        return ok({{"label", ss(cur_.title)}});
    }
    if (cmd == "bibleRef") {
        const QString q = pj::str(c, "q").trimmed();
        BibleRef::Ref ref;
        if (q.isEmpty() || !q.contains(QRegularExpression("\\d")) || !BibleRef::parse(q, ref) || ref.book < 0 || ref.book >= int(bible_->books.size()))
            return Json{{"ok", false}, {"code", "notRef"}, {"error", "Not a reference"}};
        const auto &bk = bible_->books[ref.book];
        if (ref.chapter > int(bk.chapters.size())) return fail(QString("%1 has %2 chapters.").arg(bk.name).arg(bk.chapters.size()));
        const int len = bible_->verseCount(ref.book, ref.chapter);
        const int s = ref.start ? std::min(ref.start, len) : 0, e = ref.start ? std::min(ref.end ? ref.end : ref.start, len) : 0;
        openPassage(ref.book, ref.chapter, s, e);
        goLive(0);
        return ok({{"label", ss(cur_.title)}});
    }
    if (cmd == "bibleSearch") {
        const int limit = std::clamp(pj::integer(c, "limit", 150), 1, 500);
        SearchResult r = searchBible(*bible_, pj::str(c, "q"), limit);
        Json results = Json::array();
        for (const SearchHit &h : r.hits) {
            const QString *txt = bible_->verse(h.book, h.chapter, h.verse);
            results.push_back({{"book", h.book}, {"chapter", h.chapter}, {"verse", h.verse},
                               {"ref", ss(QString("%1 %2:%3").arg(bible_->books[h.book].name).arg(h.chapter).arg(h.verse))}, {"text", txt ? ss(*txt) : ""}});
        }
        return ok({{"results", results}, {"total", r.total}});
    }
    if (cmd == "media") {
        Json *f = nullptr;
        Json *m = findMediaFile(pj::str(c, "file"), &f);
        if (!m || !f || pj::str(*f, "id") != pj::str(c, "folder")) return fail("That file is gone.");
        triggerMedia(*m, *f);
        return ok();
    }
    if (cmd == "mediaCtl") {
        if (!media_.is_object()) return fail("No media live");
        engine_->control(pj::str(c, "action"));
        return ok();
    }
    if (cmd == "macro") {
        const Json *m = pj::findById(pj::at(st(), "macros"), ss(pj::str(c, "id")));
        if (!m) return fail("That macro is gone.");
        const Json copy = *m;
        runMacro(copy);
        return ok();
    }
    if (cmd == "timer") {
        const QString id = pj::str(c, "id");
        Json *tm = pj::findById(pj::arr(st(), "timers"), ss(id));
        if (!tm) return fail("That timer is gone.");
        const QString a = pj::str(c, "action");
        if (a == "toggle") { if (pj::boolean(*tm, "running")) timerStop(*tm); else timerStart(*tm); }
        else if (a == "start") { if (!pj::boolean(*tm, "running")) timerStart(*tm); }
        else if (a == "stop") { if (pj::boolean(*tm, "running")) timerStop(*tm); }
        else if (a == "restart") { timerReset(*tm); timerStart(*tm); }
        else if (a == "reset") timerReset(*tm);
        else if (a == "stage") {
            st()["stageTimerId"] = pj::str(st(), "stageTimerId") == id ? Json() : Json(ss(id));
            saveSoon();
            sendStage();
            renderTimers();
        }
        return ok();
    }
    if (cmd == "message") { showMessage(pj::str(c, "text"), pj::boolean(c, "flash")); return ok(); }
    if (cmd == "messageHide") { hideMessage(); return ok(); }
    if (cmd == "stageLayout") {
        const QString l = pj::str(c, "layout");
        bool known = false;
        for (const auto &[k, n] : allLayouts()) if (k == l) known = true;
        if (!known) return fail("Unknown layout");
        setStageLayout(pj::str(c, "screen", "all"), l);
        return ok();
    }
    if (cmd == "screen") {
        setGroup(pj::str(c, "group") == "stage" ? "stage" : "audience", pj::boolean(c, "on"));
        return ok();
    }
    return fail(QString::fromUtf8("Pillar doesn't know “%1”. Update Pillar.").arg(cmd));
}
