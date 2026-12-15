// The queue of upscaling jobs. They run one at a time on a worker thread, so Pillar stays usable
// (a video can take many minutes); progress and the result come back as signals.
#pragma once

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QSize>
#include <QString>
#include <QThread>
#include <QWaitCondition>

#include <atomic>
#include <functional>
#include <memory>

struct UpscaleJob {
    QString id;
    bool video = false;
    QString source, output;   // output: where to write (a video may end up .mkv instead of .mp4)
    QSize target;
    QString device = "AUTO";
    QString name;             // shown in the list
};

struct UpscaleState {
    UpscaleJob job;
    enum Status { Queued, Preparing, Running, Done, Failed, Cancelled } status = Queued;
    double progress = 0;
    QString detail;           // "frame 120 / 900" or the error
    QString device, encoder, result;
    qint64 started = 0, elapsedMs = 0;
};

class UpscaleJobs : public QObject {
    Q_OBJECT
public:
    explicit UpscaleJobs(QObject *parent = nullptr);
    ~UpscaleJobs() override;

    QString add(UpscaleJob job);
    void cancel(const QString &id);
    void clearFinished();
    QList<UpscaleState> jobs() const;
    UpscaleState job(const QString &id) const;
    bool busy() const;

signals:
    void changed();
    void finished(const QString &id);   // done, failed or cancelled

private:
    class Worker;
    void update(const QString &id, const std::function<void(UpscaleState &)> &f, bool notify = true);
    mutable QMutex mutex_;
    QList<UpscaleState> jobs_;
    QWaitCondition wake_;
    QHash<QString, std::shared_ptr<std::atomic_bool>> cancel_;
    bool quit_ = false;
    Worker *worker_ = nullptr;
};
