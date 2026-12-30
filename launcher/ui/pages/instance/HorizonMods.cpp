#include "minecraft/launch/HorizonLanguage.h"
#include "HorizonMods.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/launch/Horizon.h"
#include "settings/SettingsObject.h"
#include "HorizonImport.h"
#include <QDialog>
#include <QCache>
#include <QDateTime>
#include <QInputDialog>
#include "ui/themes/MaterialTheme.h"
#include <QScrollBar>
#include <QTabWidget>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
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
    return hzText(en, ru);
}

QJsonArray readArray(const QString& path, const QString& field)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object().value(field).toArray();
}
QCache<QString,QJsonArray> catalogCache(4);

QString cacheKey(const QString& path)
{
    const QFileInfo f(path);
    return path + "|" + QString::number(f.size()) + "|" + QString::number(f.lastModified().toMSecsSinceEpoch());
}

enum Role { Project = Qt::UserRole, Description, Native, Installed, Enabled, Query, Picture, Local, Loading, Package, Kind };
}

QString HorizonMods::id() const
{
    return m_kind == "mod" ? "mods" : m_kind + "packs";
}

QString HorizonMods::displayName() const
{
    if (m_kind == "shader") return lang("Shader packs", "Шейдеры");
    if (m_kind == "resource") return lang("Resource packs", "Текстуры и ресурсы");
    return lang("Mods", "Моды");
}

QIcon HorizonMods::icon() const
{
    return QIcon::fromTheme(m_kind == "mod" ? QString("loadermods") : id());
}

