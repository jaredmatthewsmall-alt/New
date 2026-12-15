#include "ProPresenter.h"

#include "Zip.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

#include <cctype>
#include <functional>

namespace ProPresenter {

// ===================================================================== protocol buffers (wire format)
namespace {

class Pb {
public:
    Pb() = default;
    explicit Pb(QByteArrayView d) : d_(d) {}

    struct Field {
        int num = 0, wt = 0;
        quint64 v = 0;
        QByteArrayView b;
    };

    // The whole buffer is well-formed fields (no groups, nothing cut off)
    bool wellFormed() const {
        qsizetype pos = 0;
        Field f;
        while (pos < d_.size())
            if (!next(pos, f)) return false;
        return true;
    }
    void each(int num, const std::function<void(const Field &)> &fn) const {
        qsizetype pos = 0;
        Field f;
        while (pos < d_.size() && next(pos, f))
            if (f.num == num) fn(f);
    }
    QList<Pb> msgs(int num) const {
        QList<Pb> out;
        each(num, [&](const Field &f) { if (f.wt == 2) out << Pb(f.b); });
        return out;
    }
    bool has(int num) const {
        bool h = false;
        each(num, [&](const Field &) { h = true; });
        return h;
    }
    QByteArrayView bytes(int num) const {
        QByteArrayView b;
        each(num, [&](const Field &f) { if (f.wt == 2) b = f.b; });
        return b;
    }
    Pb msg(int num) const { return Pb(bytes(num)); }
    QString str(int num) const { return QString::fromUtf8(bytes(num)); }
    quint64 num(int n) const {
        quint64 v = 0;
        each(n, [&](const Field &f) { if (f.wt == 0) v = f.v; });
        return v;
    }
    bool empty() const { return d_.isEmpty(); }

private:
    bool varint(qsizetype &pos, quint64 &v) const {
        v = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (pos >= d_.size()) return false;
            const uchar c = uchar(d_[pos++]);
            v |= quint64(c & 0x7f) << shift;
            if (!(c & 0x80)) return true;
        }
        return false;
    }
    bool next(qsizetype &pos, Field &f) const {
        quint64 key;
        if (!varint(pos, key)) return false;
        f.num = int(key >> 3);
        f.wt = int(key & 7);
        if (f.num <= 0) return false;
        switch (f.wt) {
        case 0: return varint(pos, f.v);
        case 1: if (pos + 8 > d_.size()) return false; pos += 8; return true;
        case 5: if (pos + 4 > d_.size()) return false; pos += 4; return true;
        case 2: {
            quint64 len;
            if (!varint(pos, len) || len > quint64(d_.size() - pos)) return false;
            f.b = d_.sliced(pos, qsizetype(len));
            pos += qsizetype(len);
            return true;
        }
        default: return false;   // groups (3, 4) are not used by ProPresenter
        }
    }
    QByteArrayView d_;
};

// Field numbers (rv.data.*)
namespace F {
enum Presentation { P_AppInfo = 1, P_Uuid = 2, P_Name = 3, P_Category = 6, P_Notes = 7, P_SelectedArr = 10, P_Arrangements = 11, P_CueGroups = 12, P_Cues = 13, P_Ccli = 14 };
enum Ccli { C_Author = 1, C_Artist = 2, C_Title = 3, C_Publisher = 4, C_Year = 5, C_Number = 6 };
enum Arrangement { A_Uuid = 1, A_Name = 2, A_Groups = 3 };
enum CueGroup { G_Group = 1, G_Cues = 2 };
enum Group { Gr_Uuid = 1, Gr_Name = 2 };
enum Cue { Q_Uuid = 1, Q_Name = 2, Q_Actions = 10 };
enum Action { Ac_Label = 3, Ac_Type = 9, Ac_Media = 20, Ac_Slide = 23 };
enum ActionType { T_Media = 2, T_Slide = 11, T_Foreground = 12, T_Background = 13 };
enum MediaType { M_Element = 5 };
enum Media { Me_Url = 2 };
enum Url { U_Absolute = 1, U_Relative = 2, U_Local = 4 };
enum Local { L_Root = 1, L_Path = 2 };
enum SlideType { S_Presentation = 2 };
enum PresSlide { PS_Base = 1, PS_Notes = 2 };
enum Notes { N_Rtf = 1 };
enum Slide { Sl_Elements = 1 };
enum SlideElement { SE_Element = 1 };
enum Element { E_Name = 2, E_Fill = 9, E_Text = 13, E_Hidden = 16 };
enum Fill { Fi_Media = 3, Fi_Enable = 4 };
enum Text { Tx_Rtf = 5 };
}  // namespace F

QString uuidOf(const Pb &m, int field) { return m.msg(field).str(1); }

}  // namespace

