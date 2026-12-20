#include "OutputWindow.h"

#include "StageView.h"
#include "render/SlideView.h"

#include <QCloseEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QTimer>

OutputWindow::OutputWindow(Kind kind, const QString &id, MediaEngine *engine) : QWidget(nullptr), kind_(kind), id_(id) {
    setAttribute(Qt::WA_DeleteOnClose);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
    setCursor(Qt::BlankCursor);
    if (kind == Audience) slide_ = new SlideView(engine, this);
    else stage_ = new StageView(engine, this);
}

void OutputWindow::resizeEvent(QResizeEvent *) {
    if (stage_) { stage_->setGeometry(rect()); return; }
    // Keep the output's aspect ratio, letterboxed in black
    QSize out = slide_->outputSize();
    if (out.isEmpty()) out = QSize(1920, 1080);
    QSize s = out.scaled(size(), Qt::KeepAspectRatio);
    slide_->setGeometry((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height());
}

void OutputWindow::keyPressEvent(QKeyEvent *e) {
    switch (e->key()) {
    case Qt::Key_Right: case Qt::Key_Down: case Qt::Key_PageDown: case Qt::Key_Space: emit nav("next"); return;
    case Qt::Key_Left: case Qt::Key_Up: case Qt::Key_PageUp: emit nav("prev"); return;
    case Qt::Key_B: if (kind_ == Audience) emit nav("black"); return;
    case Qt::Key_C: if (kind_ == Audience) emit nav("clear"); return;
    case Qt::Key_Escape:
        if (isFullScreen()) return;   // never leave a projector by accident
        break;
    default: break;
    }
    QWidget::keyPressEvent(e);
}

void OutputWindow::changeEvent(QEvent *e) {
    QWidget::changeEvent(e);
    // Switching programs (Alt+Tab, clicking another app) must never take the projector away: if
    // Windows minimizes it, put it straight back
    if (e->type() == QEvent::WindowStateChange && onDisplay && !closingByApp && (windowState() & Qt::WindowMinimized))
        QTimer::singleShot(0, this, &OutputWindow::keepShowing);
}

void OutputWindow::keepShowing() {
    if (!onDisplay || closingByApp) return;
    if ((windowState() & Qt::WindowMinimized) || !isVisible() || !isFullScreen()) {
        setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowFullScreen);
        showFullScreen();
    }
    raise();
    update();
    if (slide_) slide_->update();
    if (stage_) stage_->update();
}

void OutputWindow::closeEvent(QCloseEvent *e) {
    if (!closingByApp) emit closedByUser();
    e->accept();
}

IdentifyOverlay::IdentifyOverlay(int number, const QString &size, const QString &names)
    : QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool | Qt::WindowTransparentForInput |
                           Qt::WindowDoesNotAcceptFocus),
      number_(number), size_(size), names_(names) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_ShowWithoutActivating);
    QTimer::singleShot(3000, this, &QWidget::close);
}

void IdentifyOverlay::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double vh = height() / 100.0, b = 10;
    p.fillRect(rect(), QColor(18, 48, 90, 209));
    p.setPen(QPen(QColor("#fdc906"), b));
    p.drawRect(QRectF(rect()).adjusted(b / 2, b / 2, -b / 2, -b / 2));
    QFont f("Segoe UI");
    f.setPixelSize(int(30 * vh));
    f.setWeight(QFont::ExtraBold);
    p.setFont(f);
    p.setPen(QColor("#fdc906"));
    p.drawText(QRectF(0, 18 * vh, width(), 34 * vh), Qt::AlignCenter, QString::number(number_));
    f.setPixelSize(int(5 * vh));
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 54 * vh, width(), 8 * vh), Qt::AlignCenter, size_);
    f.setPixelSize(int(4 * vh));
    f.setWeight(QFont::Normal);
    p.setFont(f);
    p.drawText(QRectF(0, 64 * vh, width(), 8 * vh), Qt::AlignCenter, names_);
}
