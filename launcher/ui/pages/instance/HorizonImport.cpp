#include "HorizonImport.h"
#include "minecraft/launch/Horizon.h"
#include "Application.h"
#include "minecraft/MinecraftInstance.h"
#include <QComboBox>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QStandardPaths>
#include <QTimer>
#include "minecraft/launch/HorizonLanguage.h"

HorizonImport::HorizonImport(MinecraftInstance* inst, QString type, bool cf)
    : instance(inst), game(QDir(inst->gameRoot()).absolutePath()), kind(type), curse(cf)
{
    QDir().mkpath(game);
    net = new QNetworkAccessManager(this);
    auto* layout = new QVBoxLayout(this);
    auto* header = new QHBoxLayout;
    query = new QLineEdit;
    query->setPlaceholderText(hzText("Project name", "Название проекта"));
    find = new QPushButton(hzText("Search", "Найти"));
    header->addWidget(query,1);
    header->addWidget(find);
    layout->addLayout(header);
    projects = new QListWidget;
    layout->addWidget(projects,1);
    files = new QComboBox;
    files->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    layout->addWidget(files);
    auto* actions = new QHBoxLayout;
    download = new QPushButton(kind == "mod" ? hzText("Download and port", "Скачать и перенести") : hzText("Install", "Установить"));
    local = new QPushButton(hzText("From file…", "Из файла…"));
    translate = new QPushButton("Horizon Translator…");
    translate->setVisible(kind == "mod");
    for (auto* b : {download,local,translate}) actions->addWidget(b);
    status = new QLabel;
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(status);
    progress = new QProgressBar;
    layout->addWidget(progress);
    layout->addLayout(actions);
    connect(find,&QPushButton::clicked,this,&HorizonImport::search);
    connect(query,&QLineEdit::returnPressed,this,&HorizonImport::search);
    connect(projects,&QListWidget::itemClicked,this,&HorizonImport::versions);
    connect(projects,&QListWidget::itemActivated,this,&HorizonImport::versions);
    connect(projects,&QListWidget::currentRowChanged,this,[this]{files->clear();download->setEnabled(false);});
    connect(download,&QPushButton::clicked,this,&HorizonImport::install);
    connect(local,&QPushButton::clicked,this,[this] {
        auto path = QFileDialog::getOpenFileName(this,"Horizon",{}, kind == "mod" ? "*.jar" : kind == "shader" ? "*.zip *.hshader" : "*.zip");
        if (path.isEmpty()) return;
        start();
        convert(path);
    });
    connect(translate,&QPushButton::clicked,this,[this] {
        auto path = QFileDialog::getOpenFileName(this,"Fabric",{},"*.jar");
        if (!path.isEmpty()) translator(path);
    });
    done(kind == "mod" ? hzText("Imports compatible content from Java mods. Fabric source conversion is available via Horizon Translator.",
        "Из Java-модов переносится совместимое содержимое. Для перевода исходников Fabric доступен Horizon Translator.") :
        hzText("Select a pack compatible with your game version.", "Выберите набор для вашей версии игры."));
}

void HorizonImport::start()
{
    working = true;
    for (auto* b : {find,local,download,translate}) b->setEnabled(false);
    projects->setEnabled(false);
    files->setEnabled(false);
    progress->setRange(0,0);
    progress->show();
    status->setText(hzText("Loading…", "Загрузка…"));
}

void HorizonImport::done(const QString& text)
{
    working = false;
    for (auto* b : {find,local,translate}) b->setEnabled(true);
    download->setEnabled(files->count() > 0);
    projects->setEnabled(true);
    files->setEnabled(true);
    progress->hide();
    status->setText(text.left(480));
    temp.reset();
}

void HorizonImport::get(const QUrl& url, std::function<void(QByteArray)> callback, bool binary)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(45000);
    req.setRawHeader("User-Agent","FreesmLauncher-Horizon/3.1.0");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    if (!binary && curse) {
        auto key = APPLICATION->getFlameAPIKey();
        if (key.isEmpty())
            return done(hzText("Set a CurseForge API key in Settings or import a local file.",
                "Укажите API-ключ CurseForge в настройках или добавьте локальный файл."));
        req.setRawHeader("x-api-key",key.toUtf8());
    }
    auto* reply = net->get(req);
    connect(reply,&QNetworkReply::downloadProgress,this,[this,reply,binary](qint64 n,qint64 total) {
        auto limit = binary ? 256*1024*1024 : 16*1024*1024;
        if (n > limit || total > limit) { reply->abort(); return; }
        if (total > 0) { progress->setRange(0,100); progress->setValue(int(n*100/total)); }
    });
    connect(reply,&QNetworkReply::finished,this,[this,reply,callback] {
        reply->deleteLater();
        if (reply->error() || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
            return done(hzText("Download failed. ", "Не удалось загрузить. ") + reply->errorString());
        callback(reply->readAll());
    });
}