HorizonMods::HorizonMods(MinecraftInstance* instance, QString kind, bool catalog)
    : m_kind(kind), m_catalog(catalog), m_instance(instance), m_game(QDir(instance->gameRoot()).absolutePath()),
      m_build(instance->settings()->get("HorizonBuild").toString()), m_tag(Horizon::baseTag(m_build))
{
    m_network = new QNetworkAccessManager(this);
    auto* cache = new QNetworkDiskCache(m_network);
    cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/horizon-icons/" + m_kind + (catalog ? "-catalog" : ""));
    cache->setMaximumCacheSize(24 * 1024 * 1024);
    m_network->setCache(cache);
    auto* layout = new QVBoxLayout(this);
    auto* top = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(lang("Find by name, author or ID", "Поиск по названию, автору или ID"));
    m_search->setClearButtonEnabled(true);
    m_filter = new QComboBox;
    m_filter->addItems({lang("All mods", "Все моды"), lang("Installed", "Установленные"), "Content / WASM", "Native", lang("Modpacks","Модпаки"), lang("Data packs","Датапаки")});
    m_filter->setVisible(catalog && kind == "mod");
    m_refresh = new QPushButton(lang("Refresh", "Обновить"));
    top->addWidget(m_search, 1);
    top->addWidget(m_filter);
    top->addWidget(m_refresh);
    layout->addLayout(top);
    m_count = new QLabel;
    layout->addWidget(m_count);
    m_list = new QTreeWidget;
    m_list->setIconSize(QSize(32,32));
    m_list->setUniformRowHeights(true);
    connect(m_list->verticalScrollBar(), &QScrollBar::valueChanged, this, &HorizonMods::icons);
    connect(m_list->verticalScrollBar(), &QScrollBar::rangeChanged, this, &HorizonMods::icons);
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    m_list->setHeaderLabels({lang("Name", "Название"), lang("Type", "Тип"), "Minecraft", lang("Installed", "Установлено")});
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setStretchLastSection(false);
    m_list->setColumnWidth(1, 150);
    m_list->setColumnWidth(2, 130);
    m_list->setColumnWidth(3, 145);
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
    m_switch->setVisible(!catalog);
    MaterialTheme::symbol(m_install,0xe2c4);
    MaterialTheme::symbol(m_refresh,0xe5d5);
    MaterialTheme::symbol(m_remove,0xe872);
    MaterialTheme::symbol(m_compile,0xe8b8);
    m_remove->setVisible(!catalog);
    m_compile->setVisible(!catalog && kind == "mod");
    m_reset->setVisible(!catalog && kind == "mod");
    if (!catalog) m_install->setText(lang("Download", "Скачать"));
    layout->addLayout(actions);
    connect(m_search, &QLineEdit::textChanged, this, &HorizonMods::filter);
    connect(m_filter, &QComboBox::currentIndexChanged, this, &HorizonMods::filter);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &HorizonMods::selection);
    connect(m_refresh, &QPushButton::clicked, this, [this] {
        if (!m_catalog) {
            if (m_kind != "mod") return execute({"packs","list"});
            return load();
        }
        execute({"mods", "search", "--source", "horizon", "--kind", m_kind, "--everything"});
    });
    connect(m_install, &QPushButton::clicked, this, [this] {
        if (!m_catalog) return browse();
        auto* item = m_list->currentItem();
        if (!item) return;
        QStringList args{"mods","install",item->data(0,Project).toString(),"--source","horizon"};
        if (item->data(0,Kind)=="datapack") {
            QDir saves(m_game+"/saves");
            QStringList worlds;
            for (auto world : saves.entryList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks))
                if (QFileInfo::exists(saves.filePath(world+"/level.dat"))) worlds.append(world);
            if (worlds.isEmpty()) {
                m_status->setText(lang("Create a world first.", "Сначала создайте мир."));
                return;
            }
            auto chosen=QInputDialog::getItem(this,"Horizon",lang("World","Мир"),worlds,0,false);
            if (chosen.isEmpty()) return;
            args << "--world" << chosen;
        }
        if (item->data(0,Kind)=="modpack" && QMessageBox::question(this,"Horizon",
            lang("Import as a separate Horizon CLI profile? This does not change your current instance.",
                "Импортировать как отдельный профиль Horizon CLI? Текущая сборка останется без изменений."))!=QMessageBox::Yes) return;
        execute(args);
    });
    connect(m_switch, &QPushButton::clicked, this, [this] {
        if (m_kind != "mod") {
            auto* row = m_list->currentItem();
            if (!row) return;
            return execute({"packs", row->data(0,Enabled).toBool() ? "off" : "on", "--kind",m_kind,"--",row->data(0,Package).toString()});
        }
        if (auto* current = m_list->currentItem(); current && !current->data(0, Local).toString().isEmpty())
            return localAction(false);
        if (auto* item = m_list->currentItem())
            execute({"mods", item->data(0, Enabled).toBool() ? "disable" : "enable", item->data(0, Project).toString()});
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        auto* item = m_list->currentItem();
        if (item && QMessageBox::question(this, "Horizon", lang("Remove %1?", "Удалить %1?").arg(item->text(0))) == QMessageBox::Yes)
        {
            if (!item->data(0, Local).toString().isEmpty()) {
                if (m_kind != "mod") return execute({"packs","remove","--kind",m_kind,"--",item->data(0,Package).toString()});
                return localAction(true);
            }
            execute({"mods", "remove", item->data(0, Project).toString()});
        }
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
    connect(&m_reader,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit) {
        const auto file = m_game + "/mod-browser/horizon-index.json";
        const auto key = m_reader.property("key").toString();
        if (key==cacheKey(file)) {
            const auto response = QJsonDocument::fromJson(m_reader.readAllStandardOutput());
            auto projects = !code && exit==QProcess::NormalExit && response.isArray()
                ? response.array() : readArray(file,"projects");
            catalogCache.insert(key,new QJsonArray(projects));
        } else {
            m_reader.readAllStandardOutput();
        }
        m_reader.readAllStandardError();
        load();
    });
    connect(&m_reader,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e) {
        if(e!=QProcess::FailedToStart) return;
        const auto file = m_game + "/mod-browser/horizon-index.json";
        catalogCache.insert(cacheKey(file),new QJsonArray(readArray(file,"projects")));
        load();
    });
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
    disconnect(&m_reader,nullptr,this,nullptr);
    if (m_reader.state()!=QProcess::NotRunning) {
        m_reader.kill();
        m_reader.waitForFinished(1500);
    }
    disconnect(&m_cli, nullptr, this, nullptr);
    if (m_cli.state() != QProcess::NotRunning) {
        m_cli.kill();
        m_cli.waitForFinished(3000);
    }
}

