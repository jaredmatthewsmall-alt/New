#include "UpscaleJobs.h"

#include "Upscaler.h"
#include "VideoUpscale.h"
#include "core/Common.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>

class UpscaleJobs::Worker : public QThread {
public:
    explicit Worker(UpscaleJobs *q) : q_(q) {}
    void run() override {
        Upscaler up;
        for (;;) {
            UpscaleJob job;
            std::shared_ptr<std::atomic_bool> stop;
            {
                QMutexLocker lock(&q_->mutex_);
                for (;;) {
                    if (q_->quit_) return;
                    bool found = false;
                    for (auto &s : q_->jobs_)
                        if (s.status == UpscaleState::Queued) { job = s.job; found = true; break; }
                    if (found) break;
                    q_->wake_.wait(&q_->mutex_);
                }
                stop = q_->cancel_.value(job.id);
            }
            runJob(up, job, stop);
        }
    }

private:
    void runJob(Upscaler &up, const UpscaleJob &job, const std::shared_ptr<std::atomic_bool> &stop) {
        const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
        auto set = [&](const std::function<void(UpscaleState &)> &f, bool notify = true) { q_->update(job.id, f, notify); };
        set([&](UpscaleState &s) { s.status = UpscaleState::Preparing; s.started = t0; s.detail = "Preparing the model (the first time can take a minute)"; });
        if (!up.isOpen() || (job.device != "AUTO" && job.device != up.device())) {
            QString err;
            if (!up.open(job.device, &err) && !(job.device != "AUTO" && up.open("AUTO", &err))) {
                set([&](UpscaleState &s) { s.status = UpscaleState::Failed; s.detail = err; });
                emitFinished(job.id);
                return;
            }
        }
        const QString dev = Upscale::kind(up.device()) + " · " + up.deviceLabel();
        set([&](UpscaleState &s) { s.status = UpscaleState::Running; s.device = dev; s.detail.clear(); });
        QElapsedTimer tick;
        tick.start();
        auto progress = [&](double f, const QString &text) {
            if (tick.elapsed() > 150 || f >= 1.0) {
                tick.restart();
                set([&](UpscaleState &s) { s.progress = f; s.detail = text; s.elapsedMs = QDateTime::currentMSecsSinceEpoch() - t0; });
            }
            return !(stop && stop->load());
        };

        if (!job.video) {
            QImageReader reader(job.source);
            reader.setAutoTransform(true);   // photos taken sideways stay upright
            const QImage img = reader.read();
            if (img.isNull()) {
                set([&](UpscaleState &s) { s.status = UpscaleState::Failed; s.detail = "Can't read the picture: " + reader.errorString(); });
                emitFinished(job.id);
                return;
            }
            const QImage big = up.upscaleTo(img, job.target, [&](double f) { return progress(f, QString()); });
            if (big.isNull()) {
                const bool cancelled = stop && stop->load();
                set([&](UpscaleState &s) { s.status = cancelled ? UpscaleState::Cancelled : UpscaleState::Failed; s.detail = cancelled ? QString("Cancelled") : QString("The upscaler stopped"); });
                emitFinished(job.id);
                return;
            }
            QImageWriter w(job.output);
            const QString ext = QFileInfo(job.output).suffix().toLower();
            if (ext == "jpg" || ext == "jpeg") w.setQuality(95);
            if (ext == "webp") w.setQuality(95);
            if (!w.write(big)) {
                set([&](UpscaleState &s) { s.status = UpscaleState::Failed; s.detail = "Can't save the picture: " + w.errorString(); });
                emitFinished(job.id);
                return;
            }
            set([&](UpscaleState &s) {
                s.status = UpscaleState::Done;
                s.progress = 1;
                s.result = job.output;
                s.elapsedMs = QDateTime::currentMSecsSinceEpoch() - t0;
                s.detail = QString("%1×%2").arg(big.width()).arg(big.height());
            });
        } else {
            const VideoUpscale::Result r = VideoUpscale::run(up, job.source, job.output, job.target, progress);
            set([&](UpscaleState &s) {
                s.elapsedMs = QDateTime::currentMSecsSinceEpoch() - t0;
                s.encoder = r.encoder;
                if (r.ok) {
                    s.status = UpscaleState::Done;
                    s.progress = 1;
                    s.result = r.path;
                    s.detail = QString("%1 frames").arg(r.frames);
                } else {
                    s.status = r.cancelled ? UpscaleState::Cancelled : UpscaleState::Failed;
                    s.detail = r.error;
                }
            });
        }
        emitFinished(job.id);
    }
    void emitFinished(const QString &id) {
        QMetaObject::invokeMethod(q_, [q = q_, id] { emit q->finished(id); }, Qt::QueuedConnection);
    }
    UpscaleJobs *q_;
};

UpscaleJobs::UpscaleJobs(QObject *parent) : QObject(parent) {
    worker_ = new Worker(this);
    worker_->start(QThread::LowPriority);   // the projectors and the interface come first
}

UpscaleJobs::~UpscaleJobs() {
    {
        QMutexLocker lock(&mutex_);
        quit_ = true;
        for (auto &c : cancel_) c->store(true);
    }
    wake_.wakeAll();
    worker_->wait();
    delete worker_;
}

QString UpscaleJobs::add(UpscaleJob job) {
    if (job.id.isEmpty()) job.id = QString::fromStdString(uid());
    {
        QMutexLocker lock(&mutex_);
        UpscaleState s;
        s.job = job;
        jobs_.append(s);
        cancel_[job.id] = std::make_shared<std::atomic_bool>(false);
    }
    wake_.wakeAll();
    emit changed();
    return job.id;
}

void UpscaleJobs::cancel(const QString &id) {
    bool wasQueued = false;
    {
        QMutexLocker lock(&mutex_);
        if (auto c = cancel_.value(id)) c->store(true);
        for (auto &s : jobs_)
            if (s.job.id == id && s.status == UpscaleState::Queued) {
                s.status = UpscaleState::Cancelled;
                s.detail = "Cancelled";
                wasQueued = true;
            }
    }
    emit changed();
    if (wasQueued) emit finished(id);
}

void UpscaleJobs::clearFinished() {
    {
        QMutexLocker lock(&mutex_);
        for (int i = jobs_.size() - 1; i >= 0; --i)
            if (jobs_[i].status >= UpscaleState::Done) {
                cancel_.remove(jobs_[i].job.id);
                jobs_.removeAt(i);
            }
    }
    emit changed();
}

QList<UpscaleState> UpscaleJobs::jobs() const {
    QMutexLocker lock(&mutex_);
    return jobs_;
}

UpscaleState UpscaleJobs::job(const QString &id) const {
    QMutexLocker lock(&mutex_);
    for (const auto &s : jobs_)
        if (s.job.id == id) return s;
    return UpscaleState();
}

bool UpscaleJobs::busy() const {
    QMutexLocker lock(&mutex_);
    for (const auto &s : jobs_)
        if (s.status < UpscaleState::Done) return true;
    return false;
}

void UpscaleJobs::update(const QString &id, const std::function<void(UpscaleState &)> &f, bool notify) {
    {
        QMutexLocker lock(&mutex_);
        for (auto &s : jobs_)
            if (s.job.id == id) f(s);
    }
    if (notify) QMetaObject::invokeMethod(this, [this] { emit changed(); }, Qt::QueuedConnection);
}
