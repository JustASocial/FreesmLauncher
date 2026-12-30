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
    explicit HorizonMods(MinecraftInstance* instance, QString kind, bool catalog = false);
    ~HorizonMods() override;
    QString id() const override;
    QString displayName() const override;
    QIcon icon() const override;
    bool busy() const { return bool(m_lock) && !m_cli.arguments().contains("search"); }
    void openedImpl() override;
    bool apply() override;
private:
    void browse();
    void load();
    void icons();
    void localAction(bool remove);
    QString m_kind;
    bool m_catalog;
    QHash<QString,bool> m_packs;
    class QNetworkAccessManager* m_network;
    void filter();
    void selection();
    void execute(const QStringList& args);
    void next();
    void finished(bool success);
    MinecraftInstance* m_instance;
    QString m_game, m_build, m_tag;
    QProcess m_cli;
    QProcess m_reader;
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
