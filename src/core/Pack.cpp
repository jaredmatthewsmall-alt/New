#include "Pack.h"

#include "Zip.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace Pack {

namespace {

const char *kPrefix = "pillarpack:";

bool isFilePath(const QString &s) {
    if (s.size() < 4 || s.size() > 1024 || s.contains('\n')) return false;
    const bool abs = s.startsWith('/') || (s.size() > 2 && s[1] == ':' && (s[2] == '/' || s[2] == '\\')) || s.startsWith("\\\\");
    if (!abs) return false;
    const QFileInfo fi(s);
    return fi.isFile();
}

void walkStrings(const Json &j, const std::function<void(const std::string &key, const QString &)> &fn, const std::string &key = {}) {
    if (j.is_string()) fn(key, qs(j));
    else if (j.is_object()) for (auto it = j.begin(); it != j.end(); ++it) walkStrings(it.value(), fn, it.key());
    else if (j.is_array()) for (const auto &x : j) walkStrings(x, fn, key);
}

void mapStrings(Json &j, const std::function<QString(const QString &)> &fn) {
    if (j.is_string()) {
        const QString a = qs(j), b = fn(a);
        if (a != b) j = ss(b);
    } else if (j.is_object() || j.is_array()) {
        for (auto &x : j) mapStrings(x, fn);
    }
}

QString replaceAll(const QString &s, const QHash<QString, QString> &map) {
    QString out = s;
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        if (out.contains(it.key())) out.replace(it.key(), it.value());
    return out;
}

QStringList themeIdsUsed(const Json &x) {
    QStringList ids;
    auto add = [&ids](const QString &ref) {
        const QString t = ref.section('/', 0, 0);
        if (!t.isEmpty() && !ids.contains(t)) ids << t;
    };
    add(pj::str(x, "themeRef"));
    for (const auto &v : pj::at(x, "slideThemes")) if (v.is_string()) add(qs(v));
    return ids;
}

QString safeName(QString n) {
    n.replace(QRegularExpression("[^A-Za-z0-9._ -]"), "_");
    return n.left(80);
}

}  // namespace