bool HorizonMods::apply()
{
    if (!busy())
        return true;
    QMessageBox::information(this, "Horizon", lang("Wait for the current operation to finish.", "Дождитесь окончания операции."));
    return false;
}

void HorizonMods::openedImpl()
{
    if (m_lock)
        return;
    load();
    if ((!m_catalog && m_kind != "mod") || (m_catalog && !m_loaded)) {
        m_loaded = true;
        m_refresh->click();
    }
}

void HorizonMods::load()
{
    const auto selected = m_list->currentItem() ? m_list->currentItem()->data(0, Project).toString() : QString();
    m_list->clear();
    QHash<QString, QString> installed;
    QSet<QString> natives, disabled, managed;
    QHash<QString, QString> titles, packages;
    const auto entries = readArray(m_game + "/mod-browser.json", "entries");
    for (auto value : entries) {
        auto entry = value.toObject();
        auto id = entry.value("project").toString();
        auto file = entry.value("file").toString();
        if (entry.value("kind").toString() != (m_kind == "resource" ? "resource-pack" : m_kind)
            || file.isEmpty() || !QFileInfo::exists(m_game + "/" + file))
            continue;
        managed.insert(file);
        packages[id] = QFileInfo(file).fileName();
        if (m_kind != "mod" && !m_packs.value(packages[id])) disabled.insert(id);
        titles[id] = entry.value("title").toString(id);
        installed[id] = entry.value("version").toString();
        if (entry.value("file").toString().startsWith("horizon-native-mods/"))
            natives.insert(id);
    }
    QFile options(m_game + "/horizon-mods.txt");
    if (m_kind == "mod" && options.open(QIODevice::ReadOnly)) {
        while (!options.atEnd()) {
            const auto line = QString::fromUtf8(options.readLine()).trimmed();
            if (line.startsWith("mod.") && line.endsWith(":false"))
                disabled.insert(line.mid(4, line.size() - 10));
        }
    }
    QJsonArray projects;
    const auto indexPath = m_game + "/mod-browser/horizon-index.json";
    if ((m_catalog || !installed.isEmpty()) && QFileInfo::exists(indexPath)) {
        const auto key = cacheKey(indexPath);
        if (auto* cached = catalogCache.object(key)) {
            projects = *cached;
        } else if (m_reader.state()==QProcess::NotRunning) {
            m_reader.setProperty("key",key);
            m_reader.start(QCoreApplication::applicationDirPath()+"/runtime/horizon-catalog.exe",{indexPath});
        }
    }
    QSet<QString> seen;
    auto add = [&](const QJsonObject& p) {
        const auto id = p.value("id").toString();
        const auto kind = p.value("kind").toString();
        bool match = m_kind == "mod" ? (kind == "native-mod" || kind == "mod" || kind == "datapack" || kind == "modpack") :
                     m_kind == "shader" ? (kind == "shader" || kind == "shaderpack") : kind == "resourcepack";
        if (!match || id.isEmpty() || (!m_catalog && !installed.contains(id)) || seen.contains(id))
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
        auto* item = new QTreeWidgetItem(m_list, {name, native ? "Native" : kind == "mod" ? "Content / WASM" : kind == "shader" ? ".hshader" : kind == "modpack" ? lang("Modpack","Модпак") : kind == "datapack" ? lang("Data pack","Датапак") : "ZIP", games.join(", "), state});
        item->setSizeHint(0,QSize(0,44));
        item->setIcon(0, icon());
        item->setData(0, Kind, kind);
        item->setData(0, Package, packages.value(id));
        item->setData(0, Picture, p.value("icon").toString());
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
        add({{"id", id}, {"name", titles.value(id,id)}, {"kind", natives.contains(id) ? "native-mod" :
            m_kind == "resource" ? "resourcepack" : m_kind}});
    if (!m_catalog) {
        const QString folder = m_kind == "mod" ? "horizon-mods" : m_kind + "packs";
        QDir dir(m_game + "/" + folder);
        for (auto file : dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
            if (managed.contains(folder + "/" + file.fileName())) continue;
            const bool mod = m_kind == "mod";
            if (mod && !QFileInfo::exists(file.filePath() + "/horizon-mod.toml") && file.suffix() != "hmod") continue;
            if (!mod && !file.isDir() && file.suffix() != "zip" && file.suffix() != "hshader") continue;
            QString id = file.completeBaseName();
            if (file.isDir()) id = file.fileName();
            if (!mod && !m_packs.value(file.fileName())) disabled.insert(id);
            auto* row = new QTreeWidgetItem(m_list, {id, lang("Local", "Локально"), "", disabled.contains(id) ? lang("Off","Выкл.") : lang("Yes","Да")});
            row->setIcon(0, icon());
            row->setSizeHint(0,QSize(0,44));
            row->setData(0,Package,file.fileName());
            row->setData(0,Local,file.filePath());
            row->setData(0,Query,id);
            row->setData(0,Project,id);
            row->setData(0,Installed,true);
            row->setData(0,Enabled,!disabled.contains(id));
            row->setData(0,Description,file.filePath());
        }
    }
    m_list->sortItems(0, Qt::AscendingOrder);
    filter();
}

void HorizonMods::filter()
{
    const int group = m_filter->currentIndex();
    QTreeWidgetItem* first = nullptr;
    int count = 0, total = 0;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
        auto* item = m_list->topLevelItem(i);
        bool show = true;
        if (group == 1)
            show &= item->data(0, Installed).toBool();
        const auto kind = item->data(0,Kind).toString();
        if (m_catalog && m_kind == "mod") {
            if (group == 4) show &= kind == "modpack";
            else if (group == 5) show &= kind == "datapack";
            else if (group == 2) show &= kind == "mod";
            else if (group == 3) show &= kind == "native-mod";
            else show &= kind == "mod" || kind == "native-mod";
        }
        if (show) ++total;
        show &= item->data(0, Query).toString().contains(m_search->text().trimmed(), Qt::CaseInsensitive);
        item->setHidden(!show);
        if (show) {
            ++count;
            if (!first)
                first = item;
        }
    }
    m_count->setText(QString("%1   ·   %2 / %3").arg(m_instance->name()).arg(count).arg(total));
    if (!m_list->currentItem() || m_list->currentItem()->isHidden())
        m_list->setCurrentItem(first);
    selection();
    QTimer::singleShot(0, this, &HorizonMods::icons);
}

