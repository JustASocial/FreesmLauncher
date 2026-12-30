#include "MaterialTheme.h"
#include "minecraft/launch/HorizonLanguage.h"
#include <QApplication>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QToolButton>
#include <QStyleHints>
#include <QVariantAnimation>

namespace {
class PressLayer final : public QWidget {
    QPointF origin;
    QPixmap image;
    QVariantAnimation motion;
public:
    PressLayer(QAbstractButton* button, QPointF point) : QWidget(button), origin(point), image(button->grab()) {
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
        auto* button = qobject_cast<QAbstractButton*>(object);
        if (!qobject_cast<QPushButton*>(button) && !qobject_cast<QToolButton*>(button)) return false;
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
    p.setColor(QPalette::Dark,dark ? QColor("#788699") : QColor("#63738a"));
    p.setColor(QPalette::Mid,dark ? QColor("#5e6671") : QColor("#8b9bb1"));
    p.setColor(QPalette::Light,dark ? QColor("#8e9bac") : QColor("#c7d4e4"));
    return fadeInactive(p,fadeAmount(),surface);
}

QString MaterialTheme::appStyleSheet()
{
    return QString(R"(
        QWidget {font-family:"Roboto Flex","Segoe UI";font-size:14px;}
        QDialog, QMainWindow {background:palette(window);}
        QToolBar,QMenuBar,QStatusBar {border:none; padding:4px; background:palette(window);color:palette(window-text);}
        QToolBar {spacing:4px;}
        QToolBar#mainToolBar {padding:8px;spacing:6px;}
        QToolBar#instanceToolBar {background:palette(base);border-radius:20px;padding:8px;spacing:3px;margin:6px;}
        QToolBar::separator {background:transparent;width:4px;height:4px;}
        QMenuBar::item {border-radius:12px;padding:4px 10px;}
        QMenuBar::item:selected, QMenuBar::item:pressed {background:palette(highlight);color:palette(highlighted-text);}
        QMenuBar::item:disabled, QMenu::item:disabled {color:palette(placeholder-text);}
        QToolTip {color:palette(tool-tip-text);background:palette(tool-tip-base);padding:6px;border:1px solid %4;}
        QStatusBar::item {border:none;}
        QToolBar#newsToolBar QToolButton {background:transparent;color:palette(button-text);}
        QToolBar#newsToolBar QToolButton:hover {background:palette(button);}
        QToolBar#instanceToolBar QToolButton {background:transparent;padding:5px 10px;border-radius:14px;}
        QToolBar#instanceToolBar QToolButton:hover {background:%1;}
        QToolBar#instanceToolBar QToolButton#actionLaunchInstanceButton:enabled {background:palette(highlight);color:palette(highlighted-text);font-weight:650;}
        QToolBar#instanceToolBar QToolButton#actionLaunchInstanceButton:pressed {background:%2;color:%3;}
        QToolBar#instanceToolBar QToolButton#changeIconButton {padding:4px;}
        QToolBar#mainToolBar QToolButton {padding:8px 11px;border-radius:16px;}
        QToolButton::menu-button {border:0;background:transparent;width:15px;}
        QToolButton[popupMode="1"] {padding-right:18px;}
        #nameLabel {color:palette(window-text);font-weight:600;}
        #nameLabel QTextEdit {background:transparent;color:palette(window-text);border:none;padding:0;margin:0;}
        QToolBar#mainToolBar QToolButton#qt_toolbar_ext_button {padding:0 2px;min-width:16px;}
        QToolBar#instanceToolBar QToolButton:disabled {background:transparent;color:palette(placeholder-text);}
        QTabWidget::pane {border:1px solid %4;border-radius:16px;padding:4px;}
        QDialogButtonBox QPushButton {min-width:60px;}
        QSplitter::handle {background:transparent;}
        QCheckBox,QRadioButton {spacing:8px;}
        QRadioButton::indicator {width:14px;height:14px;border:2px solid palette(mid);border-radius:9px;}
        QRadioButton::indicator:checked {background:%2;border:4px solid palette(button);width:10px;height:10px;}
        QRadioButton::indicator:disabled {background:palette(base);border-color:%4;}
        QCheckBox::indicator:unchecked {width:14px;height:14px;border:2px solid palette(mid);border-radius:5px;}
        QCheckBox::indicator:checked {width:18px;height:18px;image:url(:/icons/multimc/scalable/material-check.svg);border:none;}
        QCheckBox::indicator:disabled {border-color:%4;}
        QScrollBar:vertical {width:12px;border:0;background:transparent;margin:2px;}
        QScrollBar::handle:vertical {min-height:32px;background:%4; border-radius:4px;margin:2px;}
        QScrollBar::handle:vertical:hover {background:%2;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
        QPushButton, QToolButton {background:palette(button);color:palette(button-text);border:1px solid transparent;
            padding:7px 14px; border-radius:16px; font-weight:550;}
        QToolButton {padding:6px;border-radius:12px;}
        QPushButton:hover,QToolButton:hover {background:%1;}
        QPushButton:focus,QToolButton:focus,QLineEdit:focus,QComboBox:focus {border:1px solid %2;}
        QPushButton:default:enabled {background:%2;color:%3;}
        QPushButton:pressed,QPushButton:checked,QToolButton:pressed,QToolButton:checked {background:palette(highlight);
            color:palette(highlighted-text);border-radius:11px;}
        QPushButton:disabled,QToolButton:disabled {background:palette(base);color:palette(placeholder-text);}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox {border:1px solid %4;border-radius:12px;padding:6px 10px;background:palette(base);}
        QComboBox QLineEdit,QSpinBox QLineEdit,QDoubleSpinBox QLineEdit {border:none;padding:0;}
        QTreeView,QListView,QTableView,QTextEdit,QPlainTextEdit {background:palette(base);border:1px solid %4;
            border-radius:16px;padding:6px;outline:none;selection-background-color:palette(highlight);}
        QTreeView::item {padding:3px 6px;border-radius:0;}
        QListView::item {padding:4px;border-radius:12px;}
        QTreeView::item:selected,QListView::item:selected {background:palette(highlight);color:palette(highlighted-text);}
        QAbstractItemView {selection-color:palette(highlighted-text);}
        QTreeView::item:!selected:hover,QListView::item:!selected:hover {background:palette(button);}
        QTabBar::tab {padding:7px 12px;border-radius:16px;margin:2px;color:palette(window-text);}
        QMenu::item {padding:7px 30px 7px 32px;border-radius:15px;margin:1px;color:palette(window-text);}
        QMenu::separator {height:1px;margin:4px 12px;background:%4;}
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
