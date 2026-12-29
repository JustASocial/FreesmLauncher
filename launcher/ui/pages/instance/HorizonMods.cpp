#include "HorizonMods.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/launch/Horizon.h"
#include "settings/SettingsObject.h"
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
QString lang(const char* en, const char* ru)
{
    return QString::fromUtf8(QLocale().language() == QLocale::Russian ? ru : en);
}

QJsonArray readArray(const QString& path, const QString& field)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object().value(field).toArray();
}
enum Role { Project = Qt::UserRole, Description, Native, Installed, Enabled, Query };
}

HorizonMods::HorizonMods(MinecraftInstance* instance)
    : m_instance(instance), m_game(QDir(instance->gameRoot()).absolutePath()),
      m_build(instance->settings()->get("HorizonBuild").toString()), m_tag(Horizon::baseTag(m_build))
{
    auto* layout = new QVBoxLayout(this);
    auto* top = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(lang("Find a mod by name, author or ID", "Поиск по названию, автору или ID"));
    m_search->setClearButtonEnabled(true);
    m_filter = new QComboBox;
    m_filter->addItems({lang("All mods", "Все моды"), lang("Installed", "Установленные"), "Content / WASM", "Native"});
    m_refresh = new QPushButton(lang("Refresh", "Обновить"));
    top->addWidget(m_search, 1);
    top->addWidget(m_filter);
    top->addWidget(m_refresh);
    layout->addLayout(top);
    m_count = new QLabel;
    layout->addWidget(m_count);
    m_list = new QTreeWidget;
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    m_list->setHeaderLabels({lang("Mod", "Мод"), lang("Type", "Тип"), "Minecraft", lang("Installed", "Установлено")});
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setStretchLastSection(false);
    m_list->setColumnWidth(1, 90);
    m_list->setColumnWidth(2, 130);
    m_list->setColumnWidth(3, 125);
    layout->addWidget(m_list, 1);
    m_detail = new QLabel;
    m_status = new QLabel;
    for (auto* label : {m_detail, m_status}) {
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(label);
    }
    m_progress = new QProgressBar;
    m_progress->setRange(0, 0);
    m_progress->hide();
    layout->addWidget(m_progress);
    auto* actions = new QHBoxLayout;
    m_install = new QPushButton(lang("Install", "Установить"));
    m_switch = new QPushButton;
    m_remove = new QPushButton(lang("Remove", "Удалить"));
    m_compile = new QPushButton(lang("Build native mods", "Собрать Native"));
    m_reset = new QPushButton(lang("Base client", "Обычный клиент"));
    for (auto* button : {m_install, m_switch, m_remove, m_compile, m_reset})
        actions->addWidget(button);
    layout->addLayout(actions);
    connect(m_search, &QLineEdit::textChanged, this, &HorizonMods::filter);
    connect(m_filter, &QComboBox::currentIndexChanged, this, &HorizonMods::filter);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &HorizonMods::selection);
    connect(m_refresh, &QPushButton::clicked, this, [this] {
        execute({"mods", "search", "--source", "horizon", "--kind", "mod", "--everything"});
    });
    connect(m_install, &QPushButton::clicked, this, [this] {
        if (auto* item = m_list->currentItem())
            execute({"mods", "install", item->data(0, Project).toString(), "--source", "horizon"});
    });
    connect(m_switch, &QPushButton::clicked, this, [this] {
        if (auto* item = m_list->currentItem())
            execute({"mods", item->data(0, Enabled).toBool() ? "disable" : "enable", item->data(0, Project).toString()});
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        auto* item = m_list->currentItem();
        if (item && QMessageBox::question(this, "Horizon", lang("Remove %1?", "Удалить %1?").arg(item->text(0))) == QMessageBox::Yes)
            execute({"mods", "remove", item->data(0, Project).toString()});
    });
    connect(m_compile, &QPushButton::clicked, this, [this] {
        const auto message = lang("Native mods and their build scripts run with your Windows permissions. Only approve trusted sources. Horizon downloads the SDK and Rust tools. Build enabled native mods now?",
            "Нативные моды и скрипты сборки запускаются с вашими правами Windows. Продолжайте только для доверенных модов. Horizon скачает SDK и инструменты Rust. Собрать включённые моды?");
        if (QMessageBox::warning(this, "Horizon", message, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
            execute({"native-build", "--version", m_tag, "--trust-native-code"});
    });
    connect(m_reset, &QPushButton::clicked, this, [this] {
        Horizon::saveNativeVersion(m_game, m_build, {});
        m_status->setText(lang("The base client will start next time.", "При следующем запуске откроется обычный клиент."));
        selection();
    });
    Horizon::configure(m_cli, m_game);
    connect(&m_cli, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finished(false);
    });
    connect(&m_cli, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        finished(!code && exit == QProcess::NormalExit);
    });
}

