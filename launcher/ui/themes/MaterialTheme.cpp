#include "MaterialTheme.h"
#include "minecraft/launch/HorizonLanguage.h"
#include <QApplication>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyleHints>
#include <QVariantAnimation>

namespace {
class PressLayer final : public QWidget {
    QPointF origin;
    QPixmap image;
    QVariantAnimation motion;
public:
    PressLayer(QPushButton* button, QPointF point) : QWidget(button), origin(point), image(button->grab()) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(button->rect());
        motion.setDuration(350);
        QEasingCurve curve(QEasingCurve::BezierSpline);
        curve.addCubicBezierSegment({.42,1.67},{.21,.90},{1,1});
        motion.setEasingCurve(curve);
        motion.setStartValue(0.);
        motion.setEndValue(1.);
        connect(&motion,&QVariantAnimation::valueChanged,this,[this]{ update(); });
        connect(&motion,&QVariantAnimation::finished,this,&QObject::deleteLater);
        show();
        motion.start();
    }
    void paintEvent(QPaintEvent*) override {
        const double t = motion.currentValue().toDouble();
        const double time = double(motion.currentTime())/350.;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const double scale = 1 - .035 * qBound(0., t, 1.) * (1.-time);
        p.translate(width()/2.,height()/2.);
        p.scale(scale,scale);
        p.translate(-width()/2.,-height()/2.);
        QPainterPath shape;
        const double r = height()*(.5-.2*qBound(0.,t,1.)*(1.-time));
        shape.addRoundedRect(rect(),r,r);
        p.setClipPath(shape);
        p.drawPixmap(0,0,image);
        auto ink = palette().buttonText().color();
        ink.setAlphaF(.16*(1.-time));
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(origin,t*width(),t*width());
    }
};

class MaterialMotion final : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject* object, QEvent* e) override {
        if (e->type()!=QEvent::MouseButtonPress || !qApp->property("materialMotion").toBool() ||
            !QApplication::isEffectEnabled(Qt::UI_AnimateMenu)) return false;
        auto* button = qobject_cast<QPushButton*>(object);
        auto* mouse = static_cast<QMouseEvent*>(e);
        if (button && button->isEnabled() && mouse->button()==Qt::LeftButton)
            new PressLayer(button,mouse->position());
        return false;
    }
};
}

void MaterialTheme::apply(bool initial)
{
    static auto motion = new MaterialMotion(qApp);
    static bool loaded = false;
    if (!loaded) {
        for (auto file : {"RobotoFlex.ttf","MaterialSymbolsRounded.ttf"})
            QFontDatabase::addApplicationFont(QCoreApplication::applicationDirPath()+"/fonts/"+file);
        qApp->installEventFilter(motion);
        loaded = true;
    }
    ITheme::apply(initial);
}

QString MaterialTheme::name()
{
    return dark ? hzText("Material You · Dark","Material You · Тёмная") :
                  hzText("Material You · Light","Material You · Светлая");
}

QPalette MaterialTheme::colorScheme()
{
    QPalette p;
    auto surface = fadeColor();
    QColor low(dark ? "#1f1f1f" : "#eef1fa"), text(dark ? "#e4e6ed" : "#181c22"),
           primary(dark ? "#a4c9ff" : "#235f9b"), container(dark ? "#23496e" : "#d4e5ff"),
           muted(dark ? "#bdc7d7" : "#48576a");
    p.setColor(QPalette::Window,surface);
    p.setColor(QPalette::Base,low);
    p.setColor(QPalette::AlternateBase,dark ? QColor("#252525") : QColor("#e6ebf7"));
    p.setColor(QPalette::Button,dark ? QColor("#323232") : QColor("#dfe6f2"));
    for (auto role : {QPalette::Text,QPalette::ButtonText,QPalette::WindowText,QPalette::HighlightedText,QPalette::ToolTipText})
        p.setColor(role,text);
    p.setColor(QPalette::Link,primary);
    p.setColor(QPalette::LinkVisited,primary);
    p.setColor(QPalette::ToolTipBase,low);
    p.setColor(QPalette::PlaceholderText,muted);
    p.setColor(QPalette::Highlight,container);
    return fadeInactive(p,fadeAmount(),surface);
}