// ===================================================================== RTF and XAML text
namespace {
QChar cp1252(uchar b) {
    static const ushort high[32] = {0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f,
                                    0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178};
    return b >= 0x80 && b < 0xa0 ? QChar(high[b - 0x80]) : QChar(b);
}

QString tidyLines(const QString &s) {
    QStringList lines = s.split('\n');
    for (QString &l : lines) l = l.trimmed();
    QString out = lines.join('\n');
    while (out.startsWith('\n')) out.remove(0, 1);
    while (out.endsWith('\n')) out.chop(1);
    return out;
}
}  // namespace

QString rtfToText(const QByteArray &rtfIn) {
    if (!rtfIn.trimmed().startsWith("{\\rtf")) return tidyLines(QString::fromUtf8(rtfIn));   // already plain
    const QByteArray &s = rtfIn;
    const qsizetype n = s.size();
    QString out;
    int depth = 0, skipAt = -1;
    QList<int> ucStack{1};
    static const QList<QByteArray> skipWords = {"fonttbl", "colortbl", "stylesheet", "info", "pict", "listtable", "listoverridetable", "generator", "header",
                                                "footer", "themedata", "colorschememapping", "latentstyles", "datastore", "xmlnstbl", "rsidtbl"};
    qsizetype i = 0;
    auto skipFallback = [&](qsizetype at, int count) {   // after \uN: `count` characters that stand in for it
        while (count-- > 0 && at < n) {
            if (s[at] == '\\' && at + 1 < n && s[at + 1] == '\'') at += 4;
            else if (s[at] == '\\' || s[at] == '{' || s[at] == '}') break;
            else ++at;
        }
        return at;
    };
    while (i < n) {
        const char ch = s[i];
        if (ch == '{') {
            ++depth;
            ucStack.push_back(ucStack.back());
            if (skipAt < 0) {
                if (s.mid(i, 3) == "{\\*") skipAt = depth;
                else if (i + 1 < n && s[i + 1] == '\\') {
                    qsizetype j = i + 2;
                    while (j < n && std::isalpha(uchar(s[j]))) ++j;
                    if (skipWords.contains(s.mid(i + 2, j - i - 2))) skipAt = depth;
                }
            }
            ++i;
            continue;
        }
        if (ch == '}') {
            if (skipAt == depth) skipAt = -1;
            --depth;
            if (ucStack.size() > 1) ucStack.pop_back();
            ++i;
            continue;
        }
        if (ch == '\\') {
            if (i + 1 >= n) break;
            const char nx = s[i + 1];
            if (std::isalpha(uchar(nx))) {
                qsizetype j = i + 1;
                while (j < n && std::isalpha(uchar(s[j]))) ++j;
                const QByteArray word = s.mid(i + 1, j - i - 1);
                qsizetype k = j;
                if (k < n && s[k] == '-') ++k;
                while (k < n && std::isdigit(uchar(s[k]))) ++k;
                const bool hasArg = k > j && !(k == j + 1 && s[j] == '-');
                const long arg = hasArg ? s.mid(j, k - j).toLong() : 0;
                if (!hasArg) k = j;
                if (k < n && s[k] == ' ') ++k;
                i = k;
                if (word == "uc" && hasArg) { ucStack.back() = int(arg); continue; }
                if (skipAt >= 0) continue;
                if (word == "par" || word == "line" || word == "sect" || word == "page") out += '\n';
                else if (word == "tab") out += '\t';
                else if (word == "emdash") out += QChar(0x2014);
                else if (word == "endash") out += QChar(0x2013);
                else if (word == "lquote") out += QChar(0x2018);
                else if (word == "rquote") out += QChar(0x2019);
                else if (word == "ldblquote") out += QChar(0x201c);
                else if (word == "rdblquote") out += QChar(0x201d);
                else if (word == "bullet") out += QChar(0x2022);
                else if (word == "u" && hasArg) {
                    out += QChar(ushort(arg < 0 ? arg + 65536 : arg));
                    i = skipFallback(i, ucStack.back());
                }
                continue;
            }
            if (nx == '\'') {
                if (skipAt < 0 && i + 3 < n + 0) {
                    bool ok = false;
                    const int v = s.mid(i + 2, 2).toInt(&ok, 16);
                    if (ok) out += cp1252(uchar(v));
                }
                i += 4;
                continue;
            }
            if (skipAt < 0) {
                if (nx == '\n' || nx == '\r') out += '\n';
                else if (nx == '\\' || nx == '{' || nx == '}') out += QChar(nx);
                else if (nx == '~') out += QChar(0xa0);
                else if (nx == '_') out += QChar(0x2011);
            }
            i += 2;
            continue;
        }
        if (ch != '\r' && ch != '\n' && skipAt < 0) {
            // bytes outside escapes: UTF-8 from some writers
            if (uchar(ch) >= 0x80) {
                qsizetype j = i;
                while (j < n && uchar(s[j]) >= 0x80) ++j;
                out += QString::fromUtf8(s.mid(i, j - i));
                i = j;
                continue;
            }
            out += QChar(ch);
        }
        ++i;
    }
    out.replace(QChar(0x2028), '\n').replace(QChar(0x2029), '\n');
    return tidyLines(out);
}

