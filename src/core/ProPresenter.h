// Importing ProPresenter documents: ProPresenter 7 (and later) .pro files, ProPresenter 6 and 5 XML
// .pro6/.pro5 files, and .proBundle archives (a document with its pictures and videos).
//
// ProPresenter 7 files are protocol buffers. The field numbers used here come from the community
// description of the format (greyshirtguy/ProPresenter7-Proto, MIT licence); Renewed Vision does not
// publish it. Only what Pillar can use is read: the groups and their slides' words, slide notes,
// pictures and videos on slides, the arrangement, and the CCLI details.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace ProPresenter {

struct Document {
    QString title, author, copyright, ccli, category;
    QString text;           // in Pillar's slide text ([Group], blank line between slides, @media, // notes)
    QString arrangement;    // group names, comma separated, when ProPresenter plays them in another order
    bool song = true;       // only words: a song; with pictures or videos: a presentation
    int slides = 0;
    int media = 0;
    QStringList missingMedia;   // pictures/videos it names that aren't on this computer (left out)
};

enum class Format { Unknown, Pro7, Pro6, Bundle };

// What kind of ProPresenter file these bytes start (the whole file for Pro7: its check parses it)
Format detect(const QByteArray &data);

// One document. `mediaDirs` are searched (by file name) for pictures and videos that aren't where the
// document says (it was made on another computer).
bool read(const QByteArray &data, const QString &fileName, const QStringList &mediaDirs, Document *out, QString *error);

// A .proBundle (or any zip of ProPresenter documents): unpacked under `unpackDir`, its media used from there
bool readBundle(const QString &path, const QString &unpackDir, QList<Document> *out, QString *error);

// A file: bundle or single document
bool readFile(const QString &path, const QString &unpackDir, QList<Document> *out, QString *error);

// A ProPresenter file, by its name and (for .pro, which ChordPro files also use) its contents
bool isProPresenterFile(const QString &path);

// The words of a slide's RTF text
QString rtfToText(const QByteArray &rtf);
// The words of ProPresenter 6 for Windows' XAML text (WinFlowData)
QString flowToText(const QString &xaml);

}  // namespace ProPresenter
