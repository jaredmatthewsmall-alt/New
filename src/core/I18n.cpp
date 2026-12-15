#include "I18n.h"

#include "Common.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <vector>

// The resources live in the core static library, so they have to be registered by hand
static void initPillarResources() { Q_INIT_RESOURCE(pillar); }

namespace I18n {

namespace {

struct Pattern {
    QRegularExpression re;
    QString ko, ja;     // replacement with $1-style groups
    int special = 0;    // 1 = "Display n — WxH (primary)", 2 = "currently x"
};

struct Tables {
    QHash<QString, QString> ko, ja;
    std::vector<Pattern> patterns;
    QHash<QString, QStringList> html;
    Tables() {
        initPillarResources();
        QFile f(":/pillar/i18n.json");
        if (!f.open(QIODevice::ReadOnly)) return;
        Json j;
        try { j = Json::parse(f.readAll().toStdString()); } catch (...) { return; }
        for (const auto &row : j["strings"]) {
            if (!row.is_array() || row.size() < 3) continue;
            QString en = qs(row[0].get<std::string>());
            ko.insert(en, qs(row[1].get<std::string>()));
            ja.insert(en, qs(row[2].get<std::string>()));
        }
        for (const auto &p : j["patterns"]) {
            Pattern pat;
            pat.re = QRegularExpression(qs(p["re"].get<std::string>()), QRegularExpression::UseUnicodePropertiesOption);
            if (p.contains("fn")) pat.special = pat.re.pattern().startsWith("^Display") ? 1 : 2;
            else { pat.ko = qs(p["ko"].get<std::string>()); pat.ja = qs(p["ja"].get<std::string>()); }
            patterns.push_back(pat);
        }
        for (auto it = j["html"].begin(); it != j["html"].end(); ++it) {
            QStringList v;
            for (const auto &s : it.value()) v << qs(s.get<std::string>());
            html.insert(qs(it.key()), v);
        }
    }
};

const Tables &tables() {
    static const Tables t;
    return t;
}

QString current = "en";

// "$2개 중 $1번째" with captures -> filled string
QString fill(const QString &tmpl, const QRegularExpressionMatch &m) {
    QString out;
    for (int i = 0; i < tmpl.size(); ++i) {
        if (tmpl[i] == '$' && i + 1 < tmpl.size() && tmpl[i + 1].isDigit()) {
            out += m.captured(tmpl[i + 1].digitValue());
            ++i;
        } else {
            out += tmpl[i];
        }
    }
    return out;
}

}  // namespace

void setLang(const QString &l) { current = (l == "ko" || l == "ja") ? l : "en"; }
QString lang() { return current; }

QString t(const QString &s) {
    if (current == "en" || s.isEmpty()) return s;
    const QString trimmed = s.trimmed();
    if (trimmed.isEmpty()) return s;
    int start = s.indexOf(trimmed);
    QString lead = s.left(start), tail = s.mid(start + trimmed.size());
    const Tables &T = tables();
    const auto &map = current == "ko" ? T.ko : T.ja;
    auto hit = map.find(trimmed);
    if (hit != map.end()) return lead + *hit + tail;
    for (const auto &p : T.patterns) {
        auto m = p.re.match(trimmed);
        if (!m.hasMatch()) continue;
        if (p.special == 1) {
            QString r = (current == "ko" ? QString::fromUtf8("디스플레이 %1 — %2") : QString::fromUtf8("ディスプレイ %1 — %2")).arg(m.captured(1), m.captured(2));
            if (!m.captured(3).isEmpty()) r += current == "ko" ? QString::fromUtf8(" (주 모니터)") : QString::fromUtf8("（メイン）");
            return lead + r + tail;
        }
        if (p.special == 2) return lead + (current == "ko" ? QString::fromUtf8("현재 ") : QString::fromUtf8("現在 ")) + t(m.captured(1)) + tail;
        return lead + fill(current == "ko" ? p.ko : p.ja, m) + tail;
    }
    // compound labels like "1920 × 1080 · Window" or "All stage screens → Lyrics (large)"
    for (const char *sepc : {" · ", " → ", " — ", ": "}) {
        QString sep = QString::fromUtf8(sepc);
        if (!trimmed.contains(sep)) continue;
        QStringList parts = trimmed.split(sep), out;
        bool changed = false;
        for (const QString &p : parts) { QString x = t(p); changed |= x != p; out << x; }
        if (changed) return lead + out.join(sep) + tail;
    }
    return s;
}

QString html(const QString &key, const QVariantMap &vars) {
    auto it = tables().html.find(key);
    if (it == tables().html.end()) return key;
    QString s = it->value(current == "ko" ? 1 : current == "ja" ? 2 : 0);
    for (auto v = vars.begin(); v != vars.end(); ++v) s.replace('{' + v.key() + '}', v.value().toString());
    return s;
}

}  // namespace I18n