void HorizonImport::search()
{
    if (working) return;
    projects->clear();
    files->clear();
    start();
    QUrl url(curse ? "https://api.curseforge.com/v1/mods/search" : "https://api.modrinth.com/v2/search");
    QUrlQuery q;
    q.addQueryItem(curse ? "searchFilter" : "query",query->text().trimmed());
    if (curse) {
        q.addQueryItem("gameId","432");
        q.addQueryItem("classId",kind == "mod" ? "6" : kind == "resource" ? "12" : "6552");
        q.addQueryItem("pageSize","50");
    } else {
        q.addQueryItem("facets","[[\"project_type:" + (kind == "resource" ? QString("resourcepack") : kind) + "\"]]");
        q.addQueryItem("limit","50");
    }
    url.setQuery(q);
    get(url,[this](QByteArray data) {
        auto entries = QJsonDocument::fromJson(data).object()[curse ? "data" : "hits"].toArray();
        for (auto val : entries) {
            auto obj = val.toObject();
            auto id = obj[curse ? "id" : "project_id"].toVariant().toString();
            if (!QRegularExpression("^[a-zA-Z0-9_-]+$").match(id).hasMatch()) continue;
            auto* item = new QListWidgetItem(obj[curse ? "name" : "title"].toString(),projects);
            item->setData(Qt::UserRole,id);
            item->setToolTip(obj[curse ? "summary" : "description"].toString().toHtmlEscaped());
        }
        done(projects->count() ? hzText("Select a project to load files.", "Выберите проект для загрузки списка файлов.") :
                                 hzText("No matches", "Ничего не найдено"));
    });
}

void HorizonImport::versions()
{
    if (working || !projects->currentItem()) return;
    start();
    files->clear();
    auto id = projects->currentItem()->data(Qt::UserRole).toString();
    QUrl url(curse ? "https://api.curseforge.com/v1/mods/" + id + "/files?pageSize=50" :
                     "https://api.modrinth.com/v2/project/" + id + "/version");
    get(url,[this](QByteArray data) {
        auto json = QJsonDocument::fromJson(data);
        auto versions = curse ? json.object()["data"].toArray() : json.array();
        int match = -1;
        for (auto val : versions) {
            auto version = val.toObject();
            auto variants = curse ? QJsonArray{version} : version["files"].toArray();
            for (auto entry : variants) {
                auto f = entry.toObject();
                auto name = f[curse ? "fileName" : "filename"].toString();
                if (!name.endsWith(kind == "mod" ? ".jar" : ".zip",Qt::CaseInsensitive)) continue;
                auto url = f[curse ? "downloadUrl" : "url"].toString();
                auto hash = f["hashes"].toObject()["sha512"].toString();
                if (curse) {
                    auto hashes = f["hashes"].toArray();
                    for (auto h : hashes)
                        if (h.toObject()["algo"].toInt()==1) hash = h.toObject()["value"].toString();
                }
                if (url.isEmpty() || hash.isEmpty()) continue;
                auto games = version[curse ? "gameVersions" : "game_versions"].toArray();
                if (match < 0 && games.contains(instance->getVersionString())) match = files->count();
                files->addItem(name + "   ·   " + games.first().toString(),QStringList{url,hash,name});
            }
        }
        if (match >= 0) files->setCurrentIndex(match);
        done(!files->count() ? hzText("No downloadable files with checksums. Try a local file.", "Нет доступных файлов с контрольной суммой. Выберите локальный файл.") :
            match < 0 ? hzText("No exact version match. Check compatibility.", "Точного совпадения версии нет. Проверьте совместимость.") :
            hzText("Check the selected version before installing.", "Проверьте выбранную версию перед установкой."));
    });
}

