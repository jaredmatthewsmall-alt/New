// The operator's window: library, playlists and media on the left; the open item's slides, the Bible
// panel and the media/songs drawer in the middle; the live preview, clear buttons, stage display,
// timers, messages and macros on the right. It owns all show state and drives the output windows.
#pragma once

#include "SlideGrid.h"
#include "core/Bible.h"
#include "core/Common.h"
#include "core/Pack.h"
#include "core/Slides.h"

#include <QHash>
#include <QListWidget>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QMenu;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSplitter;
class QStackedWidget;
class QTabWidget;
class QToolButton;
class QVBoxLayout;
class QGridLayout;
class QHBoxLayout;
class MediaEngine;
class ScreenManager;
class AudioRouter;
class QlcClient;
class CompanionClient;
class OnlineBibleClient;
class UpscaleJobs;
class QMenu;
class QDialog;
class RemoteServer;
class SlideView;
class ThemeBrowser;

// A list on the left (libraries, playlists, items, folders) with drag and drop hooks
class PList : public QListWidget {
public:
    explicit PList(QWidget *parent = nullptr);
    std::function<bool(const QMimeData *, int row)> canDrop;     // row = item under the pointer (-1 = none)
    std::function<void(const QMimeData *, int row, bool after)> onDrop;
    std::function<QMimeData *(QListWidgetItem *)> dragData;      // drag out of this list
    std::function<void(int from, int to)> onMove;                // reordered by dragging (internal)
    std::function<void()> onDelete;

protected:
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void startDrag(Qt::DropActions supported) override;

private:
    int dragRow_ = -1;
};

class ControlWindow : public QMainWindow {
    Q_OBJECT
public:
    ControlWindow(MediaEngine *engine, ScreenManager *screens, RemoteServer *remote);
    ~ControlWindow() override;

    // ----- shared with dialogs -----
    Json &S();
    Json &st();
    MediaEngine *engine() const { return engine_; }
    ScreenManager *screens() const { return screens_; }
    AudioRouter *audioRouter() const { return audioRouter_; }
    QlcClient *qlc() const { return qlc_; }
    CompanionClient *companion() const { return companion_; }
    RemoteServer *remote() const { return remote_; }
    // Settings with the output size, for previews and thumbnails
    Json previewSettings() const;
    // Settings changed: tell the output windows, the previews and redraw the slides (after a moment)
    void pushSettings();
    void saveSoon();
    void toast(const QString &english);
    bool ask(const QString &english);

    // ----- live output -----
    void sendLive(Json payload);
    void setMedia(const Json &m);
    void triggerMedia(const Json &file, const Json &folder);
    void goLive(int i);
    void nav(const QString &dir);
    void toggleBlack();
    void toggleHide();
    void clearAll();
    void toggleLogo();
    void runClear(const QString &what, const QString &showing);
    QString clearName(const QString &v) const;
    void clearMenu(const QPoint &globalPos, const QString &cur, const std::function<void(const QString &)> &set);
    void openClearGroups();
    void renderClearGroups();
    void paintClearIcons();   // the clear column beside the live preview: lit while its layer shows
    const Json &liveMedia() const { return media_; }
    const Json &lastPayload() const { return lastPayload_; }

    // ----- items -----
    Json *playlist();
    Json *folder();
    Json *findPres(const QString &id);
    Json *findSong(const QString &id);
    Json *findMediaFile(const QString &id, Json **folder = nullptr);
    QString libName(const QString &id) const;
    std::vector<Slide> slidesFor(const Json &it);
    QString itemTitle(const Json &it);
    Json *curItem();
    bool hasCur() const { return cur_.on; }
    const std::vector<Slide> &slides() const { return slides_; }
    QString curTitle() const { return cur_.title; }
    void openItem(int idx);
    void openAdhoc(const Json &item, const QString &key, const QString &title, const QString &sub);
    void rebuildCur();
    void addCurToPlaylist();
    void openSong(const QString &id);
    void openPres(const QString &id);
    void editSong(const QString &id);
    void newSong();
    void renameLibItem(const QString &kind, const QString &id);   // "song" or "pres"
    void editPres(const QString &presId, bool toPlaylist, const QString &libId = QString());
    void editText(const QString &plItemId);
    void editCurrent();
    void renderSlides();
    void renderItems();
    void renderLibraries();
    void renderPlaylists();
    void renderFolders();
    void renderMedia();
    void renderSongList();
    void openPlaylistFile(const QString &path);
    // A file double-clicked or passed on the command line: a playlist, a .pillarpack, ProPresenter or media
    void openFile(const QString &path);
    void importSongs();
    void importProPresenter();
    void importProPresenterFiles(const QStringList &files);

