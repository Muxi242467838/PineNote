// Copyright (c) 2026 zaxen
// 统一主题、像素图标与资源读取。
#ifndef _PINENOTE_BASE_H_
#define _PINENOTE_BASE_H_
#include "DesktopPlatform.h"
#include <QtWidgets>
#include <QtNetwork>
#include <QtSql>
#include <QtConcurrent>
#include <sodium.h>
#include <functional>

// 在所有子控件上方闭合边线，鼠标事件仍交给标题栏和缩放手柄。
class WindowOutline final : public QWidget {
    int radius;
    QRegion border;
    bool applying=false;
public:
    WindowOutline(QWidget *host,int curve):QWidget(host),radius(curve) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setStyleSheet("background:transparent;border:0;");
        host->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *watched,QEvent *event) override {
        auto host=parentWidget();
        const auto type=event->type();
        if (!applying&&host&&watched==host&&(type==QEvent::Show||type==QEvent::Resize||
            type==QEvent::WindowStateChange||type==QEvent::DevicePixelRatioChange)&&
            host->internalWinId()&&!host->isMinimized()) {
            QScopedValueRollback<bool> guard(applying,true);
            const auto scale=host->devicePixelRatioF();
            const bool square=host->isMaximized()||host->isFullScreen();
            border=DesktopPlatform::clipWindow(host->internalWinId(),square?0:qRound(radius*scale),qMax(1,qRound(scale)));
            setGeometry(host->rect());
            // 中心区域完全避开编辑器，输入和滚动时无需重绘描边层。
            const int edge=radius+2;
            setMask(QRegion(rect())-rect().adjusted(edge,edge,-edge,-edge));
            raise();
            update();
        }
        return false;
    }
    void paintEvent(QPaintEvent *) override {
        if (!border.isEmpty()) {
            QPainter painter(this);
            const auto scale=devicePixelRatioF();
            painter.scale(1/scale,1/scale);
            painter.setClipRegion(border);
            auto ink=parentWidget()->palette().color(QPalette::WindowText);
            ink.setAlpha(85);
            painter.fillRect(border.boundingRect(),ink);
        }
    }
};

// 统一轮廓抗锯齿，保留控件或文档指定的字体、字号和字重。
inline QFont smoothFont(QFont face) {
    face.setHintingPreference(QFont::PreferNoHinting);
    face.setStyleStrategy(QFont::StyleStrategy(face.styleStrategy()|QFont::PreferOutline|QFont::PreferAntialias));
    return face;
}

// 自动切换源码模式和正文绘制缓存共用长文判断的两个阈值。
inline constexpr int largeNoteCharacters=60000;
inline constexpr int largeNoteLines=1200;

inline QByteArray ReadBytes(const QString &_strPath)
{
    QFile objFile(_strPath);
    if (!objFile.open(QIODevice::ReadOnly))
    {
        return {};
    }
    return objFile.readAll();
}

inline QString ReadText(const QString &_strPath)
{
    return QString::fromUtf8(ReadBytes(_strPath));
}

// 验收时用临时目录隔离配置和账号，正常启动沿用本机应用目录。
inline QString DataRoot()
{
    const QString c_strTest = qEnvironmentVariable("PINE_QT_DATA");
    if (!c_strTest.isEmpty())
    {
        return c_strTest;
    }
    // 已使用预览版的用户继续读取原目录，避免账号、设置和图片失联。
    const auto current=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const auto legacy=current+"Qt";
    return QDir(legacy).exists()?legacy:QDir(current).filePath("desktop");
}

// 每个字符对应一个像素格，点号留空，井号和其余字符分别使用主色与亮色。
inline QPixmap Sprite(const QString &_strRows,const QColor &_clrInk,const QColor &_clrLight,int _nUnit=2)
{
    const auto c_lstRows = _strRows.split('/');
    QPixmap objImg(c_lstRows.first().size()*_nUnit,c_lstRows.size()*_nUnit);
    objImg.fill(Qt::transparent);
    QPainter objPen(&objImg);
    for (int nY=0;nY<c_lstRows.size();++nY)
    {
        const auto &strRow=c_lstRows[nY];
        for (int nX=0;nX<strRow.size();++nX)
        {
            if (strRow[nX]!='.')
            {
                objPen.fillRect(nX*_nUnit,nY*_nUnit,_nUnit,_nUnit,strRow[nX]=='#'?_clrInk:_clrLight);
            }
        }
    }
    objPen.end();
    return objImg;
}