QString MaterialTheme::appStyleSheet()
{
    return QString(R"(
        QWidget {font-family:"Roboto Flex","Segoe UI";font-size:14px;}
        QDialog, QMainWindow {background:palette(window);}
        QToolBar,QMenuBar,QStatusBar {border:none; padding:4px; background:palette(base);}
        QPushButton, QToolButton {background:palette(button);color:palette(button-text);border:1px solid transparent;
            padding:7px 14px; border-radius:16px; font-weight:550;}
        QToolButton {padding:6px;border-radius:12px;}
        QPushButton:hover,QToolButton:hover {background:%1;}
        QPushButton:focus,QToolButton:focus,QLineEdit:focus,QComboBox:focus {border:1px solid %2;}
        QPushButton:default {background:%2;color:%3;}
        QPushButton:pressed,QPushButton:checked,QToolButton:pressed,QToolButton:checked {background:palette(highlight);
            color:palette(highlighted-text);border-radius:11px;}
        QPushButton:disabled,QToolButton:disabled {background:palette(base);color:palette(placeholder-text);}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox {border:1px solid %4;border-radius:12px;padding:6px 10px;background:palette(base);}
        QComboBox QLineEdit,QSpinBox QLineEdit,QDoubleSpinBox QLineEdit {border:none;padding:0;}
        QTreeView,QListView,QTableView,QTextEdit,QPlainTextEdit {background:palette(base);border:1px solid %4;
            border-radius:16px;padding:6px;outline:none;selection-background-color:palette(highlight);}
        QTreeView::item,QListView::item {padding:3px;border-radius:8px;}
        QTreeView::item:selected,QListView::item:selected {background:palette(highlight);}
        QTabBar::tab,QMenu::item {padding:8px 14px;border-radius:16px;margin:2px;}
        QTabBar::tab:selected,QMenu::item:selected {background:palette(highlight);color:palette(highlighted-text);}
        QTabBar::tab:!selected:hover {background:palette(button);}
        QHeaderView::section {padding:7px;border:0;background:palette(base);color:%2;}
        QGroupBox {border:1px solid %4; border-radius:16px;margin-top:12px;padding-top:12px;}
        QGroupBox::title {subcontrol-origin:margin;left:14px;color:%2;font-weight:600;}
        QMenu {background:palette(base);border:1px solid %4;border-radius:16px;padding:6px;}
        QProgressBar {border:0;background:palette(button);border-radius:7px;text-align:center;}
        QProgressBar::chunk {background:palette(highlight);border-radius:7px;}
    )").arg(dark?"#424242":"#d0deef",dark?"#a4c9ff":"#235f9b",dark?"#0b3256":"#ffffff",dark?"#454950":"#c3cad5");
}

void MaterialTheme::symbol(QPushButton* button, ushort code)
{
    if (!qApp->property("materialMotion").toBool()) return;
    auto* effect = new QVariantAnimation(button);
    effect->setDuration(QApplication::isEffectEnabled(Qt::UI_AnimateMenu) ? 150 : 1);
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment({.31,.94},{.34,1},{1,1});
    effect->setEasingCurve(curve);
    effect->setStartValue(0.);
    effect->setEndValue(1.);
    auto render = [button,code](const QVariant& value) {
        QFont font("Material Symbols Rounded");
        font.setPixelSize(20);
#if QT_VERSION >= QT_VERSION_CHECK(6,7,0)
        font.setVariableAxis("FILL",value.toFloat());
        font.setVariableAxis("wght",400+200*value.toFloat());
#endif
        QPixmap icon(48,48);
        icon.setDevicePixelRatio(2);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setFont(font);
        p.setPen(button->palette().buttonText().color());
        p.drawText(QRect(0,0,24,24), Qt::AlignCenter, QString(QChar(code)));
        p.end();
        button->setIcon(QIcon(icon));
    };
    render(0.);
    QObject::connect(effect,&QVariantAnimation::valueChanged,button,render);
    QObject::connect(button,&QPushButton::pressed,button,[effect]{effect->setDirection(QAbstractAnimation::Forward);effect->start();});
    QObject::connect(button,&QPushButton::released,button,[effect]{effect->setDirection(QAbstractAnimation::Backward);effect->start();});
}
