// Interface translations (English source -> 한국어 / 日本語). Text is translated by matching the
// English string, so user content (slides, Bible text, lyrics) is never touched.
#pragma once

#include <QString>
#include <QVariantMap>

namespace I18n {

void setLang(const QString &lang);   // "en", "ko" or "ja"
QString lang();
// Translate an English interface string (exact match, then patterns like "Added “x” to y")
QString t(const QString &english);
inline QString t(const char *english) { return t(QString::fromUtf8(english)); }
// A whole message with markup, with {name} placeholders filled in
QString html(const QString &key, const QVariantMap &vars = {});

}  // namespace I18n

// Short form used throughout the interface code
inline QString tr_(const char *english) { return I18n::t(english); }
inline QString tr_(const QString &english) { return I18n::t(english); }
