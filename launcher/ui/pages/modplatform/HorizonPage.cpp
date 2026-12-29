#include "HorizonPage.h"
#include "Application.h"
#include "meta/Version.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "minecraft/launch/Horizon.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QFile>
#include <QProcess>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

namespace {
QString local(const char* en, const char* ru)
{
    return QString::fromUtf8(QLocale().language() == QLocale::Russian ? ru : en);
}

QString unpack(const QString& build, const QByteArray& archive)
{
    if (QCryptographicHash::hash(archive, QCryptographicHash::Sha256).toHex() != build.right(64).toLatin1())
        return local("Checksum mismatch. Refresh the list.", "Контрольная сумма не совпала. Обновите список.");
    QDir root("horizon");
    if (!root.mkpath("."))
        return local("Cannot create Horizon folder.", "Не удалось создать папку Horizon.");
    QTemporaryDir tmp(root.absoluteFilePath("download-XXXXXX"));
    QFile zip(tmp.filePath("client.zip"));
    if (!tmp.isValid() || !zip.open(QIODevice::WriteOnly) || zip.write(archive) != archive.size())
        return local("Cannot save the archive.", "Не удалось сохранить архив.");
    zip.close();
    QProcess tar;
    tar.setWorkingDirectory(tmp.path());
    tar.start(qEnvironmentVariable("SystemRoot") + "/System32/tar.exe", {"-xf", "client.zip"});
    if (!tar.waitForFinished(180000) || tar.exitStatus() != QProcess::NormalExit || tar.exitCode() != 0)
        return local("Could not extract Horizon.", "Не удалось распаковать Horizon.");
    zip.remove();
    const auto folder = tmp.filePath("horizon-windows-x64");
    QString mc;
    for (auto program : {"horizon-prepare.exe", "horizon-client.exe"}) {
        QProcess probe;
        probe.setWorkingDirectory(folder);
        probe.start(folder + "/" + program, {"--launch-api"});
        if (!probe.waitForFinished(20000) || probe.exitCode() != 0)
            return local("Launch API unavailable.", "Не удалось прочитать Launch API.");
        auto api = QJsonDocument::fromJson(probe.readAllStandardOutput()).object();
        auto version = api.value("minecraft").toString();
        if (!api.value("launch_api").toString().startsWith("0.1.") || version.isEmpty() || (!mc.isEmpty() && mc != version))
            return local("Incompatible Launch API.", "Несовместимая версия Launch API.");
        mc = version;
    }
    if (!root.rename(tmp.path(), root.absoluteFilePath(build)))
        return local("Cannot install this build.", "Не удалось установить сборку.");
    tmp.setAutoRemove(false);
    return {};
}
}

QIcon HorizonPage::icon() const
{
    QPixmap pix(64, 64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#323232"));
    p.drawRoundedRect(2, 2, 60, 60, 14, 14);
    p.setBrush(QColor("#efaa77"));
    p.drawChord(14, 16, 36, 36, 0, 180 * 16);
    p.setBrush(QColor("#f9e1c9"));
    p.drawRoundedRect(10, 38, 44, 4, 2, 2);
    p.drawRoundedRect(19, 46, 26, 4, 2, 2);
    return QIcon(pix);
}

HorizonPage::HorizonPage(NewInstanceDialog* dialog) : m_dialog(dialog)
{
    auto* layout = new QVBoxLayout(this);
    auto* row = new QHBoxLayout;
    auto* title = new QLabel("<h2>Horizon</h2>");
    row->addWidget(title);
    row->addStretch();
    row->addWidget(new QLabel("Rust   /   Windows x64"));
    m_refresh = new QPushButton(local("Refresh", "Обновить"));
    row->addWidget(m_refresh);
    layout->addLayout(row);
    m_list = new QTreeWidget;
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    m_list->setHeaderLabels({local("Nightly build", "Ночная сборка"), "Minecraft", local("Status", "Состояние")});
    m_list->setColumnWidth(0, 150);
    m_list->setColumnWidth(1, 155);
    layout->addWidget(m_list, 1);
    m_progress = new QProgressBar;
    m_progress->hide();
    layout->addWidget(m_progress);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    auto* help = new QLabel(local("Requires a Microsoft account that owns Java Edition. Choose Microsoft or Ely.by to play. Java is used for preparation only. Java mods do not work in Horizon.",
        "Нужен аккаунт Microsoft с Java Edition. Для игры выберите Microsoft или Ely.by. Java нужна только для подготовки. Моды Java в Horizon не работают."));
    help->setWordWrap(true);
    help->setMargin(8);
    layout->addWidget(help);
    m_install = new QPushButton(local("Download build", "Скачать сборку"));
    layout->addWidget(m_install, 0, Qt::AlignRight);
    connect(m_refresh, &QPushButton::clicked, this, &HorizonPage::refresh);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &HorizonPage::select);
    connect(m_install, &QPushButton::clicked, this, &HorizonPage::install);
}

HorizonPage::~HorizonPage()
{
    if (m_request) {
        disconnect(m_request, nullptr, this, nullptr);
        m_request->abort();
    }
}

void HorizonPage::openedImpl()
{
    if (!m_initialized)
        refresh();
    else
        select();
}

