#include "HorizonUpdater.h"
#include "Application.h"
#include "minecraft/launch/HorizonLanguage.h"
#include "settings/SettingsObject.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QTimer>

namespace {
constexpr auto currentRelease = "horizon-v3.1.0.1";
constexpr auto repo = "JustASocial/FreesmLauncher";
constexpr auto setup = "Freesm-Horizon-x64-Setup.exe";

QString failed()
{
    return hzText("Could not verify the Horizon update. Your installation is unchanged.",
                  "Не удалось проверить обновление Horizon. Текущая установка сохранена.");
}
}

QVersionNumber HorizonUpdater::version(const QString& tag)
{
    static const QRegularExpression pattern(R"(^horizon-v([0-9]+\.[0-9]+\.[0-9]+\.[0-9]+)\z)");
    auto match = pattern.match(tag);
    if (!match.hasMatch()) return {};
    auto v = QVersionNumber::fromString(match.captured(1));
    return v.segmentCount() == 4 ? v : QVersionNumber{};
}

HorizonUpdater::HorizonUpdater(QWidget* window) : m_parent(window)
{
    const QDir cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/updates");
    for (const auto& file : cache.entryInfoList({"Freesm-Horizon-??????.exe"}, QDir::Files | QDir::NoSymLinks))
        if (file.lastModified().daysTo(QDateTime::currentDateTime()) > 1)
            QFile::remove(file.absoluteFilePath());
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { check(false); });
    timer->start(15 * 60 * 1000);
    QTimer::singleShot(15000, this, [this] { check(false); });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_ready.isEmpty() || !APPLICATION->updatesAreAllowed()) return;
        const auto install = QCoreApplication::applicationDirPath();
        QFile package(m_ready);
        QCryptographicHash digest(QCryptographicHash::Sha256);
        if (!QFile::exists(install + "/.freesm-horizon") || !package.open(QIODevice::ReadOnly) ||
            !digest.addData(&package) || digest.result() != m_hash) {
            qWarning() << "Horizon update rejected on exit";
            return;
        }
        QProcess updater;
        auto env = QProcessEnvironment::systemEnvironment();
        env.remove("FH_INSTALLER_ARCHIVE");
        updater.setProcessEnvironment(env);
        updater.setWorkingDirectory(QFileInfo(m_ready).absolutePath());
        updater.setProgram(m_ready);
        updater.setArguments({"--extract", install});
        if (!updater.startDetached())
            qWarning() << "Horizon updater could not start";
    });
}

void HorizonUpdater::checkForUpdates() { check(true); }
bool HorizonUpdater::getAutomaticallyChecksForUpdates() { return APPLICATION->settings()->get("HorizonAutoUpdate").toBool(); }
double HorizonUpdater::getUpdateCheckInterval() { return APPLICATION->settings()->get("HorizonUpdateInterval").toInt(); }
void HorizonUpdater::setAutomaticallyChecksForUpdates(bool value)
{
    APPLICATION->settings()->set("HorizonAutoUpdate", value);
    if (!value && !m_manual) {
        if (!m_ready.isEmpty()) QFile::remove(m_ready);
        m_ready.clear();
    }
}
void HorizonUpdater::setUpdateCheckInterval(double seconds)
{
    APPLICATION->settings()->set("HorizonUpdateInterval", qBound(3600, int(seconds), 2592000));
}

void HorizonUpdater::finish(const QString& message)
{
    m_busy = false;
    emit canCheckForUpdatesChanged(APPLICATION->updatesAreAllowed());
    if (m_manual)
        QMessageBox::information(m_parent, "Freesm Horizon", message);
    else
        qInfo() << "Horizon updater:" << message;
}

void HorizonUpdater::check(bool manual)
{
    if (m_busy || !APPLICATION->updatesAreAllowed()) return;
    if (!m_ready.isEmpty()) {
        if (manual) QMessageBox::information(m_parent, "Freesm Horizon", hzText("Ready to update on exit.", "Обновление готово. Закройте лаунчер для установки."));
        return;
    }
    const auto now = QDateTime::currentSecsSinceEpoch();
    const auto last = APPLICATION->settings()->get("HorizonLastCheck").toLongLong();
    if (!manual && (!getAutomaticallyChecksForUpdates() || (now >= last && now - last < getUpdateCheckInterval())))
        return;
    m_manual = manual;
    m_busy = true;
    emit canCheckForUpdatesChanged(false);
    QNetworkRequest req(QUrl(QString("https://api.github.com/repos/%1/releases/latest").arg(repo)));
    req.setTransferTimeout(20000);
    req.setRawHeader("User-Agent", "Freesm-Horizon");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    auto* reply = APPLICATION->network()->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, now] {
        reply->deleteLater();
        if (reply->error() || reply->bytesAvailable() > 2097152) return finish(failed());
        const auto release = QJsonDocument::fromJson(reply->readAll()).object();
        const auto tag = release["tag_name"].toString();
        const auto v = version(tag);
        if (v.isNull() || release["prerelease"].toBool(true) || release["draft"].toBool(true))
            return finish(failed());
        APPLICATION->settings()->set("HorizonLastCheck", now);
        if (v <= version(currentRelease))
            return finish(hzText("Freesm Horizon is up to date.", "Установлена последняя версия Freesm Horizon."));
        const auto expected = QString("https://github.com/%1/releases/download/%2/%3").arg(repo, tag, setup);
        for (const auto& entry : release["assets"].toArray()) {
            auto asset = entry.toObject();
            if (asset["browser_download_url"].toString() != expected || asset["name"].toString() != setup)
                continue;
            const auto digest = asset["digest"].toString();
            const auto length = asset["size"].toInteger();
            if (!QRegularExpression(R"(^sha256:[0-9a-f]{64}\z)").match(digest).hasMatch() ||
                length < 1000000 || length > 2000000000)
                return finish(failed());
            return download(QUrl(expected), QByteArray::fromHex(digest.mid(7).toLatin1()), length);
        }
        finish(failed());
    });
}

void HorizonUpdater::download(const QUrl& url, QByteArray hash, qint64 size)
{
    const auto cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/updates";
    if (!QDir().mkpath(cache)) return finish(failed());
    auto* file = new QTemporaryFile(cache + "/Freesm-Horizon-XXXXXX.exe", this);
    if (!file->open()) return finish(failed());
    QNetworkRequest request(url);
    request.setTransferTimeout(60000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto* reply = APPLICATION->network()->get(request);
    reply->setReadBufferSize(1024 * 1024);
    auto digest = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, file, digest, size] {
        auto block = reply->readAll();
        if ((!m_manual && !getAutomaticallyChecksForUpdates()) || file->size() + block.size() > size ||
            file->write(block) != block.size())
            return reply->abort();
        digest->addData(block);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, size, hash, digest] {
        reply->deleteLater();
        file->deleteLater();
        if (reply->error() || !file->flush() || file->size() != size || digest->result() != hash ||
            (!m_manual && !getAutomaticallyChecksForUpdates()))
            return finish(failed());
        file->setAutoRemove(false);
        file->close();
        m_ready = file->fileName();
        m_hash = hash;
        finish(hzText("Update verified. Close the launcher to install it.", "Обновление проверено. Закройте лаунчер для установки."));
    });
}
