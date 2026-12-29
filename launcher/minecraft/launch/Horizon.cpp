#include "Horizon.h"
#include "ElySession.h"
#include "Application.h"
#include "FileSystem.h"
#include "launch/LaunchTask.h"
#include "minecraft/auth/AccountList.h"
#include "settings/SettingsObject.h"
#include <QDir>
#include <QFile>
#include <QProgressDialog>
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUuid>

QString Horizon::directory(const QString& build)
{
    static const QRegularExpression id(R"(^\d{4}-\d\d-\d\d-[a-f0-9]{64}\z)");
    if (!id.match(build).hasMatch())
        return {};
    return QDir::current().absoluteFilePath("horizon/" + build + "/horizon-windows-x64");
}

QString Horizon::version(const QString& build)
{
    auto root = directory(build);
    if (root.isEmpty() || !QFileInfo::exists(root + "/horizon-client.exe") || !QFileInfo::exists(root + "/horizon-prepare.exe"))
        return {};
    QFile lock(root + "/research-lock.json");
    if (!lock.open(QIODevice::ReadOnly))
        return {};
    const auto mc = QJsonDocument::fromJson(lock.readAll()).object().value("minecraft").toObject().value("version").toString();
    static const QRegularExpression release(R"(^\d+(\.\d+){1,2}\z)");
    return release.match(mc).hasMatch() ? mc : QString();
}

void HorizonOwner::executeTask()
{
    const auto accounts = APPLICATION->accounts();
    if (m_session->launchMode != LaunchMode::Normal || m_session->access_token.isEmpty() ||
        (m_session->account_type != "msa" && m_session->account_type != "elyby"))
        return emitFailed(tr("Horizon requires an online Microsoft or Ely.by profile."));

    QString token;
    for (int i = 0; i < accounts->count(); ++i) {
        const auto account = accounts->at(i);
        if (account->accountType() != AccountType::MSA || !account->hasProfile() || !account->ownsMinecraft())
            continue;
        if (m_session->account_type == "msa" && account->profileId() != m_session->uuid)
            continue;
        token = account->accessToken();
        if (account->accountState() == AccountState::Online)
            break;
    }
    if (token.isEmpty())
        return emitFailed(tr("Add a Microsoft account that owns Minecraft: Java Edition. You can still select Ely.by to play."));

    setStatus(tr("Checking Minecraft ownership…"));
    QNetworkRequest request(QUrl("https://api.minecraftservices.com/entitlements/license?requestId=" +
                                 QUuid::createUuid().toString(QUuid::WithoutBraces)));
    request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(20000);
    auto* reply = APPLICATION->network()->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (!reply->error() && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            const auto items = QJsonDocument::fromJson(reply->readAll()).object().value("items").toArray();
            for (const auto& item : items) {
                if (item.toObject().value("name").toString() == "product_minecraft")
                    return emitSucceeded();
            }
        }
        emitFailed(tr("Could not verify Java Edition ownership. Refresh your Microsoft account and retry."));
    });
}

HorizonLaunch::HorizonLaunch(LaunchTask* parent, AuthSessionPtr session, MinecraftTarget::Ptr target, const QString& build)
    : LaunchStep(parent), m_session(session), m_target(target), m_build(build), m_root(Horizon::directory(build))
{
    setAbortable(true);
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, &HorizonLaunch::output);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            emitFailed(m_process.errorString());
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        output();
        if (m_stage == Play)
            m_parent->instance()->setMinecraftRunning(false);
        if (m_cancelled)
            return emitAborted();
        if (m_stage == Check && code == 1 && exit == QProcess::NormalExit)
            return runStage(Prepare);
        if (exit != QProcess::NormalExit || code != 0)
            return emitFailed(tr("Horizon exited with code %1. See the instance log.").arg(code));
        if (m_stage == Play)
            return emitSucceeded();
        m_ready = true;
        emit readyForLaunch();
    });
}

void HorizonLaunch::executeTask()
{
    const auto version = Horizon::version(m_build);
    if (version.isEmpty() || version != m_parent->instance()->getVersionString())
        return emitFailed(tr("Missing or incompatible Horizon build. Install the matching build under Add Instance → Horizon."));
    runStage(Check);
}

void HorizonLaunch::output()
{
    while (m_process.canReadLine() || (m_process.state() == QProcess::NotRunning && m_process.bytesAvailable())) {
        const auto line = m_process.readLine().trimmed();
        if (m_stage == Check || line.isEmpty())
            continue;
        if (m_stage == Prepare && line.startsWith('{')) {
            auto json = QJsonDocument::fromJson(line).object();
            if (json.contains("fraction")) {
                setProgress(qRound(json.value("fraction").toDouble() * 100), 100);
                continue;
            }
            if (json.contains("message"))
                setStatus(json.value("message").toString());
        }
        emit logLine(QString::fromUtf8(line), MessageLevel::Launcher);
    }
}