void HorizonImport::install()
{
    auto file = files->currentData().toStringList();
    if (working || file.size()!=3) return;
    QUrl url(file[0]);
    if (url.scheme() != "https" || (curse ? !url.host().endsWith(".forgecdn.net") : url.host()!="cdn.modrinth.com"))
        return done(hzText("Unsupported download host", "Неподдерживаемый адрес загрузки"));
    start();
    get(url,[this,file](QByteArray data) {
        auto digest = QCryptographicHash::hash(data,curse ? QCryptographicHash::Sha1 : QCryptographicHash::Sha512);
        if (digest.toHex() != file[1].toLower().toLatin1()) return done(hzText("Checksum mismatch", "Контрольная сумма не совпадает"));
        temp = std::make_unique<QTemporaryDir>(game + "/.download-XXXXXX");
        auto name = QFileInfo(file[2]).fileName();
        if (!temp->isValid() || name.contains(':') || name.isEmpty()) return done(hzText("Invalid path", "Некорректный путь"));
        QFile f(temp->filePath(name));
        if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly) || f.write(data)!=data.size()) return done(f.errorString());
        f.close();
        convert(f.fileName());
    },true);
}

bool HorizonImport::setEnabled(const QString& game, const QString& id, bool enabled)
{
    if (!QRegularExpression("^[a-zA-Z0-9._-]+$").match(id).hasMatch()) return false;
    QFile src(game + "/horizon-mods.txt");
    QByteArray data;
    if (src.exists()) {
        if (!src.open(QIODevice::ReadOnly)) return false;
        data = src.readAll();
        src.close();
    }
    const auto key = "mod." + id.toUtf8() + ":";
    QSaveFile out(src.fileName());
    if (!out.open(QIODevice::WriteOnly)) return false;
    for (auto line : data.split('\n'))
        if (!line.startsWith(key) && !line.isEmpty()) out.write(line + '\n');
    out.write(key + (enabled ? "true\n" : "false\n"));
    return out.commit();
}

