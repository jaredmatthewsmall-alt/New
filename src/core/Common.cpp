#include "Common.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace pj {

const Json &nullJson() {
    static const Json n = nullptr;
    return n;
}

const Json &at(const Json &j, const char *key) {
    if (!j.is_object()) return nullJson();
    auto it = j.find(key);
    return it == j.end() ? nullJson() : *it;
}

bool truthy(const Json &v) {
    if (v.is_null()) return false;
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) { double d = v.get<double>(); return d != 0 && !std::isnan(d); }
    if (v.is_string()) return !v.get_ref<const std::string &>().empty();
    return true;  // objects and arrays
}

QString toQString(const Json &v, const QString &def) {
    if (v.is_string()) return qs(v.get<std::string>());
    if (v.is_number_integer()) return QString::number(v.get<long long>());
    if (v.is_number()) return QString::number(v.get<double>());
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    return def;
}

double toNumber(const Json &v, double def) {
    if (v.is_number()) return v.get<double>();
    if (v.is_boolean()) return v.get<bool>() ? 1 : 0;
    if (v.is_string()) {
        bool ok = false;
        double d = qs(v.get<std::string>()).trimmed().toDouble(&ok);
        return ok ? d : def;
    }
    return def;
}

QString str(const Json &j, const char *key, const QString &def) { return toQString(at(j, key), def); }
double num(const Json &j, const char *key, double def) { return toNumber(at(j, key), def); }
int integer(const Json &j, const char *key, int def) { return int(std::lround(toNumber(at(j, key), def))); }
bool boolean(const Json &j, const char *key, bool def) {
    const Json &v = at(j, key);
    if (v.is_null()) return def;
    return truthy(v);
}

const Json &path(const Json &j, const std::string &dotted) {
    const Json *cur = &j;
    size_t start = 0;
    while (start <= dotted.size()) {
        size_t dot = dotted.find('.', start);
        std::string key = dotted.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        cur = &at(*cur, key);
        if (cur->is_null() || dot == std::string::npos) return *cur;
        start = dot + 1;
    }
    return *cur;
}

void setPath(Json &j, const std::string &dotted, const Json &value) {
    Json *cur = &j;
    size_t start = 0;
    for (;;) {
        size_t dot = dotted.find('.', start);
        std::string key = dotted.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (!cur->is_object()) *cur = Json::object();
        if (dot == std::string::npos) { (*cur)[key] = value; return; }
        cur = &(*cur)[key];
        start = dot + 1;
    }
}

Json merge(const Json &base, const Json &over) {
    if (!over.is_object()) return base;
    Json out = base.is_object() ? base : Json::object();
    for (auto it = over.begin(); it != over.end(); ++it) {
        auto b = out.find(it.key());
        if (b != out.end() && b->is_object()) *b = merge(*b, it.value());
        else out[it.key()] = it.value();
    }
    return out;
}

Json &arr(Json &j, const char *key) {
    if (!j.is_object()) j = Json::object();
    Json &v = j[key];
    if (!v.is_array()) v = Json::array();
    return v;
}

Json &obj(Json &j, const char *key) {
    if (!j.is_object()) j = Json::object();
    Json &v = j[key];
    if (!v.is_object()) v = Json::object();
    return v;
}

Json *findById(Json &array, const std::string &id) {
    if (!array.is_array()) return nullptr;
    for (auto &e : array)
        if (e.is_object() && toQString(at(e, "id")) == qs(id)) return &e;
    return nullptr;
}

const Json *findById(const Json &array, const std::string &id) {
    if (!array.is_array()) return nullptr;
    for (auto &e : array)
        if (e.is_object() && toQString(at(e, "id")) == qs(id)) return &e;
    return nullptr;
}

}  // namespace pj

std::string uid() {
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string s;
    for (int i = 0; i < 8; ++i) s += digits[QRandomGenerator::global()->bounded(36)];
    return s;
}

QString todayString() { return QDate::currentDate().toString("yyyy-MM-dd"); }

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

QColor hexColor(const QString &hex, double alpha) {
    QString h = hex.trimmed();
    if (h.startsWith('#')) h = h.mid(1);
    if (h.size() == 3) h = QString("%1%1%2%2%3%3").arg(h[0]).arg(h[1]).arg(h[2]);
    bool ok = false;
    uint n = h.left(6).toUInt(&ok, 16);
    if (!ok) n = 0;
    QColor c((n >> 16) & 255, (n >> 8) & 255, n & 255);
    c.setAlphaF(std::clamp(alpha, 0.0, 1.0));
    return c;
}

QString baseName(const QString &path) {
    int i = std::max(path.lastIndexOf('/'), path.lastIndexOf('\\'));
    return i >= 0 ? path.mid(i + 1) : path;
}

QString stripExtension(const QString &name) {
    int i = name.lastIndexOf('.');
    return i > 0 ? name.left(i) : name;
}

bool isVideoPath(const QString &path) {
    static const QRegularExpression re(R"(\.(mp4|webm|mov|m4v|mkv|avi)$)", QRegularExpression::CaseInsensitiveOption);
    return re.match(path).hasMatch();
}

bool isMediaPath(const QString &path) {
    static const QRegularExpression re(R"(\.(jpe?g|png|gif|webp|bmp|mp4|webm|mov|m4v|mkv|avi)$)", QRegularExpression::CaseInsensitiveOption);
    return re.match(path).hasMatch();
}
