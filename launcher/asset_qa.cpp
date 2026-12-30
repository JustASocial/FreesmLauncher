// Opt-in benchmark for disposable offscreen profiles only.
#include "Application.h"
#include "minecraft/launch/ElyTextures.h"
#include "updater/HorizonUpdater.h"
#include "minecraft/AssetsUtils.h"
#include <QElapsedTimer>
#include <QFile>
#include <QTimer>
#include <QWizard>

static void benchmarkAssets()
{
    const auto path = qEnvironmentVariable("FREESM_ASSET_QA");
    if (path.isEmpty() || qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen")
        return;
    QTimer::singleShot(1000, qApp, [path] {
        if (auto* wizard = qobject_cast<QWizard*>(QApplication::activeModalWidget()))
            wizard->reject();
        if (path == "ely") {
            if (ElyTextures::trusted(QUrl("https://ely.by.evil.example/storage/skins/test.png")) ||
                ElyTextures::trusted(QUrl("https://evil.example@ely.by/storage/skins/a.png")) ||
                !HorizonUpdater::version("3.1.0").isNull() ||
                HorizonUpdater::version("horizon-v3.1.0.2") <= HorizonUpdater::version("horizon-v3.1.0.1"))
                return QCoreApplication::exit(63);
            auto* textures = new ElyTextures(qApp);
            textures->fetch("ffc8fdc95824509e8a57c99b940fb996", [textures] {
                QProcessEnvironment env;
                textures->apply(env);
                qInfo() << "ELY_QA" << env.value("HORIZON_OFFLINE_SKIN_MODEL");
                QCoreApplication::exit(env.contains("HORIZON_OFFLINE_SKIN") ? 0 : 64);
            });
            return;
        }
        QElapsedTimer clock;
        clock.start();
        AssetsIndex index;
        if (!AssetsUtils::loadAssetsIndexJson("qa", path, index) || index.objects.isEmpty())
            return QCoreApplication::exit(60);
        const auto read = clock.nsecsElapsed();
        std::atomic_bool stop{false};
        const auto count = index.objects.size();
        auto caches = qEnvironmentVariableIsSet("FREESM_ASSET_NO_REUSE") ? QStringList{} : AssetsIndex::sharedCaches();
        if (qEnvironmentVariableIsSet("FREESM_ASSET_QA_CACHE"))
            caches = QStringList{qEnvironmentVariable("FREESM_ASSET_QA_CACHE")};
        qInfo() << "ASSET_QA reused" << index.prepareDownloads(caches, stop);
        static NetJob::Ptr job;
        job = index.getDownloadJob();
        qInfo() << "ASSET_QA index_us" << read / 1000 << "plan_us" << clock.nsecsElapsed()/1000
                << "objects" << count << "requests" << (job ? job->size() : 0);
        auto done = [clock] {
            qInfo() << "ASSET_QA total_us" << clock.nsecsElapsed()/1000;
            QCoreApplication::exit(0);
        };
        if (!job) return QTimer::singleShot(0, qApp, done);
        job->setAskRetry(false);
        QObject::connect(job.get(), &NetJob::failed, qApp, [] { QCoreApplication::exit(61); });
        QObject::connect(job.get(), &NetJob::succeeded, qApp, done);
        job->start();
    });
}
Q_COREAPP_STARTUP_FUNCTION(benchmarkAssets)