    // ----- themes -----
    // ref = "<themeId>/<layoutId>"
    Json *findLayout(const QString &ref, Json **theme = nullptr);
    QString layoutName(const QString &ref);
    Json *themeSource(const Json &it);
    Json slideTheme(const Json &it, int i);
    Json themeForSlide(const Json &it, int i);
    Json slideAction(const Json &it, int i);
    // A slide's own canvas (Edit, as in ProPresenter): its template's look and objects plus the objects
    // added on it ("own"), kept in slideActions[i].theme with canvas: true.
    // slideCanvas: what the slide's canvas is (made up from its template if it has none yet; not saved).
    // makeCanvas: the same, saved on the slide (the first edit), its text boxes folded in.
    // retemplateSlide: the slide takes its template's look again, keeping the objects added on it.
    Json slideCanvas(const Json &it, int i);
    Json *makeCanvas(int i);
    void retemplateSlide(const Json &it, int i, const Json &templ = Json());
    void useLayout(const QString &ref, int slide = -1);
    void clearItemTheme(int slide = -1);
    void setDefaultLayout(const QString &kind, const QString &ref);
    // The theme every song ("song"), presentation or sermon ("pres") or Bible passage ("bible") starts
    // with: a button showing it, whose menu picks another (Bible panel, Settings)
    QToolButton *defaultThemeButton(const QString &kind, QWidget *parent);
    void paintDefaultThemeButtons();
    void paintScreenToggles();
    void refreshAfterTheme();
    // pref: "default", "item" or "" (choose), or a scope like "theme:<ref>" with a label and sample
    // pref "slide" with sampleIdx: that slide of the open item only (its words as the sample)
    void openThemeEditor(const QString &pref = QString(), const QString &label = QString(), const Json &sample = Json(), bool textTab = false,
                         int sampleIdx = -1);
    void toggleThemeBrowser(int slide = -2);
    Json *scopeTarget(const QString &scope);
    void openMediaInspector(const Json &ref);   // { fileId } / { item } / { live: true }
    // Advanced Edit: every slide of the open song or presentation, with its words, text style and media settings
    // withBox: start by adding a text box on that slide (right-click a slide ▸ Add text box)
    void openAdvancedEdit(int slide = -1, bool withBox = false);
    // Sharing with other Pillar users (.pillarpack): export the ticked songs, presentations and themes;
    // import one (toFile / clashChoice: for the self-test, no file dialog or question)
    void exportPack(const Pack::Selection &preselect = {}, const QString &toFile = QString());
    void importPack(const QString &file = QString(), int clashChoice = -1);

    // ----- stage, timers, messages, macros, screens -----
    Json screensCfg();
    void applyScreens();
    void sendStage();
    void setStageLayout(const QString &id, const QString &layout);
    std::vector<std::pair<QString, QString>> allLayouts();
    void timerStart(Json &t);
    void timerStop(Json &t);
    void timerReset(Json &t);
    void runMacro(const Json &m);
    void setSlideMacro(int i, const QString &macroId);
    QString fillCompanionText(const QString &text);   // {title} {group} {slide} {text} → what is live
    void editMacro(const QString &id);
    void renderStageScreens();
    void renderTimers();
    void renderMacros();
    void openScreens();
    void openVideoOutputs();
    void openAudio();
    void openLighting();
    void openCompanion();
    // AI upscaling of a picture or video (right-click in the media bin or a playlist)
    void upscaleMedia(const QString &path, bool video, const QString &name);
    void showUpscaleJobs();
    UpscaleJobs *upscaler();
    void openStageLayouts();
    void openSettings();
    void openRemote();
    void setGroup(const QString &kind, bool on);
    Json &stageMessage() { return stageMsg_; }
    void showMessage(const QString &text, bool flash);
    void hideMessage();