void HorizonMods::selection()
{
    const auto* item = m_list->currentItem();
    const bool present = item && item->data(0, Installed).toBool();
    const bool native = item && item->data(0, Native).toBool();
    const bool available = !m_lock && !m_instance->isRunning();
    m_detail->setText(item ? item->data(0, Description).toString().left(320) +
        (native ? lang("\nRequires a native build for this exact client.", "\nПосле установки нужна сборка Native для этой версии клиента.") : QString()) : QString());
    m_install->setEnabled(available && (!m_catalog || (item && !present)));
    m_switch->setEnabled(available && present && (m_kind=="mod" || m_packs.contains(item->data(0,Package).toString())));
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
    if (!m_catalog && m_kind!="mod" && !args.contains("list")) m_commands.enqueue({"packs","list"});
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
    } else if (args.contains("packs") && args.contains("list")) {
        m_packs.clear();
        const auto packs = QJsonDocument::fromJson(out.toUtf8()).array();
        for (auto v : packs) {
            auto entry = v.toObject();
            if (entry["kind"].toString() == m_kind) m_packs[entry["file"].toString()] = entry["enabled"].toBool();
        }
        m_status->clear();
    } else if (args.contains("install") && QJsonDocument::fromJson(out.toUtf8()).object().contains("home")) {
        m_status->setText(lang("Horizon CLI profile · ", "Профиль Horizon CLI · ") + QJsonDocument::fromJson(out.toUtf8()).object()["home"].toString());
    } else if (args.contains("search")) {
        m_status->setText(lang("Horizon checks compatibility on install.", "Совместимость проверяется при установке."));
    } else {
        m_status->setText(m_kind != "mod" ? lang("Installed packs can be selected in the game.", "Выбрать установленные наборы можно в игре.") : lang("Done. Rebuild after changing native mods.", "Готово. После изменения нативных модов повторите сборку Native."));
    }
    load();
}