HorizonMods::~HorizonMods()
{
    disconnect(&m_cli, nullptr, this, nullptr);
    if (m_cli.state() != QProcess::NotRunning) {
        m_cli.kill();
        m_cli.waitForFinished(3000);
    }
}

bool HorizonMods::apply()
{
    if (!m_lock)
        return true;
    QMessageBox::information(this, "Horizon", lang("Wait for the current operation to finish.", "Дождитесь окончания операции."));
    return false;
}

void HorizonMods::openedImpl()
{
    if (m_lock)
        return;
    load();
    if (!m_loaded) {
        m_loaded = true;
        m_refresh->click();
    }
}

void HorizonMods::load()
{
    const auto selected = m_list->currentItem() ? m_list->currentItem()->data(0, Project).toString() : QString();
    m_list->clear();
    QHash<QString, QString> installed;
    QSet<QString> natives, disabled;
    const auto entries = readArray(m_game + "/mod-browser.json", "entries");
    for (auto value : entries) {
        auto entry = value.toObject();
        auto id = entry.value("project").toString();
        if (entry.value("source").toString() != "horizon" || entry.value("kind").toString() != "mod")
            continue;
        installed[id] = entry.value("version").toString();
        if (entry.value("file").toString().startsWith("horizon-native-mods/"))
            natives.insert(id);
    }
    QFile options(m_game + "/horizon-mods.txt");
    if (options.open(QIODevice::ReadOnly)) {
        while (!options.atEnd()) {
            const auto line = QString::fromUtf8(options.readLine()).trimmed();
            if (line.startsWith("mod.") && line.endsWith(":false"))
                disabled.insert(line.mid(4, line.size() - 10));
        }
    }
    auto projects = readArray(m_game + "/mod-browser/horizon-index.json", "projects");
    QSet<QString> seen;
    auto add = [&](const QJsonObject& p) {
        const auto id = p.value("id").toString();
        const auto kind = p.value("kind").toString();
        if (id.isEmpty() || (kind != "native-mod" && kind != "mod") || seen.contains(id))
            return;
        seen.insert(id);
        const auto name = p.value("name").toString(id);
        const bool native = kind == "native-mod";
        QStringList games, authors;
        const auto versions = p.value("versions").toArray();
        for (auto v : versions) {
            const auto game = v.toObject().value("game").toString();
            if (!game.isEmpty() && !games.contains(game))
                games << game;
        }
        const auto people = p.value("authors").toArray();
        for (auto author : people)
            authors << author.toString();
        auto state = installed.value(id, "—");
        if (disabled.contains(id) && installed.contains(id))
            state += lang(" · off", " · выкл.");
        auto* item = new QTreeWidgetItem(m_list, {name, native ? "Native" : "Content / WASM", games.join(", "), state});
        item->setData(0, Project, id);
        item->setData(0, Native, native);
        item->setData(0, Installed, installed.contains(id));
        item->setData(0, Enabled, !disabled.contains(id));
        item->setData(0, Query, name + " " + id + " " + authors.join(" "));
        item->setData(0, Description, (id + "   " + authors.join(", ") + "\n" + p.value("summary").toString()).trimmed());
        item->setToolTip(2, games.join(", "));
        if (selected == id)
            m_list->setCurrentItem(item);
    };
    for (auto v : projects)
        add(v.toObject());
    for (const auto& id : installed.keys())
        add({{"id", id}, {"kind", natives.contains(id) ? "native-mod" : "mod"}});
    m_list->sortItems(0, Qt::AscendingOrder);
    filter();
}