void HorizonImport::convert(QString path)
{
    if (instance->isRunning()) return done(hzText("Close the game first.", "Сначала закройте игру."));
    if (kind != "mod") {
        auto* proc = new QProcess(this);
        Horizon::configure(*proc,game);
        connect(proc,&QProcess::errorOccurred,this,[this,proc](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) { proc->deleteLater(); done(proc->errorString()); }
        });
        connect(proc,&QProcess::finished,this,[this,proc](int code,QProcess::ExitStatus exit) {
            proc->deleteLater();
            if (code || exit != QProcess::NormalExit)
                return done(hzText("Import failed. ", "Ошибка импорта. ") + QString::fromUtf8(proc->readAllStandardError()).right(320));
            const auto result = QJsonDocument::fromJson(proc->readAllStandardOutput()).object();
            done(hzText("Installed. Enable the pack on the instance page. ", "Установлено. Включите набор на странице сборки. ")+result["file"].toString());
        });
        proc->setArguments({"--json","packs","add",path});
        proc->start();
        return;
    }
    if (!temp) temp = std::make_unique<QTemporaryDir>(game + "/.port-XXXXXX");
    if (!temp->isValid()) return done(temp->errorString());
    auto* proc = new QProcess(this);
    auto dest = temp->filePath("result");
    const auto runtime = QCoreApplication::applicationDirPath()+"/runtime";
    const auto base = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)+"/Freesm-Build/Translator/";
    const auto java = base + "runtime/bin/java.exe";
    const auto jar = base + "app/horizon-port.jar";
    auto matches = [](const QString& path,const QByteArray& expected) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly) || f.size()>2*1024*1024) return false;
        return QCryptographicHash::hash(f.readAll(),QCryptographicHash::Sha256).toHex()==expected;
    };
    const bool modern = matches(jar,"1c1e5b942bcdc6013bbc469bf5d502546b4c1009d1b9e157afdb1da392cbd344")
        && matches(java,"f3d26e4f17c45da613a4676b5b0c6a387bf36d990be0835d60a177234b2f28ba");
    status->setText((modern ? "Horizon Translator · " : "Horizon · ") + hzText("Checking and porting content…", "Проверка и перенос содержимого…"));
    QTimer::singleShot(340000,proc,[proc]{if (proc->state()!=QProcess::NotRunning) proc->kill();});
    connect(proc,&QProcess::errorOccurred,this,[this,proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) { proc->deleteLater(); done(proc->errorString()); }
    });
    connect(proc,&QProcess::finished,this,[this,proc,dest,path](int code,QProcess::ExitStatus exit) {
        proc->deleteLater();
        QFile f(dest + "/check.json");
        if (code || exit != QProcess::NormalExit || !f.open(QIODevice::ReadOnly))
            return done(hzText("Port failed. ", "Ошибка переноса. ") + QString::fromUtf8(proc->readAllStandardError()).right(320));
        auto report = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        auto id = report["mod_id"].toString();
        auto verdict = report["verdict"].toString();
        auto summary = report["summary"].toString();
        if (verdict != "works") {
            QStringList details;
            for (const auto& section : {"ports","skipped","depends","embedded_modules"}) {
                const auto entries = report.value(section).toArray();
                for (auto line : entries) details << line.toString();
            }
            const bool partial = verdict == "partly";
            QMessageBox box(QMessageBox::Information,"Horizon Translator",summary,QMessageBox::Cancel,this);
            box.setTextFormat(Qt::PlainText);
            box.setInformativeText(partial ? hzText("Only supported content will work.","Будет работать только часть мода.")
                                           : hzText("No compatible content to install.","Совместимого содержимого для установки нет."));
            if (!details.isEmpty()) box.setDetailedText(details.join("\n"));
            auto* accept = partial ? box.addButton(hzText("Install content","Установить контент"),QMessageBox::AcceptRole) : nullptr;
            auto* search = !id.isEmpty() && findPort ? box.addButton(hzText("Search Horizon","Найти в Horizon"),QMessageBox::ActionRole) : nullptr;
            auto* source = report["loader"]=="fabric" && report["embedded_modules"].toArray().isEmpty()
                ? box.addButton(hzText("Export Rust","Экспорт Rust"),QMessageBox::ActionRole) : nullptr;
            box.setDefaultButton(QMessageBox::Cancel);
            box.exec();
            if (source && box.clickedButton()==source) return translator(path);
            if (search && box.clickedButton()==search) {
                done(hzText("Check the project author before installing.","Перед установкой проверьте автора проекта."));
                return findPort(id);
            }
            if (!accept || box.clickedButton()!=accept) return done(hzText("Not installed.","Не установлено."));
        }
        if (!QRegularExpression("^[a-zA-Z0-9_-][a-zA-Z0-9._-]*$").match(id).hasMatch() || !QFileInfo::exists(dest+"/carry/horizon-mod.toml"))
            return done(hzText("Invalid package manifest.","Неверный манифест пакета."));
        if (report.contains("sha256")) return finishPort(dest,report);
        auto* pack = new QProcess(this);
        QTimer::singleShot(150000,pack,[pack]{if(pack->state()!=QProcess::NotRunning)pack->kill();});
        connect(pack,&QProcess::errorOccurred,this,[this,pack](QProcess::ProcessError e) {
            if(e==QProcess::FailedToStart){pack->deleteLater();done(pack->errorString());}
        });
        connect(pack,&QProcess::finished,this,[this,pack,dest,report](int code,QProcess::ExitStatus exit) {
            pack->deleteLater();
            if(code || exit!=QProcess::NormalExit)
                return done(hzText("Package validation failed. ","Ошибка проверки пакета. ")+QString::fromUtf8(pack->readAllStandardError()).right(320));
            finishPort(dest,report);
        });
        pack->start(QCoreApplication::applicationDirPath()+"/runtime/horizon-pack-content.exe",
                    {dest+"/carry",dest+"/"+id+".hmod",id});
    });
    if (modern) proc->start(java,{"-Xmx512m","-jar",jar,"modern",path,dest,runtime});
    else proc->start(runtime+"/horizon-port-pack.exe",{"check",path,dest});
}

