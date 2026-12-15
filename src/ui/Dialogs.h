// Small editors: song, presentation/text, one slide. The bigger ones (settings, macros, remote,
// clear groups) are ControlWindow members implemented in Dialogs.cpp.
#pragma once

#include "core/Common.h"

#include <QImage>
#include <QString>
#include <functional>
#include <utility>
#include <vector>

class QWidget;

namespace Dialogs {

struct SongResult {
    bool ok = false, remove = false;
    Json data;   // { title, author, lyrics, arrangement, copyright, ccli }
};
SongResult editSong(QWidget *parent, const Json &song, bool isNew);

struct TextResult {
    bool ok = false, remove = false;
    QString title, text, libId;
};
// libs empty = no library choice
TextResult editText(QWidget *parent, const QString &heading, const QString &title, const QString &text,
                    const std::vector<std::pair<QString, QString>> &libs, const QString &libId, bool canDelete, const QString &saveLabel);

struct SlideResult {
    bool ok = false;
    QString label, text, notes;
};
// preview(label, text, size in pixels): the slide as it will show, redrawn while typing
SlideResult editSlide(QWidget *parent, const QString &heading, const QString &where, const QString &label, const QString &text,
                      const QString &notes, const std::function<QImage(const QString &, const QString &, QSize)> &preview = {});

// Question with Yes/No in the interface language
bool ask(QWidget *parent, const QString &english);

}  // namespace Dialogs