    // ----- Bible -----
    std::shared_ptr<Bible> bible() const { return bible_; }
    BibleLibrary &bibles() { return bibleLib_; }
    void loadBible(const QString &id);
    void openPassage(int book, int chapter, int start, int end, bool browse = false, bool oneSlide = false);
    void showChapter(int book, int chapter, std::pair<int, int> sel = {0, 0}, std::pair<int, int> only = {0, 0});
    void showBible(bool on);
    void fillBibleSelect();
    // Online Bibles (the ESV, the NLT ...): the church's own keys and which translations to show
    void openOnlineBibles();
    void openMoreBibles();   // Get more Bibles…: optional translations, added or removed at any time
    // ----- updates from Pillar's GitHub releases -----
    void checkForUpdates(bool manual);   // manual: also says when it's up to date or couldn't check
    void openUpdate();                   // "Pillar X is available": notes, Download and install, Skip for now
    OnlineBibleClient *onlineBibles() const { return online_; }

    // ----- remote -----
    Json remoteState();
    Json remoteCommand(const Json &c);
    void applyRemote();
    Json &remoteCfg();

    void setLanguage(const QString &lang);
    void retranslate();

    // Scripted check of a build (PILLAR_SELFTEST_DIR); see SelfTest.cpp
    friend void pillarSelfTest(ControlWindow *w, const QString &dir);

protected:
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    // building the window
    void buildUi();
    QWidget *buildHeader();
    QWidget *buildLeft();
    QWidget *buildCenter();
    QWidget *buildBiblePanel();
    QWidget *buildDrawer();
    QWidget *buildRight();
    QWidget *buildStageTab();
    QWidget *buildTimersTab();
    QWidget *buildMessagesTab();
    QWidget *buildMacrosTab();
    void buildMenus();
    void wireRemote();
    bool handleKey(QKeyEvent *e);
    void updateClock();

    // live helpers
    void markLive();
    void paintMediaBar();
    void tickMedia();
    void slideMenu(int section, int index, const QPoint &pos);
    void slideCtxAction(const QString &a, int i);
    void editSlide(int i, bool insert);
    void writeSlides(const std::vector<Slide> &slides);
    // Per-slide settings (slideActions, keyed by slide number) follow their slides: `delta` slides were
    // inserted at `at` (delta > 0) or removed from it (delta < 0). copyFrom >= 0 copies that slide's
    // settings (numbered after the shift) to the inserted slide, for Duplicate.
    static void shiftSlideActions(Json &owner, int at, int delta, int copyFrom = -1);
    Json *slideActsOwner();   // where the current item's slideActions live, when its slides can be rewritten
    std::vector<Slide> slideCopies() const;
    // Change one slide in its song's/presentation's own text (works with an arrangement too).
    // `fn` gets every slide, the one to change, and the song's arrangement; false = nothing changed.
    bool editSourceSlides(int i, const std::function<bool(std::vector<Slide> &, int, QString &)> &fn);
    void slidesChanged();   // after the open item's slides were rewritten
    void setSlideGroup(int i, const QString &name);
    void setGroupColor(const QString &label, const QColor &c);
    void setSlideTag(int i, const QString &tag);
    struct SlideSource { QString kind; Json *obj = nullptr; const char *field = ""; };
    SlideSource slideSource();
    void mediaDropped(int section, int index, bool insert, const QString &path);
    void removeSlideBackground(int i);
    GridSection sectionFor(const Json &it, const std::vector<Slide> &slides, int k);
    bool continuousOn();
    bool contShowing();
    void paintContCurrent();
    void topSectionChanged(int k);
    void setCurFromPlaylist(int idx);