void HorizonPage::busy(bool value)
{
    m_busy = value;
    m_list->setEnabled(!value);
    m_refresh->setEnabled(!value);
    m_progress->setVisible(value);
    m_progress->setRange(0, 0);
    select();
}

void HorizonPage::select()
{
    if (!isOpened)
        return;
    auto* item = m_list->currentItem();
    auto build = item ? item->data(0, Qt::UserRole).toString() : QString();
    const auto mc = Horizon::version(build);
    m_install->setEnabled(!m_busy && item && mc.isEmpty() && !item->data(1, Qt::UserRole).toString().isEmpty());
    if (m_busy || mc.isEmpty())
        return m_dialog->setSuggestedPack();
    auto* task = new VanillaCreationTask(std::make_shared<Meta::Version>("net.minecraft", mc));
    task->setHorizonBuild(build);
    m_dialog->setSuggestedPack("Horizon " + mc + " (" + build.left(10) + ")", task);
    m_dialog->setSuggestedIcon("default");
}

void HorizonPage::refresh()
{
    m_initialized = true;
    busy(true);
    m_list->clear();
    const auto folders = QDir("horizon").entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
    for (const auto& build : folders) {
        auto mc = Horizon::version(build);
        if (!mc.isEmpty()) {
            auto* item = new QTreeWidgetItem(m_list, {build.left(10), mc, local("Installed", "Установлена")});
            item->setData(0, Qt::UserRole, build);
        }
    }
    m_status->setText(local("Checking releases…", "Проверяю список релизов…"));
    QNetworkRequest req(QUrl("https://api.github.com/repos/horizon-rust/horizon/releases?per_page=50"));
    req.setRawHeader("User-Agent", "FreesmLauncher-Horizon");
    req.setTransferTimeout(20000);
    auto* reply = APPLICATION->network()->get(req);
    m_request = reply;
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        auto releases = QJsonDocument::fromJson(reply->readAll()).array();
        static const QRegularExpression date(R"(\d{4}-\d\d-\d\d)");
        int found = 0;
        for (auto entry : releases) {
            auto release = entry.toObject();
            auto tag = release.value("tag_name").toString();
            auto day = date.match(tag == "nightly" ? release.value("name").toString() : tag).captured();
            if (day.isEmpty() || (tag != "nightly" && tag != "nightly-" + day))
                continue;
            const auto assets = release.value("assets").toArray();
            for (auto value : assets) {
                auto asset = value.toObject();
                auto digest = asset.value("digest").toString();
                if (asset.value("name").toString() != "horizon-windows-x64.zip" || !digest.startsWith("sha256:"))
                    continue;
                auto build = day + "-" + digest.mid(7);
                if (Horizon::directory(build).isEmpty())
                    continue;
                ++found;
                if (!Horizon::version(build).isEmpty())
                    continue;
                auto size = QString::number(asset.value("size").toInteger() / 1048576) + " MB";
                auto* item = new QTreeWidgetItem(m_list, {day, local("After download", "После загрузки"), size});
                item->setData(0, Qt::UserRole, build);
                item->setData(1, Qt::UserRole, tag);
            }
        }
        m_status->setText(found ? local("Select an installed build and press OK, or download a new one.",
                                        "Выберите установленную сборку и нажмите ОК или загрузите новую.")
                                : local("GitHub unavailable. You can use installed builds.", "Список GitHub недоступен. Можно выбрать установленную сборку."));
        m_list->sortItems(0, Qt::DescendingOrder);
        m_list->setCurrentItem(m_list->topLevelItem(0));
        busy(false);
    });
}

void HorizonPage::install()
{
    auto* item = m_list->currentItem();
    if (!item || m_busy)
        return;
    auto build = item->data(0, Qt::UserRole).toString();
    auto tag = item->data(1, Qt::UserRole).toString();
    busy(true);
    m_status->setText(local("Downloading Horizon…", "Загрузка Horizon…"));
    QNetworkRequest req(QUrl("https://github.com/horizon-rust/horizon/releases/download/" + tag + "/horizon-windows-x64.zip"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(60000);
    auto* reply = APPLICATION->network()->get(req);
    m_request = reply;
    connect(reply, &QNetworkReply::downloadProgress, this, [this, reply](qint64 bytes, qint64 total) {
        if (bytes > 512LL * 1024 * 1024)
            reply->abort();
        if (total > 0) {
            m_progress->setRange(0, 100);
            m_progress->setValue(int(bytes * 100 / total));
        }
    });
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, this, [this, item, build, reply] {
        if (reply->error()) {
            busy(false);
            return m_status->setText(reply->errorString());
        }
        m_progress->setRange(0, 0);
        m_status->setText(local("Verifying SHA-256 and Launch API…", "Проверка SHA-256 и Launch API…"));
        auto* watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcher<QString>::finished, this, [this, item, build, watcher] {
            watcher->deleteLater();
            auto mc = Horizon::version(build);
            if (!mc.isEmpty()) {
                item->setText(1, mc);
                item->setText(2, local("Installed", "Установлена"));
                m_status->setText(local("Ready. Press OK to create the instance.", "Готово. Нажмите ОК для создания сборки."));
            } else {
                m_status->setText(watcher->result().isEmpty() ? local("Unsupported version.", "Версия не поддерживается.") : watcher->result());
            }
            busy(false);
        });
        watcher->setFuture(QtConcurrent::run(unpack, build, reply->readAll()));
    });
}
