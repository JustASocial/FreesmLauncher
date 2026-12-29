#pragma once
#include "ui/pages/BasePage.h"
#include <QWidget>
#include <QPointer>

class NewInstanceDialog;
class QProcess;
class QTreeWidget;
class QLabel;
class QPushButton;
class QProgressBar;

class HorizonPage final : public QWidget, public BasePage {
public:
    explicit HorizonPage(NewInstanceDialog* dialog);
    ~HorizonPage() override;
    QString id() const override { return "horizon"; }
    QString displayName() const override { return "Horizon · Rust"; }
    QIcon icon() const override;
    void openedImpl() override;
private:
    void refresh();
    void select();
    void install();
    void busy(bool value);
    NewInstanceDialog* m_dialog;
    QTreeWidget* m_list;
    QLabel* m_status;
    QPushButton* m_refresh;
    QPushButton* m_install;
    QProgressBar* m_progress;
    QProcess* m_request = nullptr;
    void populate(const QByteArray& response);
    bool m_busy = false;
    bool m_initialized = false;
};