void HorizonMods::browse()
{
    class Browser final : public QDialog {
    public:
        using QDialog::QDialog;
        HorizonMods* catalog = nullptr;
        HorizonImport *mr = nullptr, *cf = nullptr;
        void reject() override {
            if (catalog->busy() || mr->busy() || cf->busy()) {
                QMessageBox::information(this, "Horizon", lang("Wait for the operation to finish.", "Дождитесь окончания операции."));
                return;
            }
            QDialog::reject();
        }
    } dialog(this);
    dialog.setWindowTitle(displayName() + "  ·  " + m_instance->name());
    dialog.resize(900, 600);
    auto* layout = new QVBoxLayout(&dialog);
    auto* tabs = new QTabWidget;
    layout->addWidget(tabs);
    tabs->addTab(dialog.mr = new HorizonImport(m_instance,m_kind,false), "Modrinth");
    tabs->addTab(dialog.cf = new HorizonImport(m_instance,m_kind,true), "CurseForge");
    tabs->addTab(dialog.catalog = new HorizonMods(m_instance,m_kind,true), "Horizon");
    dialog.mr->findPort = dialog.cf->findPort = [tabs,catalog=dialog.catalog](const QString& id) {
        tabs->setCurrentIndex(2);
        catalog->m_filter->setCurrentIndex(0);
        catalog->m_search->setText(id);
        catalog->m_search->setFocus();
    };
    tabs->setCurrentIndex(2);
    dialog.catalog->openedImpl();
    dialog.exec();
    openedImpl();
}

void HorizonMods::icons()
{
    if (!isVisible()) return;
    auto* row = m_list->itemAt(5, 5);
    while (row && m_list->visualItemRect(row).top() < m_list->viewport()->height()) {
        auto url = row->data(0,Picture).toUrl();
        if (!row->data(0,Loading).toBool() && url.scheme() == "https" && url.host() == "horizon-rust.github.io") {
            row->setData(0,Loading,true);
            QPersistentModelIndex index(m_list->indexFromItem(row));
            QNetworkRequest request(url);
            request.setTransferTimeout(15000);
            request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
            auto* reply = m_network->get(request);
            connect(reply, &QNetworkReply::readyRead, reply, [reply] {
                if (reply->bytesAvailable() > 2097152) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, this, [this,reply,index] {
                reply->deleteLater();
                if (!index.isValid() || reply->error()) return;
                QPixmap pixmap;
                if (pixmap.loadFromData(reply->readAll()))
                    m_list->itemFromIndex(index)->setIcon(0, QIcon(pixmap));
            });
        }
        row = m_list->itemBelow(row);
    }
}

void HorizonMods::localAction(bool remove)
{
    auto* item = m_list->currentItem();
    const auto id = item->data(0,Project).toString();
    const auto file = item->data(0,Local).toString();
    bool success = false;
    if (remove) {
        success = QFile::moveToTrash(file);
    } else {
        success = HorizonImport::setEnabled(m_game,id,!item->data(0,Enabled).toBool());
    }
    m_status->setText(success ? QString() : lang("Unable to change this file.", "Не удалось изменить файл."));
    load();
}