QString flowToText(const QString &xaml) {
    QXmlStreamReader x(xaml);
    QString out;
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement()) {
            const auto name = x.name();
            if (name == QLatin1String("Run")) {
                const auto a = x.attributes();
                if (a.hasAttribute("Text")) out += a.value("Text").toString();
                else out += x.readElementText(QXmlStreamReader::IncludeChildElements);
            } else if (name == QLatin1String("LineBreak")) out += '\n';
        } else if (x.isEndElement() && x.name() == QLatin1String("Paragraph")) out += '\n';
    }
    return tidyLines(out);
}

// ===================================================================== building Pillar text
namespace {

struct PSlide {
    QStringList texts;
    QString notes, media;
};
struct PGroup {
    QString id, name;
    QList<PSlide> slides;
};
struct Arr {
    QString id, name;
    QStringList groupIds;
};

QString localPath(const QString &src) {
    if (src.isEmpty()) return {};
    if (src.startsWith("file:", Qt::CaseInsensitive)) {
        QUrl u(src);
        QString p = u.toLocalFile();
        if (p.isEmpty()) p = QUrl::fromPercentEncoding(src.mid(src.indexOf(':') + 1).toUtf8());
        // "file:///C:/x" can come back as "/C:/x" on other systems
        if (p.size() > 3 && p[0] == '/' && p[2] == ':') p.remove(0, 1);
        return p;
    }
    if (src.contains("://")) return {};   // web addresses, devices
    return src;
}

class MediaFinder {
public:
    explicit MediaFinder(QStringList dirs) : dirs_(std::move(dirs)) {}
    // The picture/video on this computer: where the document says, else a file of the same name
    // in one of the folders (and their subfolders, a few levels down)
    QString find(const QStringList &candidates) {
        for (const QString &c : candidates)
            if (!c.isEmpty() && QFileInfo(c).isFile()) return QDir::cleanPath(c);
        for (const QString &c : candidates) {
            const QString name = QFileInfo(QString(c).replace('\\', '/')).fileName();
            if (name.isEmpty()) continue;
            if (!indexed_) index();
            const auto it = byName_.constFind(name.toLower());
            if (it != byName_.constEnd()) return it.value();
        }
        return {};
    }

private:
    void index() {
        indexed_ = true;
        int seen = 0;
        for (const QString &d : dirs_) {
            if (d.isEmpty() || !QFileInfo(d).isDir()) continue;
            QDirIterator it(d, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (it.hasNext() && seen < 20000) {
                const QString p = it.next();
                ++seen;
                const QString key = it.fileName().toLower();
                if (!byName_.contains(key)) byName_.insert(key, p);
            }
        }
    }
    QStringList dirs_;
    bool indexed_ = false;
    QHash<QString, QString> byName_;
};

QString cleanSlideText(QString t) {
    t.remove('\r');
    QStringList out;
    for (QString l : t.split('\n')) {
        l = l.trimmed();
        if (l.isEmpty()) continue;   // a blank line would start a new slide
        // lines Pillar would read as commands are kept as words
        if (l.startsWith('@') || l.startsWith("//")) l.prepend(QChar(0x200b));
        static const QRegularExpression bracket(R"(^\[[^\]]*\]$)");
        if (bracket.match(l).hasMatch()) l.prepend(QChar(0x200b));
        out << l;
    }
    return out.join('\n');
}

void finish(const QList<PGroup> &groups, const QList<Arr> &arrs, const QString &selectedArr, Document *d) {
    QStringList blocks;
    int media = 0, slides = 0;
    QHash<QString, QString> nameOf;
    QStringList natural;
    for (const PGroup &g : groups) {
        const QString label = g.name.trimmed();
        nameOf.insert(g.id, label);
        if (!label.isEmpty()) natural << label;
        bool first = true;
        for (const PSlide &s : g.slides) {
            QStringList lines;
            if (first && !label.isEmpty()) lines << "[" + QString(label).remove('[').remove(']') + "]";
            first = false;
            QStringList texts;
            for (const QString &t : s.texts) {
                const QString c = cleanSlideText(t);
                if (!c.isEmpty()) texts << c;
            }
            if (!texts.isEmpty()) lines << texts.join('\n');
            if (!s.media.isEmpty()) { lines << "@media " + s.media; ++media; }
            for (const QString &n : s.notes.split('\n', Qt::SkipEmptyParts))
                if (!n.trimmed().isEmpty()) lines << "// " + n.trimmed();
            if (texts.isEmpty() && s.media.isEmpty()) lines << "@blank";
            blocks << lines.join('\n');
            ++slides;
        }
    }
    d->text = blocks.join("\n\n");
    d->slides = slides;
    d->media = media;
    d->song = media == 0;
    // the arrangement ProPresenter has chosen, when it isn't simply the groups in order
    for (const Arr &a : arrs) {
        if (a.id != selectedArr || selectedArr.isEmpty()) continue;
        QStringList order;
        for (const QString &id : a.groupIds) {
            const QString nm = nameOf.value(id);
            if (!nm.isEmpty()) order << nm;
        }
        if (!order.isEmpty() && order != natural) d->arrangement = order.join(", ");
    }
}

// ------------------------------------------------------------------ ProPresenter 7
QString urlToPath(const Pb &url, QStringList *candidates) {
    const QString abs = localPath(url.str(F::U_Absolute));
    if (!abs.isEmpty()) *candidates << abs;
    const Pb local = url.msg(F::U_Local);
    const QString rel = local.str(F::L_Path);
    if (!rel.isEmpty()) {
        auto loc = [](QStandardPaths::StandardLocation l) { return QStandardPaths::writableLocation(l); };
        QString base;
        switch (int(local.num(F::L_Root))) {
        case 1: base = QDir::rootPath(); break;
        case 2: base = QDir::homePath(); break;
        case 3: base = loc(QStandardPaths::DocumentsLocation); break;
        case 4: base = loc(QStandardPaths::DownloadLocation); break;
        case 5: base = loc(QStandardPaths::MusicLocation); break;
        case 6: base = loc(QStandardPaths::PicturesLocation); break;
        case 7: base = loc(QStandardPaths::MoviesLocation); break;
        case 11: base = loc(QStandardPaths::DesktopLocation); break;
        case 10: base = loc(QStandardPaths::DocumentsLocation) + "/ProPresenter"; break;
        default: break;
        }
        if (!base.isEmpty()) *candidates << QDir(base).filePath(rel);
        *candidates << rel;
    }
    const QString relative = url.str(F::U_Relative);
    if (!relative.isEmpty()) *candidates << localPath(relative);
    return candidates->isEmpty() ? QString() : candidates->first();
}

bool readPro7(const QByteArray &data, Document *d, MediaFinder &finder, QString *error) {
    const Pb pres{QByteArrayView(data)};
    if (!pres.wellFormed()) { *error = "not a ProPresenter document"; return false; }
    d->title = pres.str(F::P_Name).trimmed();
    d->category = pres.str(F::P_Category);
    const Pb ccli = pres.msg(F::P_Ccli);
    d->author = ccli.str(F::C_Author).trimmed();
    if (d->author.isEmpty()) d->author = ccli.str(F::C_Artist).trimmed();
    if (d->title.isEmpty()) d->title = ccli.str(F::C_Title).trimmed();
    const QString publisher = ccli.str(F::C_Publisher).trimmed();
    const quint64 year = ccli.num(F::C_Year), number = ccli.num(F::C_Number);
    d->copyright = ((year ? QString::number(year) + " " : QString()) + publisher).trimmed();
    if (number) d->ccli = QString::number(number);

    QHash<QString, Pb> cues;
    for (const Pb &c : pres.msgs(F::P_Cues)) cues.insert(uuidOf(c, F::Q_Uuid), c);
    auto slideOf = [&](const Pb &cue) {
        PSlide s;
        QStringList mediaCandidates;
        for (const Pb &a : cue.msgs(F::Q_Actions)) {
            const int type = int(a.num(F::Ac_Type));
            if (a.has(F::Ac_Slide)) {
                const Pb ps = a.msg(F::Ac_Slide).msg(F::S_Presentation);
                for (const Pb &se : ps.msg(F::PS_Base).msgs(F::Sl_Elements)) {
                    const Pb el = se.msg(F::SE_Element);
                    if (el.num(F::E_Hidden)) continue;
                    const QByteArrayView rtf = el.msg(F::E_Text).bytes(F::Tx_Rtf);
                    if (!rtf.isEmpty()) s.texts << rtfToText(rtf.toByteArray());
                    const Pb fill = el.msg(F::E_Fill);
                    if (fill.num(F::Fi_Enable) && fill.has(F::Fi_Media) && mediaCandidates.isEmpty())
                        urlToPath(fill.msg(F::Fi_Media).msg(F::Me_Url), &mediaCandidates);
                }
                const QByteArrayView notes = ps.msg(F::PS_Notes).bytes(F::N_Rtf);
                if (!notes.isEmpty()) s.notes = rtfToText(notes.toByteArray());
            }
            if ((type == F::T_Media || type == F::T_Foreground || type == F::T_Background || a.has(F::Ac_Media)) && mediaCandidates.isEmpty())
                urlToPath(a.msg(F::Ac_Media).msg(F::M_Element).msg(F::Me_Url), &mediaCandidates);
        }
        if (!mediaCandidates.isEmpty()) {   // a picture/video that isn't on this computer is left out (the words stay)
            s.media = finder.find(mediaCandidates);
            if (s.media.isEmpty()) d->missingMedia << mediaCandidates.first();
        }
        return s;
    };

    QList<PGroup> groups;
    QSet<QString> used;
    for (const Pb &cg : pres.msgs(F::P_CueGroups)) {
        const Pb g = cg.msg(F::G_Group);
        PGroup pg{uuidOf(g, F::Gr_Uuid), g.str(F::Gr_Name), {}};
        for (const Pb &id : cg.msgs(F::G_Cues)) {
            const QString cid = id.str(1);
            const auto it = cues.constFind(cid);
            if (it == cues.constEnd()) continue;
            used.insert(cid);
            pg.slides << slideOf(it.value());
        }
        groups << pg;
    }
    // cues outside any group (rare): at the end
    PGroup rest;
    for (const Pb &c : pres.msgs(F::P_Cues))
        if (!used.contains(uuidOf(c, F::Q_Uuid))) rest.slides << slideOf(c);
    if (!rest.slides.isEmpty()) groups << rest;

    QList<Arr> arrs;
    for (const Pb &a : pres.msgs(F::P_Arrangements)) {
        Arr ar{uuidOf(a, F::A_Uuid), a.str(F::A_Name), {}};
        for (const Pb &g : a.msgs(F::A_Groups)) ar.groupIds << g.str(1);
        arrs << ar;
    }
    finish(groups, arrs, uuidOf(pres, F::P_SelectedArr), d);
    if (d->slides == 0 && d->title.isEmpty()) { *error = "not a ProPresenter document"; return false; }
    return true;
}

// ------------------------------------------------------------------ ProPresenter 6 and 5 (XML)
bool readPro6(const QByteArray &data, Document *d, MediaFinder &finder, QString *error) {
    QXmlStreamReader x(data);
    QList<PGroup> groups;
    QList<Arr> arrs;
    QString selected;
    PSlide *slide = nullptr;
    bool inText = false, inArr = false;
    QString plain, rtf, flow;
    QStringList ivars;   // rvXMLIvarName of the open elements
    auto b64 = [](const QString &v) { return QByteArray::fromBase64(v.trimmed().toLatin1()); };
    auto mediaFrom = [&](const QXmlStreamAttributes &a) {
        if (!slide || !slide->media.isEmpty()) return;
        for (const char *k : {"source", "filePath", "url"}) {
            const QString src = a.value(QLatin1String(k)).toString();
            if (src.isEmpty()) continue;
            const QString p = localPath(src);
            if (p.isEmpty()) continue;
            slide->media = finder.find({p});
            if (slide->media.isEmpty()) d->missingMedia << p;
            return;
        }
    };
    bool sawRoot = false;
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement()) {
            const QString name = x.name().toString();
            const auto a = x.attributes();
            ivars << a.value("rvXMLIvarName").toString();
            if (name == "RVPresentationDocument") {
                sawRoot = true;
                d->title = a.value("CCLISongTitle").toString().trimmed();
                d->author = a.value("CCLIAuthor").toString().trimmed();
                if (d->author.isEmpty()) d->author = a.value("CCLIArtistCredits").toString().trimmed();
                const QString year = a.value("CCLICopyrightYear").toString().trimmed();
                const QString info = a.value("CCLICopyrightInfo").toString().trimmed();
                const QString pub = a.value("CCLIPublisher").toString().trimmed();
                d->copyright = (year.isEmpty() || year == "0" ? info : year) + (pub.isEmpty() ? QString() : " " + pub);
                d->copyright = d->copyright.trimmed();
                const QString num = a.value("CCLISongNumber").toString().trimmed();
                if (!num.isEmpty() && num != "0") d->ccli = num;
                d->category = a.value("category").toString();
                selected = a.value("selectedArrangementID").toString();
            } else if (name == "RVSlideGrouping") {
                groups << PGroup{a.value("uuid").toString(), a.value("name").toString(), {}};
                slide = nullptr;
            } else if (name == "RVDisplaySlide") {
                if (groups.isEmpty()) groups << PGroup{};
                groups.last().slides << PSlide{};
                slide = &groups.last().slides.last();
                slide->notes = a.value("notes").toString();
                if (slide->notes.isEmpty()) slide->notes = QString();
            } else if (name == "RVTextElement" && slide) {
                inText = true;
                plain.clear();
                flow.clear();
                rtf = a.hasAttribute("RTFData") ? QString::fromLatin1(b64(a.value("RTFData").toString())) : QString();
            } else if (name == "NSString" && inText) {
                const QString iv = ivars.last();
                const QString v = x.readElementText();
                ivars.removeLast();
                if (iv == "PlainText") plain = QString::fromUtf8(b64(v));
                else if (iv == "RTFData") rtf = QString::fromLatin1(b64(v));
                else if (iv == "WinFlowData") flow = QString::fromUtf8(b64(v));
                continue;
            } else if ((name == "RVImageElement" || name == "RVVideoElement" || name == "RVMediaElement") && slide) {
                mediaFrom(a);
            } else if (name == "RVSongArrangement") {
                arrs << Arr{a.value("uuid").toString(), a.value("name").toString(), {}};
                inArr = true;
            } else if (name == "NSString" && inArr && ivars.size() >= 2 && ivars[ivars.size() - 2] == "groupIDs") {
                const QString v = x.readElementText().trimmed();
                ivars.removeLast();
                if (!v.isEmpty()) arrs.last().groupIds << v;
                continue;
            }
        } else if (x.isEndElement()) {
            const auto name = x.name();
            if (!ivars.isEmpty()) ivars.removeLast();
            if (name == QLatin1String("RVTextElement") && inText) {
                inText = false;
                QString t = plain.trimmed().isEmpty() ? QString() : tidyLines(QString(plain).remove('\r'));
                if (t.isEmpty() && !rtf.isEmpty()) t = rtfToText(rtf.toLatin1());
                if (t.isEmpty() && !flow.isEmpty()) t = flowToText(flow);
                if (slide && !t.isEmpty()) slide->texts << t;
            } else if (name == QLatin1String("RVDisplaySlide")) slide = nullptr;
            else if (name == QLatin1String("RVSongArrangement")) inArr = false;
        }
    }
    if (!sawRoot) { *error = "not a ProPresenter document"; return false; }
    if (x.hasError() && groups.isEmpty()) { *error = x.errorString(); return false; }
    finish(groups, arrs, selected, d);
    return true;
}

}  // namespace

