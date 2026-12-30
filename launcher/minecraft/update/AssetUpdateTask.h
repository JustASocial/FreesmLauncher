#pragma once
#include "net/NetJob.h"
#include <atomic>
#include <memory>
#include "tasks/Task.h"
class MinecraftInstance;

class AssetUpdateTask : public Task {
    Q_OBJECT
   public:
    AssetUpdateTask(MinecraftInstance* inst);
    virtual ~AssetUpdateTask() = default;

    void executeTask() override;

    bool canAbort() const override;

   public:
    static QString resourceUrl();

   private slots:
    void assetIndexFinished();
    void assetIndexFailed(QString reason);
    void assetsFailed(QString reason);

   public slots:
    bool abort() override;

   private:
    void downloadMissing(const struct AssetsIndex& index);
    std::shared_ptr<std::atomic_bool> m_cancel;
    MinecraftInstance* m_inst;
    NetJob::Ptr downloadJob;
};