    // library helpers
    void newPlaylist();
    void newFolder();
    void newLibrary();
    void deleteLibrary(const QString &id);
    void deletePres(const QString &id);
    void savePlaylistFile();
    void openPlaylistDialog();
    void addPathsToFolder(const QStringList &paths, Json *f);
    void addMediaFiles();
    void setDrawer(const QString &d);
    void renderDrawerTools();
    void openLibSearch();
    void popNewMenu(QWidget *anchor, const QString &where);
    void mediaContextMenu(const QString &fileId, const QPoint &pos);
    void addUpscaleActions(QMenu &menu, const QString &fileId);
    void upscaleFinished(const QString &id);
    QImage mediaThumb(const Json &file, const Json &folder, QSize size);
    void addFolderFileToPlaylist(const QString &fileId);

    // Bible helpers
    void handleBibleQuery(bool enter);
    void keywordSearch(const QString &q, int bookHint);
    void fitSearchRows();
    void paintVerseBtn();
    void rememberBibleRef(const QString &ref);
    void bibleCardClicked(int index, Qt::KeyboardModifiers mods);
    void paintVerseSel();
    void paintVerseLive();
    void bibleStep(int d);
    void addScriptureToPres();
    void pickPresTarget(const std::function<void()> &then = {}, bool withPlaylist = false);
    void rememberPresTarget(const Json &it);
    void paintBibleAdd();
    std::vector<Slide> bibleSlides(int book, int chapter, int start, int end, bool oneSlide);

    // stage helpers
    void paintTimers();
    void updatePreviewScreen();
    void setPreviewScreen(const QString &which);

    MediaEngine *engine_;
    ScreenManager *screens_;
    RemoteServer *remote_;
    AudioRouter *audioRouter_ = nullptr;
    QlcClient *qlc_ = nullptr;
    CompanionClient *companion_ = nullptr;
    OnlineBibleClient *online_ = nullptr;
    void onlineLoaded(const QString &id, int book, int chapter);
    void paintBibleCredit();
    QDialog *onlineDlg_ = nullptr;
    QPointer<QDialog> moreBiblesDlg_;
    Json moreBiblesCatalog_;
    void paintUpdateButton();
    void restorePendingUpdate();
    Json update_;                        // the newest release, when it's newer than this copy
    QPushButton *updateBtn_ = nullptr;   // at the top of the window while an update is waiting
    QPointer<QDialog> updateDlg_;
    class QNetworkAccessManager *updateNet_ = nullptr;
    QTimer updateTimer_;
    bool updateChecking_ = false;
    qint64 companionToastAt_ = 0, onlineToastAt_ = 0;
    bool bibleLoading_ = false;
    bool noSlideMacro_ = false;   // going live again only to redraw (theme change): don't run its macro again
    UpscaleJobs *upscaleJobs_ = nullptr;
    QPointer<QDialog> upscaleWin_;
    QHash<QString, bool> upscaleUse_;

    // ----- state -----
    QString plId_, folderId_, view_ = "playlist", drawer_ = "media";
    int itemIdx_ = -1;
    struct Cur {
        bool on = false;
        QString kind, key, title, sub;
        QString plId, itemId;   // when it's a playlist item
        Json adhoc;             // the item itself when opened outside a playlist (or a copy)
        int book = 0, chapter = 1;
    } cur_;
    std::vector<Slide> slides_;
    QString liveKey_;
    int liveIdx_ = -1;
    Json lastPayload_, media_, beforeLogo_;
    bool black_ = false, hidden_ = false, logoOn_ = false;
    bool outputOpen_ = false, stageOpen_ = false;
    Json stageMsg_ = {{"text", ""}, {"on", false}, {"flash", false}};
    QString jump_;
    QTimer jumpTimer_, rebuildTimer_, clockTimer_, timerTick_, mediaTick_, remoteTick_, stagePrevTick_;
    QByteArray remoteLast_;
    QSet<QString> openTimers_;

    // Bible
    BibleLibrary bibleLib_;
    std::shared_ptr<Bible> bible_;
    struct BibleView {
        int book = 42, chapter = 3;
        std::pair<int, int> sel{0, 0}, only{0, 0};
        int anchor = 0;
        bool oneSlide = false;
    } bv_;
    std::vector<Slide> bvSlides_;
    Json presTarget_;
    int scriptureAt_ = -1;
    QTimer bibleQueryTimer_, bibleWordsTimer_;
    int kbIndex_ = -1;
    struct Parsed { bool ok = false; int book = 0, chapter = 0, start = 0, end = 0; } lastParsed_;

