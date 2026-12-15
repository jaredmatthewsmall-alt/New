// The slide thumbnails in the middle of the control window (and the verse slides in the Bible panel).
// One or more sections (continuous playlist view: one per playlist item), each a grid of cards with
// a picture of the slide, its number and label, a group colour stripe and small badges.
#pragma once

#include "core/Common.h"

#include <QAbstractScrollArea>
#include <QImage>
#include <QTimer>
#include <vector>

struct GridCard {
    Json payload;          // what the slide shows (text, parts, theme, …); null for a media-only slide
    Json media;            // picture/video on the slide or as its background (or null)
    QString caption;
    QString tag;           // slide label (Repeat, …), at the right of the caption
    QColor group;          // group colour (Verse, Chorus, …) or invalid
    bool note = false, bgMark = false, clearMark = false, macroMark = false, disabled = false;
    QString bgTip, clearTip;
    int v1 = 0, v2 = 0;    // Bible verses on the card
    // cached picture
    QImage img;
};

struct GridSection {
    QString title, icon, count, key;
    bool header = false;
    std::vector<GridCard> cards;
};

class SlideGrid : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit SlideGrid(QWidget *parent = nullptr);

    void setSettings(const Json &settings);   // thumbnails are drawn with these (theme, background, resolution)
    void setSections(std::vector<GridSection> sections, bool keepScroll = false);
    std::vector<GridSection> &sections() { return sections_; }
    void setEmptyText(const QString &html) { empty_ = html; viewport()->update(); }
    void setThumbWidth(int w);
    int thumbWidth() const { return thumbW_; }

    void setLive(int section, int index);
    void setCurrentSection(int s) { curSection_ = s; viewport()->update(); }
    void setSelection(int section, int from, int to);   // highlighted range (Bible verses)
    void setContextCard(int section, int index) { ctxSec_ = section; ctxIdx_ = index; viewport()->update(); }
    void setLiveSectionKey(const QString &key) { liveKey_ = key; viewport()->update(); }

    void scrollToCard(int section, int index, bool center = false);
    void scrollToSection(int section);
    QRect cardRect(int section, int index) const;   // viewport coordinates
    void invalidateThumbs();
    // True while Pillar itself scrolled the list (ignore for "the section you scrolled to is the open one")
    bool autoScrolled() const;

signals:
    void cardClicked(int section, int index, Qt::KeyboardModifiers mods);
    void cardDoubleClicked(int section, int index);
    void cardContextMenu(int section, int index, const QPoint &globalPos);
    void headerClicked(int section);
    void topSectionChanged(int section);   // the user scrolled another section to the top
    // Media from the media bin dropped on a card (insert = on the right edge: a new slide after it)
    void mediaDropped(int section, int index, bool insert, const QString &path);
    void filesDropped(const QStringList &paths);
    void deletePressed();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void scrollContentsBy(int dx, int dy) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    struct Hit { int section = -1, index = -1; bool header = false; bool rightEdge = false; };
    void relayout();
    Hit hitTest(QPoint viewportPos) const;
    QSize thumbSize() const;

    Json settings_ = Json::object();
    std::vector<GridSection> sections_;
    std::vector<int> sectionTop_;    // content y of each section
    std::vector<QPoint> dummy_;
    int contentH_ = 0, cols_ = 1, thumbW_ = 230, cardH_ = 150;
    int liveSec_ = -1, liveIdx_ = -1, curSection_ = -1;
    int selSec_ = -1, selFrom_ = -1, selTo_ = -1, ctxSec_ = -1, ctxIdx_ = -1;
    QString liveKey_, empty_;
    Hit drop_;
    bool dropping_ = false;
    qint64 autoScrollAt_ = 0;
    bool programmaticScroll_ = false;
    QTimer more_, scrollIdle_;
};

// MIME type for media dragged from the media bin
inline const char *kMediaMime = "application/x-pillar-media";
