// Timer maths shared by the control window and the stage display.
// timer = { mode: countdown|countup|totime, base (seconds), running, startedAt (ms), target "HH:MM", overrun }
#pragma once

#include "Common.h"

#include <QDateTime>

namespace StageTimer {

// Seconds left (countdown, to-time) or elapsed (count-up). Countdowns go negative when over time
// unless overrun is off.
long long value(const Json &t, qint64 now = nowMs());
// "−1:05", "12:00", "1:02:03"
QString format(long long sec);
// "01:02:03" (always hours), as the timer list shows it
QString formatLong(long long sec);
// Clock text in the interface language: "7:05 PM" or "19:05"
QString clock(const QDateTime &d, bool h24, const QString &lang);
// "1:30" -> 90 s (one number = minutes, two = m:s, three = h:m:s)
long long parseDuration(const QString &v);

}  // namespace StageTimer
