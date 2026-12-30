#pragma once
#include "ExternalUpdater.h"
#include <QPointer>
#include <QVersionNumber>
#include <QUrl>

class HorizonUpdater final : public ExternalUpdater {
public:
    explicit HorizonUpdater(QWidget* window);
    void checkForUpdates() override;
    bool getAutomaticallyChecksForUpdates() override;
    double getUpdateCheckInterval() override;
    bool getBetaAllowed() override { return false; }
    void setAutomaticallyChecksForUpdates(bool value) override;
    void setUpdateCheckInterval(double seconds) override;
    void setBetaAllowed(bool) override {}
    static QVersionNumber version(const QString& tag);

private:
    void check(bool manual);
    void download(const QUrl& url, QByteArray hash, qint64 size);
    void finish(const QString& message);
    QPointer<QWidget> m_parent;
    bool m_busy = false;
    bool m_manual = false;
    QString m_ready;
    QByteArray m_hash;
};