QStringList mediaPaths(const Json &j) {
    QStringList out;
    static const QRegularExpression mediaLine(R"(^\s*@media\s+(.+?)\s*$)", QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
    walkStrings(j, [&out](const std::string &, const QString &s) {
        if (isFilePath(s)) {
            if (!out.contains(s)) out << s;
            return;
        }
        if (!s.contains("@media", Qt::CaseInsensitive)) return;
        auto it = mediaLine.globalMatch(s);
        while (it.hasNext()) {
            const QString p = it.next().captured(1);
            if (isFilePath(p) && !out.contains(p)) out << p;
        }
    });
    return out;
}

QStringList fontFamilies(const Json &j) {
    QStringList out;
    walkStrings(j, [&out](const std::string &key, const QString &s) {
        if (key == "font" && !s.trimmed().isEmpty() && !out.contains(s.trimmed())) out << s.trimmed();
    });
    return out;
}

bool isPack(const QString &file) { return file.endsWith(".pillarpack", Qt::CaseInsensitive); }

WriteResult write(const QString &file, const Json &store, const Selection &sel, const std::function<QString(const QString &)> &fontFile) {
    WriteResult r;
    Json songs = Json::array(), pres = Json::array(), libs = Json::array(), themes = Json::array();
    QStringList themeIds = sel.themes;
    for (const auto &s : pj::at(store, "songs"))
        if (sel.songs.contains(pj::str(s, "id"))) {
            songs.push_back(s);
            for (const QString &t : themeIdsUsed(s)) if (!themeIds.contains(t)) themeIds << t;
        }
    QSet<QString> libIds;
    for (const auto &p : pj::at(store, "presentations"))
        if (sel.presentations.contains(pj::str(p, "id"))) {
            pres.push_back(p);
            libIds.insert(pj::str(p, "libId"));
            for (const QString &t : themeIdsUsed(p)) if (!themeIds.contains(t)) themeIds << t;
        }
    for (const auto &l : pj::at(store, "libraries")) if (libIds.contains(pj::str(l, "id"))) libs.push_back(l);
    for (const auto &t : pj::at(store, "themes")) if (themeIds.contains(pj::str(t, "id"))) themes.push_back(t);
    if (songs.empty() && pres.empty() && themes.empty()) { r.error = "Nothing to export."; return r; }

    Json m = {{"app", "Pillar"}, {"kind", "pillar-pack"}, {"version", 1}, {"songs", songs}, {"presentations", pres}, {"libraries", libs}, {"themes", themes}};

    // media: media/<short hash>-<name>, and the paths in the songs/themes point at it
    QHash<QString, QString> toPack;
    QStringList used = mediaPaths(m);
    for (const QString &p : used) {
        const QString h = QString::fromLatin1(QCryptographicHash::hash(p.toUtf8(), QCryptographicHash::Sha1).toHex().left(8));
        toPack.insert(p, "media/" + h + "-" + safeName(QFileInfo(p).fileName()));
    }
    // longest first, so a path that contains another is replaced whole
    QStringList keys = toPack.keys();
    std::sort(keys.begin(), keys.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const char *k : {"songs", "presentations", "themes"})
        mapStrings(m[k], [&](const QString &s) {
            QString out = s;
            for (const QString &p : keys) if (out.contains(p)) out.replace(p, kPrefix + toPack.value(p));
            return out;
        });
    // fonts
    Json fonts = Json::array();
    QHash<QString, QString> fontFiles;   // in the pack -> on disk
    if (fontFile)
        for (const QString &fam : fontFamilies(m)) {
            const QString f = fontFile(fam);
            if (f.isEmpty()) continue;
            const QString name = "fonts/" + safeName(QFileInfo(f).fileName());
            if (fontFiles.contains(name)) continue;
            fontFiles.insert(name, f);
            fonts.push_back(ss(name));
        }
    m["fonts"] = fonts;

    ZipWriter z(file);
    if (!z.isOpen()) { r.error = z.error(); return r; }
    z.addData("pillar.json", QByteArray::fromStdString(m.dump(1)));
    for (auto it = toPack.cbegin(); it != toPack.cend(); ++it) {
        if (z.addFile(it.value(), it.key())) ++r.media;
        else r.missing << it.key();
    }
    for (auto it = fontFiles.cbegin(); it != fontFiles.cend(); ++it)
        if (z.addFile(it.key(), it.value())) ++r.fonts;
    if (!z.close()) { r.error = z.error(); return r; }
    r.ok = true;
    r.songs = int(songs.size());
    r.presentations = int(pres.size());
    r.themes = int(themes.size());
    return r;
}

ReadResult read(const QString &file, const QString &dir) {
    ReadResult r;
    ZipReader z(file);
    if (!z.isOpen()) { r.error = z.error().isEmpty() ? QString("This isn't a Pillar file.") : z.error(); return r; }
    const ZipReader::Entry *man = nullptr;
    for (const auto &e : z.entries()) if (e.name == "pillar.json") man = &e;
    if (!man) { r.error = "This isn't a Pillar file."; return r; }
    Json m = Json::parse(z.read(*man).toStdString(), nullptr, false);
    if (!m.is_object() || pj::str(m, "kind") != "pillar-pack") { r.error = "This isn't a Pillar file."; return r; }
    if (pj::num(m, "version", 1) > 1) { r.error = "This file was made by a newer Pillar. Update Pillar to open it."; return r; }
    QDir().mkpath(dir);
    const QString root = QDir::cleanPath(QDir(dir).absolutePath());
    QHash<QString, QString> where;   // pillarpack:media/x -> unpacked path
    for (const auto &e : z.entries()) {
        if (e.isDir() || !(e.name.startsWith("media/") || e.name.startsWith("fonts/"))) continue;
        const QString rel = QFileInfo(e.name).fileName();
        if (rel.isEmpty() || rel.startsWith('.')) continue;
        const QString sub = e.name.startsWith("fonts/") ? "fonts" : "media";
        QDir().mkpath(root + "/" + sub);
        const QString path = root + "/" + sub + "/" + rel;
        QFile out(path);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || !z.extract(e, &out)) continue;
        out.close();
        if (sub == "fonts") r.fonts << path;
        else where.insert(kPrefix + e.name, path);
    }
    for (const char *k : {"songs", "presentations", "themes"}) {
        if (!pj::at(m, k).is_array()) m[k] = Json::array();
        mapStrings(m[k], [&](const QString &s) { return s.contains(kPrefix) ? replaceAll(s, where) : s; });
    }
    if (!pj::at(m, "libraries").is_array()) m["libraries"] = Json::array();
    r.manifest = m;
    r.ok = true;
    return r;
}

