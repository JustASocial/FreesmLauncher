#include "minecraft/launch/HorizonLanguage.h"
#include "Horizon.h"
#include "ElySession.h"
#include "ElyTextures.h"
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
#include <QSettings>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QUuid>

QString Horizon::managerHome()
{
    return QDir::current().absoluteFilePath("horizon/official");
}

QString Horizon::cli()
{
    return QCoreApplication::applicationDirPath() + "/runtime/horizon-launcher.exe";
}

void Horizon::configure(QProcess& process, const QString& game)
{
    auto env = QProcessEnvironment::systemEnvironment();
    for (const auto& key : env.keys())
        if (key.startsWith("HORIZON_", Qt::CaseInsensitive))
            env.remove(key);
    env.insert("HORIZON_HOME", game);
    env.insert("HORIZON_LAUNCHER_HOME", managerHome());
    env.insert("HORIZON_LAUNCHER_NO_SELF_UPDATE", "1");
    QDir().mkpath(game);
    process.setWorkingDirectory(QCoreApplication::applicationDirPath() + "/runtime");
    process.setProcessEnvironment(env);
    process.setProgram(cli());
}

static QString nativeKey(const QString& game, const QString& build)
{
    return QCryptographicHash::hash((QDir(game).absolutePath() + "/" + build).toUtf8(), QCryptographicHash::Sha256).toHex();
}

QString Horizon::nativeVersion(const QString& game, const QString& build)
{
    QSettings settings(managerHome() + "/native.ini", QSettings::IniFormat);
    const auto tag = settings.value(nativeKey(game, build)).toString();
    static const QRegularExpression native(R"(^native-[a-f0-9]{7}-[a-f0-9]{12}\z)");
    return native.match(tag).hasMatch() ? tag : QString();
}

void Horizon::saveNativeVersion(const QString& game, const QString& build, const QString& tag)
{
    QSettings settings(managerHome() + "/native.ini", QSettings::IniFormat);
    settings.setValue(nativeKey(game, build), tag);
}

QString Horizon::baseTag(const QString& build)
{
    static const QRegularExpression nightly(R"(^nightly-\d{4}-\d\d-\d\d-[a-f0-9]{7,40}\z)");
    if (nightly.match(build).hasMatch())
        return build;
    if (build == "2026-12-29-b485bfb5b8cc60ed08fb0fea25b73107ba441b1c8bd22e7240d26ca2b8a713ea")
        return "nightly-2026-12-29-fbf1ec3";
    return {};
}

QString Horizon::directory(const QString& build)
{
    static const QRegularExpression id(R"(^\d{4}-\d\d-\d\d-[a-f0-9]{64}\z)");
    if (build == baseTag(build) && !build.isEmpty())
        return managerHome() + "/versions/" + build;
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

void HorizonProfile::executeTask()
{
    if (m_session->launchMode != LaunchMode::Normal || m_session->access_token.isEmpty() ||
        (m_session->account_type != "msa" && m_session->account_type != "elyby"))
        return emitFailed(hzText("Horizon requires an online Microsoft or Ely.by profile.", "Для Horizon нужен онлайн-профиль Microsoft или Ely.by."));
    emit logLine(hzText("Horizon profile: %1", "Профиль Horizon · %1").arg(m_session->account_type == "elyby" ? "Ely.by" : "Microsoft"), MessageLevel::Launcher);
    emitSucceeded();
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
            return emitFailed(hzText("Horizon exited with code %1. See the instance log.", "Horizon завершился с кодом %1. Подробности в журнале сборки.").arg(code));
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
        return emitFailed(hzText("Missing or incompatible Horizon build. Install the matching build under Add Instance → Horizon.", "Сборка Horizon отсутствует или несовместима. Установите нужную версию через «Добавить сборку → Horizon»."));
    if (m_session->account_type == "elyby") {
        m_textures = new ElyTextures(this);
        m_textures->fetch(QString(m_session->uuid).remove('-').toLower(), [this] {
            if (m_waitingForSkin && !m_cancelled) {
                m_waitingForSkin = false;
                runStage(Play);
            }
        });
    }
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
            emit logLine(hzText("Preparing Horizon resources. The first run may take several minutes.", "Подготовка ресурсов Horizon. Первый запуск может занять несколько минут."), MessageLevel::Launcher);
            auto* dialog = new QProgressDialog(hzText("Preparing Horizon…", "Подготовка Horizon…"), hzText("Cancel", "Отмена"), 0, 100, QApplication::activeWindow());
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
        return emitFailed(hzText("Invalid Minecraft profile ID.", "Некорректный ID профиля Minecraft."));
    QString token = m_session->access_token;
    auto executable = m_root + "/horizon-client.exe";
    const auto nativeTag = Horizon::nativeVersion(game, m_build);
    if (!nativeTag.isEmpty()) {
        auto folder = Horizon::managerHome() + "/versions/" + nativeTag;
        if (!QFileInfo::exists(folder + "/native-mods.json"))
            return emitFailed(hzText("Native Horizon build missing. Rebuild it on the Mods page.", "Отсутствует сборка Native. Пересоберите её на странице модов."));
        executable = folder + "/horizon-client.exe";
    }
    const bool useElyClient = m_session->account_type == "elyby" && nativeTag.isEmpty() &&
                              Horizon::baseTag(m_build) == "nightly-2026-12-20-c666da0";
    const auto ely264 = QCoreApplication::applicationDirPath() + "/runtime/ely-26.4.1/horizon-client.exe";
    const bool nativeEly264 = m_session->account_type == "elyby" && nativeTag.isEmpty() &&
        Horizon::baseTag(m_build) == "nightly-2026-12-29-fbf1ec3" && QFileInfo::exists(ely264);
    if (m_textures)
        m_textures->apply(env);
    if (useElyClient) {
        executable = QCoreApplication::applicationDirPath() + "/runtime/ely/horizon-client.exe";
        env.insert("HORIZON_AUTH_PROVIDER", "elyby");
        emit logLine("Elyhorizon 1.1.1 / Minecraft 26.3", MessageLevel::Launcher);
    } else if (m_session->account_type == "elyby") {
        if (nativeEly264)
            executable = ely264;
        emit logLine(hzText("Ely.by profile and skins", "Профиль и скины Ely.by") + " / Minecraft " + Horizon::version(m_build), MessageLevel::Launcher);
        auto* bridge = new ElySession(uuid, token, this);
        if (!bridge->listen(QHostAddress::LocalHost))
            return emitFailed(bridge->errorString());
        env.insert("HORIZON_API_DISCOVERY", bridge->discoveryUrl());
        token = bridge->ticket();
    }
    QJsonObject session{{"name", m_session->player_name}, {"uuid", uuid}, {"access_token", token}};
    if (useElyClient || nativeEly264)
        session.insert("user_type", "elyby");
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
    m_process.start(executable, args);
}

void HorizonLaunch::proceed()
{
    if (m_ready) {
        m_ready = false;
        if (m_textures && m_textures->pending()) {
            m_waitingForSkin = true;
            return;
        }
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