// ===================================================================== public
Format detect(const QByteArray &data) {
    if (data.startsWith("PK\x03\x04")) return Format::Bundle;
    const QByteArray head = data.left(4096);
    if (head.contains("<RVPresentationDocument")) return Format::Pro6;
    if (data.isEmpty() || data.startsWith('{') || data.startsWith("\xef\xbb\xbf") || data.startsWith('<')) return Format::Unknown;
    const Pb p{QByteArrayView(data)};
    if (!p.wellFormed()) return Format::Unknown;
    // a ProPresenter presentation has a name, groups or slides, and its application info
    if ((p.has(F::P_Name) || p.has(F::P_CueGroups) || p.has(F::P_Cues)) && (p.has(F::P_AppInfo) || p.has(F::P_Uuid))) return Format::Pro7;
    return Format::Unknown;
}

bool read(const QByteArray &data, const QString &fileName, const QStringList &mediaDirs, Document *out, QString *error) {
    QString err;
    MediaFinder finder(mediaDirs);
    Document d;
    bool ok = false;
    switch (detect(data)) {
    case Format::Pro7: ok = readPro7(data, &d, finder, &err); break;
    case Format::Pro6: ok = readPro6(data, &d, finder, &err); break;
    default: err = "not a ProPresenter document"; break;
    }
    if (ok && d.title.isEmpty()) d.title = QFileInfo(fileName).completeBaseName();
    if (ok && d.title.isEmpty()) d.title = "ProPresenter";
    d.missingMedia.removeDuplicates();
    if (ok) *out = d;
    if (!ok && error) *error = err;
    return ok;
}

