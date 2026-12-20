#include "Slides.h"

#include "Bible.h"
#include "BibleRef.h"
#include "Store.h"

#include <QRegularExpression>
#include <QSet>

Json Slide::renderPayload(int idx) const {
    Json p = {{"idx", idx}, {"text", ss(text)}};
    if (boxes.is_array() && !boxes.empty()) {
        p["boxes"] = boxes;
        if (text.isEmpty()) p["text"] = " ";   // a slide of only text boxes (a prayer list) still shows
        // a picture or video slide with text boxes on it: just the boxes, over the picture
        if (text.isEmpty() && hasMedia()) p["boxesOnly"] = true;
    }
    if (canvas && text.isEmpty()) {   // its own shapes, pictures and text boxes, without an empty words box
        p["text"] = " ";
        p["noMain"] = true;
    }
    if (!parts.empty()) {
        Json a = Json::array();
        for (auto &pt : parts) a.push_back({{"n", pt.n}, {"text", ss(pt.text)}});
        p["parts"] = a;
    }
    p["showNumbers"] = showNumbers;
    if (!reference.isEmpty()) p["reference"] = ss(reference);
    if (!lang.isEmpty()) p["lang"] = ss(lang);
    return p;
}

namespace Slides {

Json mediaForPath(const QString &path, bool behindText) {
    const Json *lib = nullptr;
    for (const auto &f : pj::arr(store().data, "media"))
        for (const auto &m : pj::at(f, "files"))
            if (pj::str(m, "path") == path) { lib = &m; break; }
    return {{"id", lib ? pj::at(*lib, "id") : Json(ss("p:" + path))},
            {"path", ss(path)},
            {"type", isVideoPath(path) ? "video" : "image"},
            {"name", lib ? ss(pj::str(*lib, "name")) : ss(stripExtension(baseName(path)))},
            {"mode", behindText ? "background" : "foreground"},
            {"loop", true},
            {"props", lib ? pj::at(*lib, "props") : Json(nullptr)},
            {"inSlide", true}};
}

std::vector<Slide> parse(const QString &textIn) {
    QString text = textIn;
    text.remove('\r');
    static const QRegularExpression blankLine(R"(\n\s*\n)");
    QStringList blocks;
    for (const QString &b : text.split(blankLine))
        if (!b.trimmed().isEmpty()) blocks << b.trimmed();

    static const QRegularExpression known(R"(^\s*\[?\s*((verse|chorus|refrain|bridge|pre-?chorus|tag|intro|outro|ending|interlude|v|c|b)\s*\d*)\s*\]?\s*:?\s*$)",
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression anyLabel(R"(^\s*\[([^\[\]]{1,40})\]\s*$)");
    static const QRegularExpression vNum(R"(^v(\d))", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression cNum(R"(^c(\d?)$)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression mediaLine(R"(^\s*@media\s+\S)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression mediaPrefix(R"(^\s*@media\s+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression refLine(R"(^\s*@ref\s+\S)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression refPrefix(R"(^\s*@ref\s+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression blankLine1(R"(^\s*@blank\s*$)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tagLine(R"(^\s*@label\s+\S)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tagPrefix(R"(^\s*@label\s+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression noteLine(R"(^\s*//)");
    static const QRegularExpression notePrefix(R"(^\s*//\s?)");

    std::vector<Slide> slides;
    QString carry;
    for (const QString &block : blocks) {
        QStringList lines = block.split('\n');
        QString label = carry;
        auto m = known.match(lines[0]);
        if (m.hasMatch()) {
            label = m.captured(1);
            label.replace(vNum, "Verse \\1");
            label.replace(cNum, "Chorus \\1");
            label = label.trimmed();
            lines.removeFirst();
        } else {
            auto g = anyLabel.match(lines[0]);   // any [Label] line names a group
            if (g.hasMatch()) { label = g.captured(1).trimmed(); lines.removeFirst(); }
        }
        QString mpath, sref;
        for (int i = 0; i < lines.size(); ++i)
            if (mediaLine.match(lines[i]).hasMatch()) { mpath = lines.takeAt(i).remove(mediaPrefix).trimmed(); break; }
        for (int i = 0; i < lines.size(); ++i)
            if (refLine.match(lines[i]).hasMatch()) { sref = lines.takeAt(i).remove(refPrefix).trimmed(); break; }
        QString tag;
        for (int i = 0; i < lines.size(); ++i)
            if (tagLine.match(lines[i]).hasMatch()) { tag = lines.takeAt(i).remove(tagPrefix).trimmed(); break; }
        QStringList notes, shown;
        bool blank = false;   // "@blank": an empty slide (a new song or presentation starts with one)
        for (QString l : lines) {
            if (blankLine1.match(l).hasMatch()) blank = true;
            else if (noteLine.match(l).hasMatch()) notes << l.remove(notePrefix);
            else shown << l;
        }
        if (shown.isEmpty() && notes.isEmpty() && mpath.isEmpty() && tag.isEmpty() && !blank) { carry = label; continue; }
        carry.clear();
        Slide sl;
        sl.src = int(slides.size());
        sl.label = label;
        sl.tag = tag;
        sl.text = shown.join('\n');
        sl.notes = notes.join('\n');
        if (!mpath.isEmpty()) sl.media = mediaForPath(mpath, !sl.text.isEmpty());
        if (!sref.isEmpty()) { sl.reference = sref; sl.ownRef = true; }   // a Bible passage placed in a presentation
        slides.push_back(sl);
    }
    return slides;
}

bool isBlank(const Slide &s) { return s.text.isEmpty() && !s.hasMedia() && s.notes.isEmpty() && s.label.isEmpty() && s.tag.isEmpty() && s.reference.isEmpty(); }

QString toText(const std::vector<Slide> &slides) {
    QStringList out;
    for (const Slide &s : slides) {
        QStringList lines;
        if (!s.label.isEmpty()) lines << "[" + s.label + "]";
        if (!s.tag.isEmpty()) lines << "@label " + s.tag;
        if (s.hasMedia() && pj::at(s.media, "inSlide") != Json(false)) lines << "@media " + pj::str(s.media, "path");
        if (s.ownRef && !s.reference.isEmpty()) lines << "@ref " + s.reference;
        if (!s.text.isEmpty()) lines << s.text;
        else if (!(s.hasMedia() && pj::at(s.media, "inSlide") != Json(false))) lines << "@blank";   // keep an empty slide
        if (!s.notes.isEmpty())
            for (const QString &n : s.notes.split('\n')) lines << "// " + n;
        QString block = lines.join('\n').trimmed();
        if (!block.isEmpty()) out << block;
    }
    return out.join("\n\n");
}

QString arrKey(const QString &tIn) {
    static const QHash<QString, QString> abbr = {{"v", "verse"}, {"c", "chorus"}, {"ch", "chorus"}, {"b", "bridge"}, {"pc", "prechorus"},
                                                 {"pre", "prechorus"}, {"t", "tag"}, {"i", "intro"}, {"o", "outro"}, {"e", "ending"}, {"r", "refrain"}};
    static const QRegularExpression strip(R"([\s\-_.])"), split(R"(^([a-z]+)(\d*)$)"),
        one(R"(^(chorus|bridge|prechorus|tag|intro|outro|ending|refrain)1$)");
    QString t = tIn.toLower();
    t.remove(strip);
    auto m = split.match(t);
    if (m.hasMatch() && abbr.contains(m.captured(1))) t = abbr[m.captured(1)] + m.captured(2);
    t.replace(one, "\\1");   // "Chorus 1" = "Chorus"
    return t;
}

namespace {

struct Group { QString label; std::vector<Slide> slides; };

std::vector<Group> songGroups(const std::vector<Slide> &slides) {
    std::vector<Group> groups;
    for (const Slide &sl : slides) {
        if (!sl.label.isEmpty() || groups.empty()) groups.push_back({sl.label, {}});
        groups.back().slides.push_back(sl);
    }
    return groups;
}

}  // namespace

QStringList groupLabels(const QString &lyrics) {
    QStringList out;
    for (auto &g : songGroups(parse(lyrics)))
        if (!g.label.isEmpty() && !out.contains(g.label)) out << g.label;
    return out;
}

std::vector<Slide> forSong(const Json &song) {
    std::vector<Slide> slides = parse(pj::str(song, "lyrics"));
    const QString arr = pj::str(song, "arrangement").trimmed();
    if (!arr.isEmpty()) {
        auto groups = songGroups(slides);
        auto find = [&](const QString &tok) -> const Group * {
            for (auto &g : groups) if (arrKey(g.label) == arrKey(tok)) return &g;
            for (auto &g : groups) if (!g.label.isEmpty() && arrKey(g.label).startsWith(arrKey(tok))) return &g;
            return nullptr;
        };
        static const QRegularExpression ws(R"(\s+)");
        QStringList toks = arr.contains(',') ? arr.split(',') : arr.split(ws);
        std::vector<Slide> out;
        for (QString tok : toks) {
            tok = tok.trimmed();
            if (tok.isEmpty()) continue;
            if (const Group *g = find(tok))
                for (size_t k = 0; k < g->slides.size(); ++k) {
                    Slide s = g->slides[k];
                    s.label = k ? QString() : g->label;
                    out.push_back(s);
                }
        }
        if (!out.empty()) slides = out;
    }
    // CCLI copyright line under the song
    const Json &st = S();
    QString show = pj::str(st, "ccliShow", "first");
    QString copyright = pj::str(song, "copyright"), ccli = pj::str(song, "ccli"), license = pj::str(st, "ccliLicense");
    QStringList parts;
    static const QRegularExpression copyPrefix(QString::fromUtf8(R"(^©\s*)"));
    if (!copyright.isEmpty()) parts << QString::fromUtf8("© ") + QString(copyright).remove(copyPrefix);
    if (!ccli.isEmpty()) parts << "CCLI Song # " + ccli;
    if ((!copyright.isEmpty() || !ccli.isEmpty()) && !license.isEmpty()) parts << "CCLI License # " + license;
    if (show != "none" && !parts.isEmpty() && !slides.empty()) {
        QString title = pj::str(song, "title"), author = pj::str(song, "author");
        QString line = (author.isEmpty() ? title : title + QString::fromUtf8(" — ") + author) + QString::fromUtf8("  ·  ") + parts.join(QString::fromUtf8("  ·  "));
        for (size_t i = 0; i < slides.size(); ++i)
            if (show == "all" || (show == "first" && i == 0) || (show == "last" && i == slides.size() - 1)) slides[i].reference = line;
    }
    return slides;
}

QStringList splitEvenly(const QString &text, int max) {
    if (max <= 0 || text.size() <= max) return {text};
    int n = (text.size() + max - 1) / max;
    double target = double(text.size()) / n;
    QStringList out;
    int from = 0;
    for (int k = 1; k < n; ++k) {
        int want = int(std::lround(target * k)), win = int(std::lround(target * 0.35));
        int best = -1;
        long score = 1000000000;
        for (int i = std::max(from + 10, want - win); i <= std::min(int(text.size()) - 10, want + win); ++i) {
            if (text[i] != ' ') continue;
            QChar ch = text[i - 1];
            int rank = QString(".;:!?").contains(ch) ? 0 : ch == ',' ? 1 : 3;
            long sc = long(rank) * win + std::abs(i - want);
            if (sc < score) { score = sc; best = i; }
        }
        if (best < 0) best = text.indexOf(' ', want);
        if (best < 0) break;
        out << text.mid(from, best - from).trimmed();
        from = best;
    }
    out << text.mid(from).trimmed();
    out.removeAll(QString());
    return out;
}

static std::vector<Slide> bibleSlidesRaw(const Bible &bible, int book, int chapter, int start, int end, bool oneSlide) {
    std::vector<Slide> out;
    if (book < 0 || book >= int(bible.books.size())) return out;
    const BibleBook &b = bible.books[book];
    if (chapter < 1 || chapter > int(b.chapters.size())) return out;
    const auto &ch = b.chapters[chapter - 1];
    start = std::max(1, start ? start : 1);
    end = std::min(int(ch.size()), end ? end : int(ch.size()));
    int size = oneSlide ? end - start + 1 : std::max(1, pj::integer(S(), "versesPerSlide", 1));
    for (int v = start; v <= end; v += size) {
        std::vector<BibleRef::Verse> verses;
        for (int k = v; k <= std::min(end, v + size - 1); ++k)
            if (!ch[k - 1].isEmpty()) verses.push_back({chapter, k, ch[k - 1]});
        if (verses.empty()) continue;
        QString ref = BibleRef::label(b.name, verses);
        Slide s;
        s.label = QString(ref).replace(b.name + " ", "");
        s.liveLabel = ref;
        s.v1 = verses.front().v;
        s.v2 = verses.back().v;
        QStringList texts;
        for (auto &x : verses) { texts << x.text; s.parts.push_back({x.v, x.text}); }
        s.text = texts.join(' ');
        s.showNumbers = pj::boolean(S(), "verseNumbers") && verses.size() > 1;
        s.reference = ref + QString::fromUtf8("  ·  ") + bible.id;
        s.lang = bible.lang;
        out.push_back(s);
    }
    return out;
}

std::vector<Slide> forBible(const Bible &bible, int book, int chapter, int start, int end, bool oneSlide) {
    auto raw = bibleSlidesRaw(bible, book, chapter, start, end, oneSlide);
    int max = pj::integer(S(), "bibleSplit", 0);
    if (!max) return raw;
    std::vector<Slide> out;
    for (const Slide &sl : raw) {
        QStringList chunks = splitEvenly(sl.text, max);
        if (chunks.size() == 1) { out.push_back(sl); continue; }
        for (int k = 0; k < chunks.size(); ++k) {
            Slide s = sl;
            s.text = chunks[k];
            s.parts.clear();
            s.showNumbers = false;
            if (k) s.label.clear();
            out.push_back(s);
        }
    }
    return out;
}

std::vector<Slide> forItem(const Json &it, const BibleLookup &bibles) {
    const QString type = pj::str(it, "type");
    if (type == "bible") {
        auto b = bibles ? bibles(pj::str(it, "bibleId")) : nullptr;
        if (!b) return {};
        return forBible(*b, pj::integer(it, "book"), pj::integer(it, "chapter", 1), pj::integer(it, "start"), pj::integer(it, "end"),
                        pj::boolean(it, "oneSlide"));
    }
    if (type == "song") {
        const Json *s = store().song(ss(pj::str(it, "songId")));
        return s ? forSong(*s) : std::vector<Slide>{};
    }
    if (type == "text") return parse(pj::str(it, "text"));
    if (type == "pres") {
        const Json *p = store().presentation(ss(pj::str(it, "presId")));
        return p ? parse(pj::str(*p, "text")) : std::vector<Slide>{};
    }
    if (type == "media") {
        Json props = pj::at(it, "props");
        if (pj::truthy(pj::at(it, "fileId")))
            if (Json *lib = store().mediaFile(ss(pj::str(it, "fileId")))) props = pj::at(*lib, "props");
        Slide s;
        s.label = pj::str(it, "title");
        s.media = {{"id", pj::truthy(pj::at(it, "fileId")) ? pj::at(it, "fileId") : pj::at(it, "id")},
                   {"path", pj::at(it, "path")},
                   {"type", pj::at(it, "mediaType")},
                   {"name", pj::at(it, "title")},
                   {"mode", ss(pj::str(it, "mode", "foreground"))},
                   {"loop", pj::boolean(it, "loop")},
                   {"props", props}};
        return {s};
    }
    return {};
}

QColor groupColor(const QString &label) {
    const Json &chosen = pj::at(S(), "groupColors");   // colours picked in Pillar (right-click ▸ Group colour)
    if (chosen.is_object() && !label.trimmed().isEmpty()) {
        const QColor c(pj::str(chosen, ss(label.trimmed().toLower()).c_str()));
        if (c.isValid()) return c;
    }
    static const std::vector<std::pair<QRegularExpression, QColor>> colors = {
        {QRegularExpression(QString::fromUtf8("pre-?chorus|프리코러스|プレコーラス"), QRegularExpression::CaseInsensitiveOption), QColor("#c0661c")},
        {QRegularExpression(QString::fromUtf8("chorus|후렴|コーラス|サビ"), QRegularExpression::CaseInsensitiveOption), QColor("#b3302a")},
        {QRegularExpression(QString::fromUtf8("bridge|브릿지|ブリッジ"), QRegularExpression::CaseInsensitiveOption), QColor("#7440b0")},
        {QRegularExpression(QString::fromUtf8("verse|절|バース|^\\d+$"), QRegularExpression::CaseInsensitiveOption), QColor("#2a5cb4")},
        {QRegularExpression(QString::fromUtf8("intro|outro|ending|tag|인트로|아웃트로|エンディング"), QRegularExpression::CaseInsensitiveOption), QColor("#24806a")}};
    for (auto &[re, c] : colors)
        if (re.match(label).hasMatch()) return c;
    return QColor();
}

Json parseChordPro(const QString &text, const QString &fileName) {
    QString title, author, copyright, ccli;
    QStringList out;
    auto label = [&](const QString &l) { out << "" << "[" + l + "]"; };
    QString src = text;
    src.remove('\r');
    QStringList lines = src.split('\n');
    static const QRegularExpression directive(R"(^\s*\{[a-z_]+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression chord(R"(\[[A-G][#b]?[^\]]{0,6}\])");
    bool isChordPro = false;
    for (const QString &l : lines)
        if (directive.match(l).hasMatch() || chord.match(l).hasMatch()) { isChordPro = true; break; }
    static const QRegularExpression dRe(R"(^\s*\{\s*([a-z_]+)\s*(?::\s*(.*?))?\s*\}\s*$)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression comment(R"(^\s*#)"), anyChord(R"(\[[^\]]*\])"), spaces(R"( {2,})");
    for (const QString &raw : lines) {
        auto d = dRe.match(raw);
        if (d.hasMatch()) {
            QString k = d.captured(1).toLower(), v = d.captured(2).trimmed();
            if (k == "t" || k == "title") title = v;
            else if (QStringList{"st", "subtitle", "artist", "composer", "lyricist"}.contains(k)) { if (author.isEmpty()) author = v; }
            else if (k == "copyright") copyright = v;
            else if (k == "ccli") ccli = v;
            else if (k == "soc" || k == "start_of_chorus") label(v.isEmpty() ? "Chorus" : v);
            else if (k == "sov" || k == "start_of_verse") label(v.isEmpty() ? "Verse" : v);
            else if (k == "sob" || k == "start_of_bridge") label(v.isEmpty() ? "Bridge" : v);
            else if (QStringList{"c", "comment", "ci", "comment_italic", "cb", "comment_box"}.contains(k) && !v.isEmpty() && v.size() < 30) label(v);
            continue;
        }
        if (comment.match(raw).hasMatch() && isChordPro) continue;
        QString l = raw;
        l.remove(anyChord);
        l.replace(spaces, " ");
        while (!l.isEmpty() && l.back().isSpace()) l.chop(1);
        out << l;
    }
    static const QRegularExpression manyBlank(R"(\n{3,})");
    QString body = out.join('\n');
    body.replace(manyBlank, "\n\n");
    body = body.trimmed();
    if (title.isEmpty()) {   // plain text: first line is the title
        if (!isChordPro) {
            QString first = body.section('\n', 0, 0);
            if (!first.isEmpty() && first.size() < 80) { title = first.trimmed(); body = body.mid(first.size()).trimmed(); }
        }
        if (title.isEmpty()) title = stripExtension(fileName.isEmpty() ? QString("Imported song") : fileName);
    }
    return {{"title", ss(title)}, {"author", ss(author)}, {"copyright", ss(copyright)}, {"ccli", ss(ccli)}, {"lyrics", ss(body)}};
}

}  // namespace Slides
