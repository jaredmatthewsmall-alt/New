#include "Style.h"

#include <QApplication>
#include <QScreen>
#include <QWindow>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QStyleFactory>
#include <QTimer>

namespace Style {

const QColor navy("#011f53"), navyLight("#0b3275"), yellow("#fdc906"), bg("#14161a"), panel("#1b1e23"), panel2("#23272e"),
    line("#30353d"), text("#e8eaee"), muted("#8d939c"), live("#e0352b"), danger("#c0392b");

void apply(QApplication &app) {
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window, bg);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, panel);
    p.setColor(QPalette::AlternateBase, panel2);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, panel2);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, navyLight);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::ToolTipBase, panel2);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, muted);
    p.setColor(QPalette::Link, yellow);
    p.setColor(QPalette::Disabled, QPalette::Text, muted);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
    p.setColor(QPalette::Disabled, QPalette::WindowText, muted);
    app.setPalette(p);
    QFont f = app.font();
    f.setFamilies({"Segoe UI", "Malgun Gothic", "Yu Gothic UI", "Noto Sans CJK KR", "Arial"});
    f.setPointSizeF(9.5);
    app.setFont(f);
    app.setStyleSheet(R"(
QToolTip { color: #e8eaee; background: #23272e; border: 1px solid #30353d; padding: 4px; }
QPushButton { background: #23272e; border: 1px solid #30353d; border-radius: 5px; padding: 4px 10px; color: #e8eaee; }
QPushButton:hover { background: #2c313a; border-color: #3d434d; }
QPushButton:pressed { background: #1b1e23; }
QPushButton:checked, QPushButton[on="true"] { background: #0b3275; border-color: #fdc906; color: #fff; }
QPushButton:disabled { color: #5d636c; }
QPushButton[primary="true"] { background: #0b3275; border-color: #1d4a99; color: #fff; font-weight: 600; }
QPushButton[primary="true"]:hover { background: #1d4a99; }
QPushButton[danger="true"] { background: #4a1a17; border-color: #7a2a25; }
QPushButton[ico="true"] { padding: 2px 6px; min-width: 18px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; color: #e8eaee; padding: 3px 6px; }
QToolButton:hover { background: #23272e; border-color: #30353d; }
QToolButton:checked, QToolButton[on="true"] { background: #0b3275; border-color: #fdc906; }
QToolButton#showButton[on="true"] { background: #b3302a; border-color: #e0352b; }
QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTimeEdit {
  background: #101215; border: 1px solid #30353d; border-radius: 5px; padding: 3px 6px; color: #e8eaee; selection-background-color: #0b3275; }
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus, QComboBox:focus { border-color: #fdc906; }
QToolButton[combo="true"] { background: #101215; border: 1px solid #30353d; border-radius: 5px; padding: 3px 20px 3px 8px; color: #e8eaee; }
QToolButton[combo="true"]:hover { border-color: #3d434d; }
QToolButton[combo="true"]::menu-indicator { subcontrol-origin: padding; subcontrol-position: center right; right: 6px; }
QLineEdit[joinRight="true"], QPushButton[joinRight="true"] { border-top-right-radius: 0; border-bottom-right-radius: 0; }
QToolButton[joinLeft="true"], QPushButton[joinLeft="true"] { border-top-left-radius: 0; border-bottom-left-radius: 0; border-left: none; padding-left: 5px; padding-right: 5px; }
QToolButton[joinLeft="true"] { background: #101215; border-color: #30353d; }
QToolButton[joinLeft="true"]::menu-indicator { image: none; width: 0; }
QComboBox QAbstractItemView { background: #1b1e23; border: 1px solid #30353d; selection-background-color: #0b3275; }
QListWidget, QTreeWidget, QListView { background: #1b1e23; border: none; outline: none; }
QListWidget::item, QTreeWidget::item { padding: 4px 6px; border-radius: 4px; }
QListWidget::item:selected, QTreeWidget::item:selected { background: #0b3275; color: #fff; }
QListWidget::item:hover, QTreeWidget::item:hover { background: #23272e; }
QTabBar::tab { background: transparent; color: #8d939c; padding: 6px 8px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #fff; border-bottom: 2px solid #fdc906; }
QTabWidget::pane { border: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #3a3f48; border-radius: 4px; min-height: 30px; }
QScrollBar:horizontal { background: transparent; height: 10px; }
QScrollBar::handle:horizontal { background: #3a3f48; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QSplitter::handle { background: #101215; }
QSplitter::handle:hover { background: #0b3275; }
QMenu { background: #1b1e23; border: 1px solid #30353d; padding: 4px; }
QMenu::item { padding: 5px 22px 5px 24px; border-radius: 4px; }
QMenu::item:selected { background: #0b3275; }
QMenu::item:disabled { color: #5d636c; }
QMenu::separator { height: 1px; background: #30353d; margin: 4px 6px; }
QMenuBar { background: #101215; }
QMenuBar::item:selected { background: #23272e; }
QGroupBox { border: 1px solid #30353d; border-radius: 6px; margin-top: 14px; padding-top: 6px; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; color: #8d939c; }
QSlider::groove:horizontal { height: 4px; background: #30353d; border-radius: 2px; }
QSlider::handle:horizontal { width: 12px; margin: -5px 0; border-radius: 6px; background: #fdc906; }
QSlider::sub-page:horizontal { background: #1d4a99; border-radius: 2px; }
QCheckBox::indicator { width: 14px; height: 14px; }
QLabel[hint="true"] { color: #8d939c; }
QLabel[sublabel="true"] { color: #8d939c; font-size: 8pt; font-weight: 600; letter-spacing: 1px; }
QLabel[good="true"] { color: #6fcf7f; }
QLabel[bad="true"] { color: #ff7a6e; }
QFrame#header { background: #011f53; border-bottom: 2px solid #fdc906; }
QFrame#panel { background: #1b1e23; }
QDialog { background: #1b1e23; }
)");
}

QPushButton *iconButton(const QString &glyph, const QString &tip, QWidget *parent) {
    auto *b = new QPushButton(glyph, parent);
    b->setToolTip(tip);
    b->setProperty("ico", true);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton *button(const QString &text, const QString &tip, QWidget *parent, bool primary) {
    auto *b = new QPushButton(text, parent);
    if (!tip.isEmpty()) b->setToolTip(tip);
    if (primary) b->setProperty("primary", true);
    return b;
}

void toast(QWidget *window, const QString &message) {
    if (!window) return;
    window = window->window();
    static QPointer<QLabel> current;
    if (current) current->deleteLater();
    auto *l = new QLabel(message, window);
    current = l;
    l->setStyleSheet("background:#0b3275;color:#fff;border:1px solid #fdc906;border-radius:8px;padding:8px 16px;font-weight:600;");
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    l->adjustSize();
    l->move((window->width() - l->width()) / 2, window->height() - l->height() - 36);
    l->show();
    l->raise();
    auto *eff = new QGraphicsOpacityEffect(l);
    eff->setOpacity(1);
    l->setGraphicsEffect(eff);
    QTimer::singleShot(2200, l, [l, eff] {
        auto *a = new QPropertyAnimation(eff, "opacity", l);
        a->setDuration(300);
        a->setEndValue(0.0);
        QObject::connect(a, &QPropertyAnimation::finished, l, &QObject::deleteLater);
        a->start();
    });
}

void fitToScreen(QWidget *w, int wantW, int wantH) {
    QWidget *parent = w->parentWidget() ? w->parentWidget()->window() : nullptr;
    QScreen *scr = parent && parent->screen() ? parent->screen() : QGuiApplication::primaryScreen();
    if (!scr) { w->resize(wantW, wantH); return; }
    const QRect avail = scr->availableGeometry();
    // room for the title bar and frame
    const int maxW = avail.width() - 24, maxH = avail.height() - 48;
    const int width = std::min(wantW, maxW), height = std::min(wantH, maxH);
    w->setMinimumSize(std::min(w->minimumWidth(), width), std::min(w->minimumHeight(), height));
    w->resize(width, height);
    const QPoint centre = parent ? parent->frameGeometry().center() : avail.center();
    QRect r(QPoint(0, 0), QSize(width, height + 32));
    r.moveCenter(centre);
    // keep it on the screen
    r.moveLeft(std::clamp(r.left(), avail.left(), avail.right() - r.width()));
    r.moveTop(std::clamp(r.top(), avail.top(), std::max(avail.top(), avail.bottom() - r.height())));
    w->move(r.topLeft());
    // (not maximised: a maximised window on Windows hangs its frame past the screen's edges, and the
    // size above already uses the room there is)
}

}  // namespace Style