bool readBundle(const QString &path, const QString &unpackDir, QList<Document> *out, QString *error) {
    ZipReader zip(path);
    if (!zip.isOpen()) { if (error) *error = zip.error(); return false; }
    QDir().mkpath(unpackDir);
    const QStringList files = zip.extractAll(unpackDir);
    int found = 0;
    QString lastErr = "no ProPresenter document inside";
    for (const QString &f : files) {
        const QString ext = QFileInfo(f).suffix().toLower();
        if (ext != "pro" && ext != "pro6" && ext != "pro5" && ext != "pro4") continue;
        QFile file(f);
        if (!file.open(QIODevice::ReadOnly)) continue;
        Document d;
        if (read(file.readAll(), f, {unpackDir, QFileInfo(path).absolutePath()}, &d, &lastErr)) {
            *out << d;
            ++found;
        }
    }
    if (!found && error) *error = lastErr;
    return found > 0;
}

bool isProPresenterFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "probundle" || ext == "pro6" || ext == "pro5" || ext == "pro4") return true;
    if (ext != "pro") return false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > (256ll << 20)) return false;
    return detect(f.readAll()) != Format::Unknown;
}

bool readFile(const QString &path, const QString &unpackDir, QList<Document> *out, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (error) *error = f.errorString(); return false; }
    if (f.peek(4).startsWith("PK\x03\x04")) {
        f.close();
        return readBundle(path, unpackDir, out, error);
    }
    if (f.size() > (256ll << 20)) { if (error) *error = "file too large"; return false; }
    Document d;
    const QString dir = QFileInfo(path).absolutePath();
    const QStringList dirs = {dir, dir + "/Media", dir + "/media",
                              QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/ProPresenter/Media"};
    if (!read(f.readAll(), path, dirs, &d, error)) return false;
    *out << d;
    return true;
}

}  // namespace ProPresenter
