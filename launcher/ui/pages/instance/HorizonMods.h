#pragma once
#include "ui/pages/BasePage.h"
#include <QProcess>
#include <QWidget>
#include <QQueue>
#include <QLockFile>
#include <memory>

class MinecraftInstance;
class QLineEdit;
class QComboBox;
class QTreeWidget;
class QLabel;
class QPushButton;
class QProgressBar;

class HorizonMods final : public QWidget, public BasePage {
public:
    explicit HorizonMods(MinecraftInstance* instance);
    ~HorizonMods() override;
    QString id() const override { return "mods"; }
    QString displayName() const override { return "Horizon · Mods"; }
    QIcon icon() const override { return QIcon::fromTheme("loadermods"); }
    void openedImpl() override;
    bool apply() override;
private:
    void load();
    void filter();
    void selection();
    void execute(const QStringList& args);
    void next();
    void finished(bool success);
    MinecraftInstance* m_instance;
    QString m_game, m_build, m_tag;
    QProcess m_cli;
    QQueue<QStringList> m_commands;
    std::unique_ptr<QLockFile> m_lock;
    QLineEdit* m_search;
    QComboBox* m_filter;
    QTreeWidget* m_list;
    QLabel *m_detail, *m_status, *m_count;
    QPushButton *m_install, *m_switch, *m_remove, *m_refresh, *m_compile, *m_reset;
    QProgressBar* m_progress;
    bool m_loaded = false;
};
