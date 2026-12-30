#pragma once
#include "launch/LaunchStep.h"
#include "minecraft/auth/AuthSession.h"
#include "MinecraftTarget.h"
#include <QProcess>

namespace Horizon {
QString managerHome();
QString cli();
QString baseTag(const QString& build);
QString nativeVersion(const QString& game, const QString& build);
void saveNativeVersion(const QString& game, const QString& build, const QString& tag);
void configure(QProcess& process, const QString& game);
QString directory(const QString& build);
QString version(const QString& build);
}

class HorizonProfile final : public LaunchStep {
public:
    HorizonProfile(LaunchTask* parent, AuthSessionPtr session) : LaunchStep(parent), m_session(session) {}
    void executeTask() override;
private:
    AuthSessionPtr m_session;
};

class HorizonLaunch final : public LaunchStep {
public:
    HorizonLaunch(LaunchTask* parent, AuthSessionPtr session, MinecraftTarget::Ptr target, const QString& build);
    void executeTask() override;
    void proceed() override;
    bool abort() override;
    void finalize() override;

private:
    enum Stage { Check, Prepare, Play };
    void runStage(Stage stage);
    void output();
    QProcess m_process;
    AuthSessionPtr m_session;
    MinecraftTarget::Ptr m_target;
    QString m_build;
    QString m_root;
    Stage m_stage = Check;
    bool m_cancelled = false;
    class ElyTextures* m_textures = nullptr;
    bool m_waitingForSkin = false;
    bool m_ready = false;
};