void HorizonImport::finishPort(const QString& dest,const QJsonObject& report)
{
    const auto id=report["mod_id"].toString();
    const auto target=game+"/horizon-mods/"+id;
    const auto source=dest+"/"+id+".hmod";
    if(report.contains("sha256")){
        QFile f(source);
        QCryptographicHash sha(QCryptographicHash::Sha256);
        if(!f.open(QIODevice::ReadOnly) || !sha.addData(&f) || sha.result().toHex()!=report["sha256"].toString().toLatin1())
            return done(hzText("Checksum mismatch","Контрольная сумма не совпадает"));
    }
    if(instance->isRunning() || QFileInfo::exists(target) || QFileInfo::exists(game+"/horizon-native-mods/"+id+".hmod")
        || !QDir().mkpath(game+"/horizon-mods") || !QFile::rename(source,target+".hmod"))
        return done(hzText("Close the game and check for duplicate IDs.","Закройте игру и проверьте, нет ли мода с таким же ID."));
    if(!setEnabled(game,id,true)){
        QFile::rename(target+".hmod",source);
        return done(hzText("Could not enable the mod.","Не удалось включить мод."));
    }
    done(hzText("Installed · ","Установлено · ")+id+".hmod\n"+report["summary"].toString());
}

void HorizonImport::translator(QString jar)
{
    QSettings settings(QDir::current().filePath("horizon/translator.ini"),QSettings::IniFormat);
    auto root = settings.value("app",qEnvironmentVariable("LOCALAPPDATA")+"/Programs/Horizon Translator/app").toString();
    if (!QFileInfo::exists(root + "/horizon-port.jar")) {
        auto localBuild = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/Freesm-Build/Translator/app";
        if (QFileInfo::exists(localBuild + "/horizon-port.jar")) root = localBuild;
        auto file = QFileDialog::getOpenFileName(this,hzText("Locate Horizon Translator", "Укажите Horizon Translator"),root,"horizon-port.jar");
        if (file.isEmpty()) return done(hzText("Translator not selected.", "Translator не выбран."));
        root = QFileInfo(file).absolutePath();
    }
    auto libs = QDir(root).entryList({"vineflower-*.jar"},QDir::Files);
    auto java = root + "/../runtime/bin/java.exe";
    if (!QFileInfo::exists(java)) java = QStandardPaths::findExecutable("java");
    if (libs.isEmpty() || java.isEmpty() || !QFileInfo::exists(root+"/horizon-src.zip") ||
        !QFileInfo::exists(root+"/mappings/horizon-mappings.json"))
        return done(hzText("Install Horizon Translator with Java, mappings and sources.", "Нужна полная установка Horizon Translator с Java, mappings и исходниками."));
    if (QMessageBox::question(this,"Horizon Translator",hzText("Run this translator to export sources? Check PORTING.md for unsupported code.\n","Запустить этот конвертер для экспорта исходников? Неподдерживаемый код перечислен в PORTING.md.\n") + root,
          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return done(hzText("Cancelled","Отменено"));
    auto out = QFileDialog::getExistingDirectory(this,hzText("Export Rust sources", "Экспорт исходников Rust"));
    if (out.isEmpty()) return done(hzText("Cancelled", "Отменено"));
    settings.setValue("app",root);
    start();
    if (!temp) temp = std::make_unique<QTemporaryDir>();
    if (!temp->isValid()) return done(temp->errorString());
    out += "/horizon-" + QFileInfo(jar).completeBaseName() + "-" + QString::number(QDateTime::currentMSecsSinceEpoch());
    auto* proc = new QProcess(this);
    proc->setWorkingDirectory(temp->path());
    proc->setProcessChannelMode(QProcess::MergedChannels);
    connect(proc,&QProcess::errorOccurred,this,[this,proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) { proc->deleteLater(); done(proc->errorString()); }
    });
    connect(proc,&QProcess::finished,this,[this,proc,out](int code,QProcess::ExitStatus exit) {
        proc->deleteLater();
        if (code || exit != QProcess::NormalExit || !QDir(out).exists())
            return done(hzText("Conversion failed. ", "Ошибка перевода. ") + QString::fromUtf8(proc->readAll()).right(360));
        done(hzText("Source exported. Legacy .hnmod is not loaded by modern clients.\n","Исходники экспортированы. Современный клиент не загружает старые .hnmod.\n") + out);
    });
    status->setText("Horizon Translator…");
    proc->start(java,{"-Dstdout.encoding=UTF-8","-Dstderr.encoding=UTF-8","-Dhorizonport.inprocess=true",
        "-Dhorizonport.srcdir="+temp->filePath("decompiled"),"-cp",root+"/horizon-port.jar"+QDir::listSeparator()+root+"/"+libs.first(),
        "horizonport.Main","port",jar,"--horizon-src",root+"/horizon-src.zip","--mappings",root+"/mappings/horizon-mappings.json","--out",out});
}
