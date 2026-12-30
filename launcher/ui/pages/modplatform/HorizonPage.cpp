#include "minecraft/launch/HorizonLanguage.h"
#include "HorizonPage.h"
#include "Application.h"
#include "meta/Version.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "minecraft/launch/Horizon.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QFile>
#include <QProcess>
#include <QLocale>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
QString local(const char* en, const char* ru)
{
    return hzText(en, ru);
}

QHash<QString, QString> gameVersions()
{
    QHash<QString, QString> games;
    QDir dist(Horizon::managerHome() + "/dist");
    for (const auto& sub : dist.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile f(dist.filePath(sub + "/releases.json"));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        auto envelope = QJsonDocument::fromJson(f.readAll()).object();
        auto payload = QByteArray::fromBase64(envelope.value("payload").toString().toLatin1());
        const auto tags = QJsonDocument::fromJson(payload).object().value("tags").toArray();
        for (auto tag : tags) {
            auto release = tag.toObject();
            games.insert(release.value("tag").toString(), release.value("minecraft").toString());
        }
    }
    return games;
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
    m_list->setHeaderLabels({local("Build", "Сборка"), "Minecraft", local("Status", "Состояние")});
    m_list->setColumnWidth(0, 205);
    m_list->setColumnWidth(1, 100);
    layout->addWidget(m_list, 1);
    m_progress = new QProgressBar;
    m_progress->hide();
    layout->addWidget(m_progress);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    auto* help = new QLabel(local("Use your own Java Edition game files. Sign in with Ely.by or Microsoft. Ely.by skins work on 26.3 and 26.4.1. Install Horizon mods under Edit → Mods.",
        "Нужны файлы вашей копии Java Edition. Вход через Ely.by или Microsoft. Скины Ely.by доступны на 26.3 и 26.4.1. Моды доступны в разделе «Изменить → Моды»."));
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
    if (m_request && m_request->state() != QProcess::NotRunning) {
        disconnect(m_request, nullptr, this, nullptr);
        m_request->kill();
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
    m_dialog->setSuggestedPack("Horizon " + mc + " (" + item->text(0) + ")", task);
    m_dialog->setSuggestedIcon("default");
}

void HorizonPage::refresh()
{
    m_initialized = true;
    if (!m_request) {
        m_request = new QProcess(this);
        Horizon::configure(*m_request, Horizon::managerHome() + "/catalog");
        connect(m_request, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                populate({});
                m_status->setText(m_request->errorString());
            }
        });
        connect(m_request, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            auto response = m_request->readAllStandardOutput();
            auto error = QString::fromUtf8(m_request->readAllStandardError()).trimmed();
            if (m_request->arguments().contains("versions")) {
                populate(response);
                return;
            }
            auto* item = m_list->currentItem();
            const auto mc = Horizon::version(item->data(0, Qt::UserRole).toString());
            if (code || exit != QProcess::NormalExit || mc.isEmpty()) {
                m_status->setText(error.isEmpty() ? local("Install failed.", "Ошибка установки.") : error.right(350));
            } else {
                item->setText(1, mc);
                item->setText(2, local("Installed", "Установлена"));
                m_status->setText(local("Ready. Press OK.", "Готово. Нажмите ОК."));
            }
            busy(false);
        });
    }
    busy(true);
    m_status->setText(local("Checking releases…", "Обновление списка версий…"));
    m_request->setArguments({"--json", "versions"});
    m_request->start();
}

void HorizonPage::populate(const QByteArray& response)
{
    m_list->clear();
    const auto versions = gameVersions();
    QSet<QString> builds;
    auto add = [&](QString build) {
        if (builds.contains(build) || Horizon::directory(build).isEmpty())
            return;
        const auto mc = Horizon::version(build);
        const auto tag = Horizon::baseTag(build);
        if (mc.isEmpty() && tag.isEmpty())
            return;
        builds.insert(build);
        const auto label = tag == "nightly-2026-12-20-c666da0" ? QString("Elyhorizon 1.1.1") :
                           tag == "nightly-2026-12-29-fbf1ec3" ? QString("Horizon + Ely.by · 26.4.1") :
                           tag.isEmpty() ? build.left(10) : tag.mid(8);
        auto* item = new QTreeWidgetItem(m_list, {label, mc.isEmpty() ? versions.value(tag, "—") : mc,
            mc.isEmpty() ? local("Available", "Доступна") : local("Installed", "Установлена")});
        item->setData(0, Qt::UserRole, build);
        item->setData(1, Qt::UserRole, tag);
        item->setToolTip(0, tag);
    };
    const auto rows = QJsonDocument::fromJson(response).array();
    for (const auto& row : rows) {
        const auto v = row.toObject();
        auto tag = v.value("tag").toString();
        if (v.value("available_here").toBool() && tag.startsWith("nightly-"))
            add(tag);
    }
    const auto installed = QDir(Horizon::managerHome() + "/versions").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto& tag : installed)
        if (!Horizon::version(tag).isEmpty())
            add(tag);
    auto legacy = QDir("horizon").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto& build : legacy)
        if (!builds.contains(Horizon::baseTag(build)) && !Horizon::version(build).isEmpty())
            add(build);
    m_list->setCurrentItem(m_list->topLevelItem(0));
    m_status->setText(rows.isEmpty() ? local("Offline. Showing installed builds.", "Нет связи. Показаны установленные версии.") :
        local("Select a build and press OK or download it first.", "Выберите установленную сборку и нажмите ОК или загрузите новую."));
    busy(false);
}

void HorizonPage::install()
{
    auto* item = m_list->currentItem();
    if (!item || m_busy)
        return;
    busy(true);
    m_status->setText(local("Installing and verifying the release…", "Загрузка и проверка сборки…"));
    m_request->setArguments({"--json", "install", item->data(1, Qt::UserRole).toString(), "--download-only"});
    m_request->start();
}
