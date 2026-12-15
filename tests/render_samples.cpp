// Renders sample slides with every starter theme layout and the text effects to PNG files:
//   render_samples <output folder>
#include "core/Store.h"
#include "core/Themes.h"
#include "render/SlideRenderer.h"

#include <QDir>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>
#include <cstdio>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString("samples");
    QDir().mkpath(out);
    Json settings = Store::defaultSettings();
    settings["theme"] = Themes::fromLegacy(settings);
    const QSize size(960, 540);
    // a colourful picture to show what's behind the effects
    QImage bg(size, QImage::Format_ARGB32_Premultiplied);
    {
        QPainter p(&bg);
        QLinearGradient g(0, 0, size.width(), size.height());
        g.setColorAt(0, QColor("#1b4f9c"));
        g.setColorAt(0.5, QColor("#c0392b"));
        g.setColorAt(1, QColor("#fdc906"));
        p.fillRect(bg.rect(), g);
        p.setBrush(Qt::white);
        for (int i = 0; i < 12; ++i) p.drawEllipse(QPointF(80 * i, 120 + 30 * (i % 4)), 30, 30);
    }
    int n = 0;
    auto save = [&](const QString &name, const Json &payload, bool withBg) {
        Json s = settings;
        Json media;
        if (withBg) media = {{"path", "x"}, {"type", "image"}, {"mode", "background"}};
        QImage img = SlideRenderer::renderImage(size, payload, s, QImage(), withBg ? bg : QImage(), media);
        img.save(out + "/" + name + ".png");
        ++n;
    };
    for (const auto &theme : Themes::starterThemes())
        for (const auto &layout : theme["slides"]) {
            Json payload = Themes::sampleFor(layout["kind"].get<std::string>());
            payload["theme"] = layout["theme"];
            save(QString::fromStdString(theme["id"].get<std::string>() + "-" + layout["id"].get<std::string>()), payload, false);
        }
    Json lyrics = {{"idx", 0}, {"text", "Amazing grace! How sweet the sound\nThat saved a wretch like me!"}};
    for (const char *mode : {"color", "gradient", "cutout", "invertText", "blurText", "invertBg", "blurBg", "fade"}) {
        Json p = lyrics;
        p["theme"] = {{"box", {{"fill", {{"on", true}, {"color", "#000000"}, {"alpha", 0.5}}}, {"radius", 30}, {"x", 10}, {"y", 20}, {"w", 80}, {"h", 60}}},
                      {"text", {{"fillMode", mode}, {"weight", 800}}}};
        save(QString("fill-") + mode, p, true);
    }
    Json bible = {{"idx", 0}, {"text", "For God so loved the world, that he gave his only begotten Son. And this is the record."},
                  {"parts", Json::array({{{"n", 16}, {"text", "For God so loved the world, that he gave his only begotten Son."}}, {{"n", 17}, {"text", "And this is the record."}}})},
                  {"showNumbers", true}, {"reference", "John 3:16-17  ·  KJV"}};
    save("bible-numbers", bible, true);
    Json ko = {{"idx", 0}, {"text", "하나님이 세상을 이처럼 사랑하사 독생자를 주셨으니 이는 그를 믿는 자마다 멸망치 않고 영생을 얻게 하려 하심이니라"},
               {"reference", "요한복음 3:16  ·  KRV"}};
    save("korean", ko, false);
    Json ja = {{"idx", 0}, {"text", "神はそのひとり子を賜わったほどに、この世を愛して下さった。"}, {"reference", "ヨハネ 3:16"}};
    save("japanese", ja, false);
    std::printf("wrote %d samples to %s\n", n, qPrintable(out));
    return 0;
}