    // ----- widgets -----
    QToolButton *btnOutput_ = nullptr, *btnBible_ = nullptr, *btnRemote_ = nullptr, *btnTheme_ = nullptr;
    QLabel *clockLabel_ = nullptr;
    PList *libraries_ = nullptr, *playlists_ = nullptr, *items_ = nullptr, *folders_ = nullptr;
    QLabel *itemCount_ = nullptr;
    QLineEdit *libSearch_ = nullptr;
    QLabel *itemTitle_ = nullptr, *slideHint_ = nullptr;
    QPushButton *btnAddPlaylist_ = nullptr, *btnContinuous_ = nullptr;
    SlideGrid *grid_ = nullptr;
    QSlider *slideZoom_ = nullptr;
    QSplitter *centerSplit_ = nullptr, *mainSplit_ = nullptr, *leftSplit_ = nullptr;
    // Bible panel
    QWidget *biblePanel_ = nullptr;
    QLineEdit *bibleSearch_ = nullptr, *bibleWords_ = nullptr;
    QComboBox *bibleSelect_ = nullptr, *bibleRefPos_ = nullptr;
    QToolButton *verseBtn_ = nullptr;
    QLabel *refHint_ = nullptr, *bibleTargetName_ = nullptr, *bibleCredit_ = nullptr;
    QString hintBeforeLoading_;
    int bibleSelectPrev_ = 0;
    QStackedWidget *bibleStack_ = nullptr;
    QListWidget *searchResults_ = nullptr;
    SlideGrid *verses_ = nullptr;
    QPushButton *btnBibleToPres_ = nullptr;
    // drawer
    QStackedWidget *drawerStack_ = nullptr;
    QPushButton *tabMedia_ = nullptr, *tabSongs_ = nullptr;
    QWidget *drawerTools_ = nullptr;
    QHBoxLayout *drawerToolsLayout_ = nullptr;
    QListWidget *mediaGrid_ = nullptr, *songList_ = nullptr;
    QLineEdit *songSearch_ = nullptr;
    QSlider *mediaZoom_ = nullptr;
    // right
    QLabel *liveLabel_ = nullptr, *stagePreview_ = nullptr;
    SlideView *preview_ = nullptr;
    QPushButton *btnPvScreen_ = nullptr;
    QPushButton *btnAudOn_ = nullptr, *btnStgOn_ = nullptr;   // under the live preview: screens on/off
    QWidget *mediaBar_ = nullptr;
    QLabel *mediaTime_ = nullptr;
    QSlider *mediaProg_ = nullptr, *mediaVol_ = nullptr;
    QPushButton *btnMediaMute_ = nullptr, *btnBlack_ = nullptr, *btnLogo_ = nullptr, *btnClearText_ = nullptr, *btnClearMedia_ = nullptr;
    QWidget *clearGroupsBox_ = nullptr;
    std::vector<QPushButton *> clearIcons_;   // messages, logo, slide text, media
    QGridLayout *clearGroupsLayout_ = nullptr;
    QTabWidget *rtabs_ = nullptr;
    QWidget *stageScreensBox_ = nullptr;
    QVBoxLayout *stageScreensLayout_ = nullptr;
    QWidget *timerBox_ = nullptr;
    QVBoxLayout *timerLayout_ = nullptr;
    QList<QPair<QString, QLabel *>> timerValues_;
    QPlainTextEdit *stageMsgEdit_ = nullptr;
    QCheckBox *stageFlash_ = nullptr;
    QPushButton *btnMsgShow_ = nullptr;
    QWidget *macroBox_ = nullptr;
    QVBoxLayout *macroLayout_ = nullptr;
    QPointer<ThemeBrowser> themeBrowser_;
    std::vector<QPointer<QToolButton>> defThemeBtns_;
    bool restoringScreens_ = false;
    QString lastExport_;
    Pack::MergeResult lastImport_;
    QMenu *langMenu_ = nullptr;
};