void HorizonLaunch::runStage(Stage stage)
{
    m_stage = stage;
    auto* instance = m_parent->instance();
    const auto game = QDir(instance->gameRoot()).absolutePath();
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto& key : env.keys())
        if (key.startsWith("HORIZON_", Qt::CaseInsensitive))
            env.remove(key);
    env.insert("HORIZON_HOME", game);
    const auto resources = m_root + "/prepared";
    m_process.setWorkingDirectory(m_root);
    if (stage != Play) {
        QStringList args{ "--output", resources, "--root", m_root };
        if (stage == Check) {
            args << "--check";
        } else {
            const auto java = QFileInfo(FS::ResolveExecutable(instance->settings()->get("JavaPath").toString())).absoluteDir();
            const auto home = QDir::cleanPath(java.absolutePath() + "/..");
            env.insert("JAVA_HOME", home);
            env.insert("PATH", java.absolutePath() + QDir::listSeparator() + env.value("PATH"));
            args << "--prepare" << "--complete" << "--prism-dir" << QDir::currentPath()
                 << "--java-home" << home << "--progress" << "json";
            emit logLine(tr("Preparing Horizon resources. The first run may take several minutes."), MessageLevel::Launcher);
            auto* dialog = new QProgressDialog(tr("Preparing Horizon…"), tr("Cancel"), 0, 100, QApplication::activeWindow());
            dialog->setWindowTitle("Horizon");
            dialog->setAutoClose(false);
            dialog->setAutoReset(false);
            dialog->setMinimumWidth(420);
            connect(dialog, &QProgressDialog::canceled, this, &HorizonLaunch::abort);
            connect(this, &Task::status, dialog, &QProgressDialog::setLabelText);
            connect(this, &Task::progress, dialog, [dialog](qint64 value, qint64) { dialog->setValue(int(value)); });
            connect(&m_process, &QProcess::finished, dialog, &QObject::deleteLater);
            connect(this, &Task::finished, dialog, &QObject::deleteLater);
            dialog->show();
        }
        m_process.setProcessEnvironment(env);
        m_process.start(m_root + "/horizon-prepare.exe", args);
        return;
    }

    const auto uuid = QString(m_session->uuid).remove('-').toLower();
    static const QRegularExpression profileId("^[a-f0-9]{32}\\z");
    if (!profileId.match(uuid).hasMatch())
        return emitFailed(tr("Invalid Minecraft profile ID."));
    QString token = m_session->access_token;
    if (m_session->account_type == "elyby") {
        auto* bridge = new ElySession(uuid, token, this);
        if (!bridge->listen(QHostAddress::LocalHost))
            return emitFailed(bridge->errorString());
        env.insert("HORIZON_API_DISCOVERY", bridge->discoveryUrl());
        token = bridge->ticket();
    }
    QJsonObject session{{"name", m_session->player_name}, {"uuid", uuid}, {"access_token", token}};
    QStringList args{ "--resources", resources, "--game-dir", game, "--home", game, "--session-stdin" };
    const int width = instance->settings()->get("MinecraftWinWidth").toInt();
    const int height = instance->settings()->get("MinecraftWinHeight").toInt();
    if (width > 0 && height > 0)
        args << "--width" << QString::number(width) << "--height" << QString::number(height);
    if (m_target && !m_target->world.isEmpty())
        args << "--quickPlaySingleplayer" << m_target->world;
    else if (m_target && !m_target->address.isEmpty())
        args << "--quickPlayMultiplayer" << m_target->address + ":" + QString::number(m_target->port);
    m_process.setWorkingDirectory(game);
    m_process.setProcessEnvironment(env);
    connect(&m_process, &QProcess::started, this, [this, session] {
        m_parent->setPid(m_process.processId());
        m_parent->instance()->setMinecraftRunning(true);
        m_process.write(QJsonDocument(session).toJson(QJsonDocument::Compact));
        m_process.closeWriteChannel();
    });
    m_process.start(m_root + "/horizon-client.exe", args);
}

void HorizonLaunch::proceed()
{
    if (m_ready) {
        m_ready = false;
        runStage(Play);
    }
}

bool HorizonLaunch::abort()
{
    m_cancelled = true;
    if (m_process.state() != QProcess::NotRunning)
        m_process.kill();
    else
        emitAborted();
    return true;
}

void HorizonLaunch::finalize()
{
    for (auto* child : children())
        if (auto* bridge = qobject_cast<QTcpServer*>(child))
            bridge->deleteLater();
}
