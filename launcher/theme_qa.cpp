// Opt-in integration test. Run only on a disposable portable profile with the offscreen plugin.
#include "Application.h"
#include "InstanceList.h"
#include "ui/InstanceWindow.h"
#include "ui/MainWindow.h"
#include "ui/themes/ThemeManager.h"
#include "ui/instanceview/InstanceView.h"
#include <QAction>
#include <QDialog>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QMenuBar>
#include <QTimer>
#include <QToolBar>
#include <QWizard>
#include <QTreeWidget>
#include <QPushButton>
#include <QTabWidget>

static void themeQA()
{
    const auto out = qEnvironmentVariable("FREESM_QA_OUTPUT");
    if (out.isEmpty() || qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen") return;
    auto* timer = new QTimer(qApp);
    timer->setInterval(500);
    QObject::connect(timer,&QTimer::timeout,qApp,[out,timer] {
        static int step = 0, tries = 0;
        static QStringList baseline;
        static InstanceWindow* edit = nullptr;
        static MainWindow* window = nullptr;
        if (++tries > 70) return QCoreApplication::exit(19);
        if (auto* wizard = qobject_cast<QWizard*>(QApplication::activeModalWidget())) {
            wizard->reject();
            return;
        }
        if (!window) {
            for (auto* w : QApplication::topLevelWidgets()) {
                if (auto* m = qobject_cast<MainWindow*>(w); m && m->isVisible()) window=m;
            }
            if (!window) return;
            window->resize(1120,730);
        }
        auto* view = window->findChild<InstanceView*>();
        if (!view || !view->model() || view->model()->rowCount()<2) return;
        if (!view->currentIndex().isValid()) view->setCurrentIndex(view->model()->index(0,0));
        auto capture = [out](QWidget* w,QString name) {
            if (!w->grab().save(out + "/" + name + ".png")) QCoreApplication::exit(20);
        };
        auto actions = []{
            QStringList result;
            for (auto* action : window->findChildren<QAction*>())
                if (action->objectName().startsWith("action") && !action->text().isEmpty()) result<<action->objectName();
            result.sort();
            return result;
        };
        qInfo()<<"THEME_QA step"<<step;
        switch (step++) {
            case 0:
                baseline=actions();
                qInfo() << "THEME_QA actions" << baseline.size() << "instances" << view->model()->rowCount();
                if (baseline.size()<20) return QCoreApplication::exit(21);
                capture(window,"default");
                APPLICATION->themeManager()->setApplicationTheme("material-you-dark");
                break;
            case 1:
            case 2:
            case 3: {
                if (baseline!=actions()) return QCoreApplication::exit(22);
                auto a=view->visualRect(view->model()->index(0,0));
                auto b=view->visualRect(view->model()->index(1,0));
                if (a.intersects(b) || a.isEmpty() || b.isEmpty()) return QCoreApplication::exit(23);
                capture(window, step==2?"dark":step==3?"compact":"light");
                if(step==2) window->resize(810,620);
                if(step==3) {
                    APPLICATION->themeManager()->setApplicationTheme("material-you-light");
                    window->resize(1120,730);
                }
                if(step==4) {
                    APPLICATION->themeManager()->setApplicationTheme("material-you-dark");
                    auto* instance=APPLICATION->instances()->getInstanceById("Horizon-26.4.1");
                    if (!instance) return QCoreApplication::exit(24);
                    edit=APPLICATION->showInstanceWindow(instance,"mods");
                    edit->resize(1030,720);
                }
                break;
            }
            case 4:
                capture(edit,"mods");
                if (!edit->selectPage("resourcepacks")) return QCoreApplication::exit(25);
                break;
            case 5:
                capture(edit,"resource");
                if (!edit->selectPage("shaderpacks")) return QCoreApplication::exit(26);
                break;
            case 6:
                capture(edit,"shader");
                edit->selectPage("mods");
                break;
            case 7: {
                for (auto* b : edit->findChildren<QPushButton*>()) {
                    if(b->isVisible() && (b->text()=="Download" || b->text()==QString::fromUtf8("Скачать"))) {
                        QTimer::singleShot(0,b,&QPushButton::click);
                        return;
                    }
                }
                return QCoreApplication::exit(27);
            }
            case 8: {
                auto* modal=QApplication::activeModalWidget();
                if(!modal) return QCoreApplication::exit(28);
                auto* tabs=modal->findChild<QTabWidget*>();
                auto* items=modal->findChild<QTreeWidget*>();
                if (items && items->topLevelItemCount()<100 && tries<25) {--step;break;}
                if (!tabs || tabs->count()!=3 || tabs->tabText(2)!="Horizon" || !items || items->topLevelItemCount()<100)
                    return QCoreApplication::exit(29);
                qInfo()<<"THEME_QA registry"<<items->topLevelItemCount();
                capture(modal,"catalog");
                tabs->setCurrentIndex(0);
                break;
            }
            case 9:
                if(auto* modal = QApplication::activeModalWidget()) capture(modal,"modrinth");
                if (auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dlg->reject();
                break;
            case 10:
                if(QApplication::activeModalWidget()) { --step; break; }
                edit->close();
                QTimer::singleShot(0,window,[]{QMetaObject::invokeMethod(window,"on_actionSettings_triggered");});
                break;
            case 11:
                if(auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    capture(dlg,"settings");
                    dlg->reject();
                } else return QCoreApplication::exit(30);
                break;
            case 12:
                QTimer::singleShot(0,window,[]{QMetaObject::invokeMethod(window,"on_actionAddInstance_triggered");});
                break;
            case 13:
                if(auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    capture(dlg,"new-instance");
                    dlg->reject();
                } else return QCoreApplication::exit(31);
                break;
            case 14:
                QTimer::singleShot(0,window,[]{APPLICATION->ShowGlobalSettings(window,"appearance-settings");});
                break;
            case 15: {
                auto* dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                auto* combo=dlg ? dlg->findChild<QComboBox*>("widgetStyleComboBox") : nullptr;
                if (!combo || combo->findData("material-you-dark")<0 || combo->findData("material-you-light")<0)
                    return QCoreApplication::exit(33);
                combo->setCurrentIndex(combo->findData("material-you-dark"));
                if(!qApp->property("materialMotion").toBool()) return QCoreApplication::exit(34);
                capture(dlg,"appearance");
                combo->setCurrentIndex(combo->findData("freesm"));
                dlg->accept();
                break;
            }
            case 16:
                if(baseline!=actions() || qApp->property("materialMotion").toBool()) return QCoreApplication::exit(32);
                capture(window,"restored");
                qInfo()<<"THEME_QA PASS";
                timer->stop();
                QCoreApplication::exit(0);
                break;
        }
    });
    timer->start();
}
Q_COREAPP_STARTUP_FUNCTION(themeQA)