MergeResult merge(Json &store, const Json &manifest, const Selection &sel, Clash clash) {
    MergeResult r;
    auto sameText = [](const QString &a, const QString &b) { return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0; };
    // the ones already there: same id, else same title/name
    auto findExisting = [&](Json &arr, const Json &x, const char *nameKey) -> Json * {
        if (Json *byId = pj::findById(arr, pj::str(x, "id").toStdString())) return byId;
        for (auto &y : arr) if (sameText(pj::str(y, nameKey), pj::str(x, nameKey))) return &y;
        return nullptr;
    };
    auto uniqueName = [&](const Json &arr, const char *nameKey, const QString &name) {
        auto taken = [&](const QString &n) {
            for (const auto &y : arr) if (sameText(pj::str(y, nameKey), n)) return true;
            return false;
        };
        if (!taken(name)) return name;
        for (int k = 2;; ++k) if (!taken(QString("%1 (%2)").arg(name).arg(k))) return QString("%1 (%2)").arg(name).arg(k);
    };

    // themes first: songs and presentations name them
    QHash<QString, QString> themeMap;   // id in the pack -> id in the library
    Json &themes = pj::arr(store, "themes");
    QStringList themeIds = sel.themes;
    for (const char *k : {"songs", "presentations"})
        for (const auto &x : pj::at(manifest, k))
            if ((k[0] == 's' ? sel.songs : sel.presentations).contains(pj::str(x, "id")))
                for (const QString &t : themeIdsUsed(x)) if (!themeIds.contains(t)) themeIds << t;
    for (const auto &t : pj::at(manifest, "themes")) {
        const QString id = pj::str(t, "id");
        if (!themeIds.contains(id)) continue;
        Json *have = findExisting(themes, t, "name");
        const bool asked = sel.themes.contains(id);
        if (have && (clash == Clash::Skip || !asked)) {   // a theme that came only because a song uses it: use the one already here
            themeMap.insert(id, pj::str(*have, "id"));
            if (asked) ++r.skipped;
            continue;
        }
        if (have && clash == Clash::Replace) {
            const std::string keepId = pj::str(*have, "id").toStdString();
            *have = t;
            (*have)["id"] = keepId;
            themeMap.insert(id, qs(keepId));
            r.themeIds << qs(keepId);
            ++r.replaced;
            continue;
        }
        Json c = t;
        if (pj::findById(themes, id.toStdString())) c["id"] = uid();
        c["name"] = ss(uniqueName(themes, "name", pj::str(t, "name")));
        themeMap.insert(id, pj::str(c, "id"));
        r.themeIds << pj::str(c, "id");
        themes.push_back(c);
        ++r.themes;
    }
    auto remapThemes = [&](Json &x) {
        auto fix = [&](const QString &ref) {
            const QString t = ref.section('/', 0, 0);
            return themeMap.contains(t) ? themeMap.value(t) + ref.mid(t.size()) : ref;
        };
        if (!pj::str(x, "themeRef").isEmpty()) x["themeRef"] = ss(fix(pj::str(x, "themeRef")));
        if (pj::at(x, "slideThemes").is_object())
            for (auto &v : x["slideThemes"]) if (v.is_string()) v = ss(fix(qs(v)));
    };

    // libraries for presentations
    QHash<QString, QString> libMap;
    Json &libs = pj::arr(store, "libraries");
    for (const auto &l : pj::at(manifest, "libraries")) {
        Json *have = findExisting(libs, l, "name");
        if (have) libMap.insert(pj::str(l, "id"), pj::str(*have, "id"));
    }
    auto libFor = [&](const QString &packLib) {
        if (libMap.contains(packLib)) return libMap.value(packLib);
        for (const auto &l : pj::at(manifest, "libraries"))
            if (pj::str(l, "id") == packLib) {
                Json c = l;
                if (pj::findById(libs, packLib.toStdString())) c["id"] = uid();
                libs.push_back(c);
                libMap.insert(packLib, pj::str(c, "id"));
                return pj::str(c, "id");
            }
        // none named: the first library, or a new "Imported" one
        if (libs.empty()) libs.push_back({{"id", uid()}, {"name", "Imported"}});
        return pj::str(libs[0], "id");
    };

    auto take = [&](const char *kind, const QStringList &ids, QStringList &outIds, int &count) {
        Json &arr = pj::arr(store, kind);
        for (const auto &x : pj::at(manifest, kind)) {
            const QString id = pj::str(x, "id");
            if (!ids.contains(id)) continue;
            Json c = x;
            remapThemes(c);
            if (kind[0] == 'p') c["libId"] = ss(libFor(pj::str(x, "libId")));
            Json *have = findExisting(arr, x, "title");
            if (have && clash == Clash::Skip) { ++r.skipped; continue; }
            if (have && clash == Clash::Replace) {
                c["id"] = pj::at(*have, "id");
                *have = c;
                outIds << pj::str(c, "id");
                ++r.replaced;
                continue;
            }
            if (pj::findById(arr, id.toStdString())) c["id"] = uid();
            if (have) c["title"] = ss(uniqueName(arr, "title", pj::str(x, "title")));
            outIds << pj::str(c, "id");
            arr.push_back(c);
            ++count;
        }
    };
    take("songs", sel.songs, r.songIds, r.songs);
    take("presentations", sel.presentations, r.presIds, r.presentations);
    return r;
}

}  // namespace Pack
