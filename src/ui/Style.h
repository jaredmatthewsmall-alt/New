// Pillar's dark navy look for the control window and dialogs.
#pragma once

#include <QColor>
#include <QString>

class QApplication;
class QPushButton;
class QWidget;

namespace Style {

extern const QColor navy, navyLight, yellow, bg, panel, panel2, line, text, muted, live, danger;

void apply(QApplication &app);

// Small helpers used all over the control window
QPushButton *iconButton(const QString &glyph, const QString &tip, QWidget *parent = nullptr);
// Text for a button, tab, menu or form label: "&" is shown, not taken as a shortcut key
inline QString amp(QString s) { return s.replace(QLatin1Char('&'), QLatin1String("&&")); }
QPushButton *button(const QString &text, const QString &tip = QString(), QWidget *parent = nullptr, bool primary = false);
// A short notice at the bottom of a window that fades away
void toast(QWidget *window, const QString &message);
// Size a window to `want` (logical pixels), but never bigger than the screen it opens on (laptops
// with display scaling at 125–150% have little room), and centre it over its parent or the screen.
// Very small screens get the window maximised instead.
void fitToScreen(QWidget *window, int wantW, int wantH);

}  // namespace Style
