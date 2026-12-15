#include "StageTimer.h"

#include <QLocale>
#include <cmath>

namespace StageTimer {

long long value(const Json &t, qint64 now) {
    if (!t.is_object()) return 0;
    const QString mode = pj::str(t, "mode");
    const bool noOverrun = pj::at(t, "overrun") == Json(false);
    if (mode == "totime") {
        QStringList hm = pj::str(t, "target", "00:00").split(':');
        int h = hm.value(0).toInt(), m = hm.value(1).toInt();
        QDateTime n = QDateTime::fromMSecsSinceEpoch(now);
        QDateTime target(n.date(), QTime(h, m, 0));
        long long v = std::llround((target.toMSecsSinceEpoch() - now) / 1000.0);
        return noOverrun ? std::max(0LL, v) : v;
    }
    double startedAt = pj::num(t, "startedAt");
    double run = pj::boolean(t, "running") && startedAt > 0 ? (now - startedAt) / 1000.0 : 0;
    double base = pj::num(t, "base");
    long long v = std::llround(mode == "countup" ? base + run : base - run);
    return noOverrun && mode != "countup" ? std::max(0LL, v) : v;
}

QString format(long long sec) {
    bool neg = sec < 0;
    sec = std::llabs(sec);
    long long h = sec / 3600, m = (sec % 3600) / 60, s = sec % 60;
    QString mm = h ? QString("%1").arg(m, 2, 10, QChar('0')) : QString::number(m);
    return (neg ? QString::fromUtf8("−") : QString()) + (h ? QString::number(h) + ":" : QString()) + mm + ":" +
           QString("%1").arg(s, 2, 10, QChar('0'));
}

QString formatLong(long long sec) {
    bool neg = sec < 0;
    sec = std::llabs(sec);
    return (neg ? QString::fromUtf8("−") : QString()) + QString("%1:%2:%3")
                                                            .arg(sec / 3600, 2, 10, QChar('0'))
                                                            .arg((sec % 3600) / 60, 2, 10, QChar('0'))
                                                            .arg(sec % 60, 2, 10, QChar('0'));
}

QString clock(const QDateTime &d, bool h24, const QString &lang) {
    QLocale loc = lang == "ko" ? QLocale(QLocale::Korean, QLocale::SouthKorea)
                : lang == "ja" ? QLocale(QLocale::Japanese, QLocale::Japan)
                               : QLocale(QLocale::English, QLocale::UnitedStates);
    if (h24) return d.toString("HH:mm");
    if (lang == "ko") return loc.toString(d.time(), "AP h:mm");
    if (lang == "ja") return loc.toString(d.time(), "AP h:mm");
    return loc.toString(d.time(), "h:mm AP");
}

long long parseDuration(const QString &v) {
    QStringList p = v.trimmed().split(':');
    auto n = [&](int i) { return (long long)p.value(i).toInt(); };
    if (p.size() == 1) return n(0) * 60;
    if (p.size() == 2) return n(0) * 60 + n(1);
    return n(0) * 3600 + n(1) * 60 + n(2);
}

}  // namespace StageTimer
