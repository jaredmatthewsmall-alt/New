// The Shape & Text editor: the default theme, a song's / presentation's / playlist item's own theme,
// or a layout in the theme library. Objects (slide text, text, shapes, images) are drawn on a canvas
// where they can be dragged and resized; the inspector on the right edits the selected one.
#pragma once

#include "core/Common.h"

#include <QDialog>
#include <QTimer>
#include <functional>
#include <vector>

class ControlWindow;
class QComboBox;
class QListWidget;
class QCheckBox;
class QPushButton;
class QTabWidget;
class QLineEdit;
class EdCanvas;

class ThemeEditor : public QDialog {
    Q_OBJECT
public:
    struct Scope { QString id, label; };
    ThemeEditor(ControlWindow *w, std::vector<Scope> scopes, const QString &scope, const Json &sample, int sampleIdx, bool textTab);

    // canvas callbacks
    Json &T();              // the selected object's style (the theme itself for the slide text)
    Json *selObject();      // null for the slide text
    Json &layers();         // theme.objects, with { id: "main" } in it
    QSize dims() const;     // output size in pixels
    QString selected() const { return sel_; }
    void select(const QString &id);
    void changed(bool fillInputs);
    QImage renderCanvas(QSize size);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void done(int r) override;

private:
    Json loadScope(const QString &scope);
    void commit();
    void refresh();          // inspector from the theme
    void renderObjects();
    void addObject(const QString &type, const QString &media = QString());
    void paintPanels();

    ControlWindow *w_;
    QString scope_, sel_ = "main";
    Json theme_, sample_;
    int sampleIdx_ = -1;
    bool lock_ = false;
    bool filling_ = false;
    QTimer commitTimer_;
    static Json clip_;

    struct Bind { std::string key; std::function<void()> load; };
    std::vector<Bind> binds_;
    std::vector<std::pair<QString, QWidget *>> tagged_;   // rows shown only for some objects / fill modes

    QComboBox *scopeBox_ = nullptr, *preset_ = nullptr;
    QListWidget *objList_ = nullptr;
    QPushButton *objDel_ = nullptr, *objDup_ = nullptr, *lockBtn_ = nullptr;
    QCheckBox *thisSlide_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    QWidget *textTab_ = nullptr;
    QLineEdit *objMedia_ = nullptr;
    EdCanvas *canvas_ = nullptr;
    std::vector<std::pair<QPushButton *, std::function<bool()>>> toggles_;
};