class Theme
{
public:
    QColor m_clrPaper;
    QColor m_clrPanel;
    QColor m_clrInk;
    QColor m_clrMuted;
    QColor m_clrAccent;
    QColor m_clrCode;
    QColor m_clrShade;
    // 名称与主题资源按索引对应，调整顺序会改变旧配置选中的主题。
    QStringList m_lstNames={"青瓷","暖砂","雾蓝","丁香","暮色","纯白","纯黑"};
    QMap<QString,QString> m_mapSprites;

    void Apply(int _nIndex,QWidget *preview=nullptr)
    {
        const auto c_lstLines=ReadText(":/themes.txt").trimmed().split('\n');
        const auto c_lstColors=c_lstLines.value(qBound(0,_nIndex,6)).trimmed().split(' ');
        QColor *arrColors[]={&m_clrPaper,&m_clrPanel,&m_clrInk,&m_clrMuted,&m_clrAccent,&m_clrCode,&m_clrShade};
        for (int n=0;n<7;++n)
        {
            *arrColors[n]=QColor("#"+c_lstColors.value(n));
        }
        const auto c_lstIcons=ReadText(":/sprites.txt").split('\n',Qt::SkipEmptyParts);
        for (const QString &strIcon:c_lstIcons)
        {
            m_mapSprites.insert(strIcon.section('=',0,0),strIcon.section('=',1).trimmed());
        }
        const QString c_strSheet=QString::fromUtf8(R"CSS(
            QWidget { background:%1; color:%3; font: 10.5pt "%8"; }
            QMainWindow, QDialog, QMessageBox {background:%1;}
            QWidget#panel, QWidget#panel QLabel, QStackedWidget#sidePages, QStackedWidget#sidePages > QWidget,QStackedWidget#sidePages QLabel, QListView, QTreeView, QTreeWidget, QListWidget, QTabBar::tab, QToolButton, QPushButton {background:%2;}
            QWidget#sideGrip {background:%2;border-right:1px solid %6;}
            QWidget#sideGrip:hover {background:%4;border:0;}
            QTreeView,QTreeWidget,QListView,QListWidget,QTextEdit,QTextBrowser,QScrollArea {border:0; outline:none;}
            QTreeView::item,QListView::item,QTreeWidget::item,QListWidget::item {padding:7px 4px; border-radius:7px; min-height:19px;}
            QTreeView::item:selected,QListView::item:selected,QTreeWidget::item:selected,QListWidget::item:selected,QToolButton:checked {background:%6; color:%5; font-weight:bold;}
            QPushButton,QToolButton,QTabBar::tab {border:0; padding:6px 10px; border-radius:8px; margin:2px;}
            QPushButton:hover,QToolButton:hover,QTreeView::item:hover,QListView::item:hover,QTreeWidget::item:hover,QListWidget::item:hover {background:%6;color:%5;}
            QPushButton#primary,QTabBar::tab:selected {background:%5;color:%1;}
            QLineEdit,QSpinBox,QComboBox,QKeySequenceEdit {border:1px solid %4; border-radius:6px; padding:5px; background:%1;}
            QLineEdit:focus {border-color:%5;}
            QTabWidget::pane {border:none; padding:8px;}
            QScrollBar:vertical {width:12px;background:%2;}
            QScrollBar::handle:vertical {background:%4;min-height:25px;border-radius:3px;}
            QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
            QLabel#zoomHint {background:%5;color:%1;border-radius:8px;font-weight:bold;padding:6px 12px;}
            QLabel#heading {font-weight:bold;color:%5;}
            QFrame#settingsShell {background:%1;border:0;}
            QWidget#titleBar, QWidget#titleBar QLabel {background:%2;}
            QWidget#titleBar QToolButton {padding:0; margin:0; font-size:15pt;}
            QWidget#titleBar QToolButton:hover {background:%5; color:%1;}
            QLineEdit#codeLanguage {padding:1px 5px;font-weight:bold; color:%5;}
            QToolBar {border:0;border-bottom:1px solid %6;spacing:2px;padding:8px 15px;background:%1;}
            QToolBar QToolButton {background:transparent;margin:0;padding:0;border:0;border-radius:5px;min-width:34px;max-width:34px;min-height:31px;max-height:31px;}
            QToolBar QToolButton:hover {background:%6;border-bottom:2px solid %4;}
            QToolBar QToolButton:checked {background:%7;border-bottom:2px solid %4;}
            QToolBar QToolButton:pressed {padding-top:4px;border-bottom:0;background:%7;}
            QToolBar::separator {width:12px;background:transparent;}
            QPushButton#account {color:%5;padding:3px 10px;background:%1;}
            QStatusBar QPushButton#identity {padding:2px 8px;margin-left:44px;font-weight:bold;color:%5;}
            QTreeWidget::item {padding:8px 6px;min-height:20px;}
            QTreeWidget::item:selected {background:%7;color:%5;border-left:3px solid %5;}
            QToolButton:checked {background:%7;}
            QToolButton {background:transparent;}
            QStatusBar {background:%2;border:0;}
            QStatusBar::item {border:0;}
            QStatusBar QLabel {background:%2;padding:5px;}
            QWidget#titleStrip,QWidget#titleStrip QLabel {background:%2;}
            QWidget#titleStrip QLabel#brand {font-weight:bold;color:%5;font-size:11pt;}
            QWidget#titleStrip QToolButton {background:transparent;padding:0;margin:0;border-radius:6px;font:14pt "%9";}
            QWidget#titleStrip QToolButton:hover {background:%7;}
            QWidget#titleStrip QToolButton#closeWindow:hover {background:#c44747;color:white;}
            QToolBar QToolButton {border-radius:7px;min-width:36px;max-width:36px;min-height:34px;max-height:34px;}
            QToolBar QToolButton:hover,QToolBar QToolButton:checked {background:%7;border-bottom:2px solid %5;}
            QToolBar QToolButton:pressed {background:%7;padding-top:3px;border:0;}
            QTextEdit {selection-background-color:%5;selection-color:%1;}
            QToolBar QToolButton#headingButton,QToolBar QToolButton#splitButton {padding-right:14px;}
            QToolButton#headingButton::menu-button,QToolButton#splitButton::menu-button {width:14px;border:0;border-left:1px solid %6;border-top-right-radius:6px;border-bottom-right-radius:6px;}
            QToolButton#headingButton::menu-button:hover,QToolButton#splitButton::menu-button:hover {background:%7;}
            QMenu {background:%1;color:%3;padding:5px;border:1px solid %4;}
            QMenu::item {padding:7px 20px 7px 26px;border-radius:5px;}
            QMenu::item:selected {background:%7;color:%5;}
            QMenu::item:checked {font-weight:bold;color:%5;}
            QToolBar QPushButton#account {min-width:58px;min-height:24px;background:%2;color:%5;border-radius:9px;padding:5px 12px;}
            QToolBar QPushButton#account:hover {background:%7;}
            QScrollBar:vertical {background:%1;width:13px;margin:1px 2px;}
            QScrollBar::handle:vertical {background:%4;min-height:36px;border-radius:4px;}
            QScrollBar::handle:vertical:hover {background:%5;}
            QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
            QFrame#settingsShell {background:%1;border:0;}
            QFrame#settingsShell QWidget#titleBar,QFrame#settingsShell QWidget#titleBar QLabel {background:%1;font-weight:bold;color:%5;}
            QListWidget#settingsNav {padding:10px 5px;border-radius:9px;background:%2;}
            QListWidget#settingsNav::item {padding:6px 10px;border-radius:8px;}
            QListWidget#settingsNav::item:selected {background:%7;color:%5;font-weight:bold;}
            QFrame#settingsShell QLabel#heading {font-size:14pt;color:%5;font-weight:bold;}
            QFrame#settingsShell QSpinBox,QFrame#settingsShell QComboBox,QFrame#settingsShell QLineEdit {border:1px solid %6;border-radius:7px;background:%2;padding:6px 10px;min-height:19px;}
            QFrame#settingsShell QSpinBox:focus,QFrame#settingsShell QComboBox:focus {border-color:%5;}
            QFrame#settingsShell QPushButton {min-height:23px;padding:6px 16px;}
            QFrame#settingsShell QLabel#shortcutGroup {font-weight:bold;color:%5;padding:6px 0 3px;border-bottom:1px solid %6;}
            QFrame#settingsShell QLabel#shortcutHint {font-size:10pt;color:%5;}
            QFrame#settingsShell QScrollArea#shortcutScroll {border:0;background:%1;}
            QFrame#settingsShell QKeySequenceEdit {border:0;background:transparent;padding:0;}
            QFrame#settingsShell QKeySequenceEdit QLineEdit {font-size:10pt;padding:3px 8px;min-height:19px;background:%2;border:1px solid transparent;border-bottom:2px solid %6;}
            QFrame#settingsShell QKeySequenceEdit QLineEdit:hover {border-color:%4;background:%7;}
            QFrame#settingsShell QKeySequenceEdit QLineEdit:focus {border-color:%5;background:%7;color:%5;}
            QFrame#settingsShell QKeySequenceEdit QLineEdit[issue="true"] {border-color:%10;color:%10;}
            QFrame#settingsShell QLabel#shortcutHint[issue="true"] {color:%10;}
            QFrame#settingsShell QToolButton#settingsClose {background:transparent;color:%3;margin:0;padding:0;font-size:14pt;border-radius:6px;}
            QFrame#settingsShell QToolButton#settingsClose:hover {background:%6;color:%5;}
            QFrame#settingsShell QLabel#stepIndex {background:%6;color:%5;border-radius:6px;font-size:10pt;font-weight:bold;}
            QFrame#settingsShell QLabel#stepDetail {font-size:10pt;}
            QFrame#settingsShell QPushButton#legacyOptions {font-size:10pt;text-align:left;color:%5;padding:6px 14px;}
            QFrame#settingsShell QLineEdit:focus {border-color:%5;}
            QFrame#settingsShell QLabel#settingsHint {font-size:9.5pt;color:%5;}
            QFrame#settingsShell QLabel#fieldLabel,QPushButton#prefToggle {font-size:11.5pt;font-weight:bold;color:%3;}
            QFrame#settingsShell QLabel#settingsMessage {font-size:9.5pt;color:%5;}
            QFrame#settingsShell QScrollArea#settingsScroll {border:0;background:%1;}
            QFrame#settingsShell QComboBox {min-height:20px;padding:6px 22px 6px 9px;}
            QFrame#settingsShell QComboBox:hover {border-color:%4;}
            QFrame#fontPicker QListView#fontList {background:%1;border:0;outline:0;}
            QFrame#fontPicker QLineEdit#fontSearch {background:%2;border:1px solid %5;border-radius:6px;font-size:10pt;padding:5px 8px;}
            QFrame#settingsShell QWidget#stepControl {background:%2;border:1px solid %6;border-radius:8px;}
            QFrame#settingsShell QWidget#stepControl QSpinBox {font-size:10pt;min-height:23px;padding:1px;margin:0;border:1px solid transparent;border-radius:5px;}
            QFrame#settingsShell QWidget#stepControl QSpinBox:focus {background:%1;border-color:%5;}
            QFrame#settingsShell QWidget#stepControl QSpinBox QLineEdit {background:transparent;padding:0;margin:0;border:0;}
            QFrame#settingsShell QFrame#previewSheet {background:%1;border:1px solid %6;border-radius:9px;}
            QWidget#previewTitle,QWidget#previewTitle QLabel {background:%2;color:%5;font-weight:bold;border-top-left-radius:8px;border-top-right-radius:8px;}
            QFrame#settingsShell QPushButton#resetTypography {color:%5;padding:3px 12px;min-height:22px;font-size:10pt;}
            QFrame#settingsShell QPushButton#primary {background:%5;color:%1;border-radius:7px;font-weight:bold;padding:6px 22px;}
            QFrame#settingsShell QPushButton#primary:hover {background:%3;}
            QToolButton#stepper {color:%5;background:transparent;padding:0;margin:0;border-radius:6px;font:14pt "%9";}
            QToolButton#stepper:hover,QToolButton#stepper:focus {background:%7;}
            QToolButton#stepper:disabled {background:transparent;color:%4;}
            QLabel#sampleFocus {font-size:9.5pt;}
            QToolButton#stepper:pressed {background:%5;color:%1;}
            QTextEdit#typePreview {background:%1;color:%3;border:0;border-radius:8px;}
            QFrame#socialShell {background:%1;border:0;}
            QListWidget#shareFriends {border-radius:8px;padding:5px;}
            QListWidget#shareFriends::item {padding:9px 10px;}
            QListWidget#shareFriends::item:selected {background:%5;color:%1;}
            QFrame#socialShell QRadioButton:disabled {color:%4;}
            QFrame#socialShell QRadioButton:checked {color:%5;font-weight:bold;}
            QFrame#socialShell QLabel#socialHeading {font-weight:bold;color:%5;font-size:13pt;}
            QFrame#socialShell QToolButton {font-size:14pt;padding:0;}
            QFrame#socialShell QToolButton:hover {background:%7;}
            QFrame#socialShell QLineEdit {background:%2;border:1px solid %6;padding:10px 12px;border-radius:8px;}
            QFrame#socialShell QLineEdit:focus {border:1px solid %5;}
            QFrame#socialShell QPushButton {padding:7px 14px;}
            QFrame#socialShell QPushButton#primary {padding:10px 22px;border-radius:8px;background:%5;color:%1;font-weight:bold;}
            QFrame#socialShell QPushButton#linkDanger {background:transparent;color:#bf5858;}
            QFrame#socialShell QPushButton#danger {background:#b54848;color:white;}
            QFrame#socialShell QPushButton#danger:hover {background:#993e3e;}
            QFrame#socialShell QPushButton#linkDanger:hover {background:%7;}
            QFrame#socialShell QPushButton#primary:hover {background:%3;color:%1;}
            QFrame#socialShell QPushButton#primary:pressed {background:%4;color:%1;}
            QFrame#socialShell QLabel#helper {font-size:9pt;color:%5;}
            QLabel#presence {padding:10px 12px;background:%2;color:%5;border-radius:8px;}
            QWidget#noteCard {background:transparent;}
            QFrame#socialShell QPushButton#viewNote {background:%5;color:%1;border-radius:6px;margin:0;padding:0;font-size:9.5pt;}
            QFrame#socialShell QPushButton#viewNote:hover,QFrame#socialShell QPushButton#viewNote:focus {background:%3;}
            QFrame#socialShell QPushButton#viewNote:pressed {background:%4;}
            QListWidget#conversation,QLabel#emptyPeople {background:%2;border-radius:10px;border:none;padding:4px;}
            QListWidget#peopleList {background:%1;border:0;}
            QTabBar#socialTabs {background:%2;border-radius:9px;}
            QTabBar#socialTabs::tab {padding:8px 6px;margin:3px;border-radius:7px;background:%2;}
            QTabBar#socialTabs::tab:selected {background:%5;color:%1;font-weight:bold;}
            QTabBar#socialTabs::tab:!selected:hover {background:%7;}
            QFrame#medalOn {background:%6;border-radius:10px;}
            QFrame#medalOff {background:%2;border-radius:10px;}
            QFrame#medalOn QLabel,QFrame#medalOff QLabel {background:transparent;}
            QFrame#medalOn QLabel#stampOn {background:%5;border-radius:9px;}
            QFrame#medalOff QLabel#stampOff {background:%7;border-radius:9px;}
            QLabel#locked {font-weight:bold;}
            QFrame#socialShell QPushButton#primary:disabled {background:%6;color:%4;}
            QFrame#notificationDot {background:#e16251;border:1px solid %1;border-radius:4px;}
            QToolTip {color:%3;background:%2;border:1px solid %4;}
        )CSS").arg(m_clrPaper.name(),m_clrPanel.name(),m_clrInk.name(),m_clrMuted.name(),m_clrAccent.name(),m_clrShade.name(),QString("rgba(%1,%2,%3,52)").arg(m_clrAccent.red()).arg(m_clrAccent.green()).arg(m_clrAccent.blue()),
            DesktopPlatform::defaults().textFont,DesktopPlatform::defaults().controlFont,
            QString(m_clrPaper.lightness()<128?"#ffad98":"#ae442c"));
        // 设置中的预览只换局部样式，保存主题后才刷新整个应用。
        if (preview) {
            preview->setStyleSheet(c_strSheet);
            return;
        }
        qApp->setStyleSheet(c_strSheet);
    }
};
#endif // _PINENOTE_BASE_H_