void HorizonMods::filter()
{
    const int group = m_filter->currentIndex();
    QTreeWidgetItem* first = nullptr;
    int count = 0;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
        auto* item = m_list->topLevelItem(i);
        bool show = item->data(0, Query).toString().contains(m_search->text().trimmed(), Qt::CaseInsensitive);
        if (group == 1)
            show &= item->data(0, Installed).toBool();
        if (group >= 2)
            show &= item->data(0, Native).toBool() == (group == 3);
        item->setHidden(!show);
        if (show) {
            ++count;
            if (!first)
                first = item;
        }
    }
    m_count->setText(QString("%1   ·   %2 / %3").arg(m_instance->name()).arg(count).arg(m_list->topLevelItemCount()));
    if (!m_list->currentItem() || m_list->currentItem()->isHidden())
        m_list->setCurrentItem(first);
    selection();
}

void HorizonMods::selection()
{
    const auto* item = m_list->currentItem();
    const bool present = item && item->data(0, Installed).toBool();
    const bool native = item && item->data(0, Native).toBool();
    const bool available = !m_lock && !m_instance->isRunning();
    m_detail->setText(item ? item->data(0, Description).toString().left(320) +
        (native ? lang("\nRequires a native build for this exact client.", "\nПосле установки нужна сборка Native для этой версии клиента.") : QString()) : QString());
    m_install->setEnabled(available && item && !present);
    m_switch->setEnabled(available && present);
    m_switch->setText(present && item->data(0, Enabled).toBool() ? lang("Disable", "Выключить") : lang("Enable", "Включить"));
    m_remove->setEnabled(available && present);
    m_refresh->setEnabled(!m_lock);
    m_compile->setEnabled(available && !m_tag.isEmpty() && QDir(m_game + "/horizon-native-mods").exists());
    m_reset->setEnabled(available && !Horizon::nativeVersion(m_game, m_build).isEmpty());
}

void HorizonMods::execute(const QStringList& args)
{
    if (m_lock)
        return;
    QDir().mkpath(Horizon::managerHome());
    m_lock = std::make_unique<QLockFile>(Horizon::managerHome() + "/mods.lock");
    if (!m_lock->tryLock()) {
        m_lock.reset();
        m_status->setText(lang("Another instance is managing mods.", "Другая сборка уже меняет моды."));
        return;
    }
    if (!m_tag.isEmpty() && (args.contains("install") || args.contains("native-build"))) {
        if (Horizon::version(m_tag).isEmpty())
            m_commands.enqueue({"install", m_tag, "--download-only"});
        m_commands.enqueue({"settings", "selected-version", m_tag});
    }
    m_commands.enqueue(args);
    m_progress->show();
    selection();
    next();
}

void HorizonMods::next()
{
    auto args = m_commands.dequeue();
    m_status->setText(lang("Running Horizon: ", "Horizon выполняет команду ") + args.mid(0, 3).join(" "));
    args.prepend("--json");
    m_cli.setArguments(args);
    m_cli.start();
}

void HorizonMods::finished(bool success)
{
    auto out = QString::fromUtf8(m_cli.readAllStandardOutput());
    auto error = QString::fromUtf8(m_cli.readAllStandardError()).trimmed();
    auto args = m_cli.arguments();
    if (success && !m_commands.isEmpty())
        return next();
    m_commands.clear();
    m_lock.reset();
    m_progress->hide();
    if (success && args.contains("native-build")) {
        static const QRegularExpression id("native-[a-f0-9]{7}-[a-f0-9]{12}");
        auto tag = id.match(out).captured();
        success = !tag.isEmpty() && QFileInfo::exists(Horizon::managerHome() + "/versions/" + tag + "/horizon-client.exe");
        if (success)
            Horizon::saveNativeVersion(m_game, m_build, tag);
    }
    if (!success) {
        if (error.isEmpty())
            error = out.isEmpty() ? m_cli.errorString() : out;
        m_status->setText(error.right(500));
    } else if (args.contains("search")) {
        m_status->setText(lang("Horizon checks compatibility on install.", "Совместимость проверяется при установке."));
    } else {
        m_status->setText(lang("Done. Rebuild after changing native mods.", "Готово. После изменения нативных модов повторите сборку Native."));
    }
    load();
}
