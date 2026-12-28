// Copyright (c) 2026 zaxen
// 独立保存主题、编辑、快捷键和连接偏好。
#ifndef _PINENOTE_PREFERENCES_H_
#define _PINENOTE_PREFERENCES_H_
#include "EditorShortcuts.h"
#include "TypographyPane.h"
#include "SettingsControls.h"

class Preferences
{
public:
    int m_nTheme=2;
    QList<int> sizes{25,21,18,16,15,14,13,14,115};
    EditorFonts faces;
    static constexpr int defaultSidebar=221;
    static constexpr int minSidebar=190;
    static constexpr int maxSidebar=600;
    int sidebarWidth=defaultSidebar;
    int m_nMargin=32;
    bool m_bFast=true;
    bool m_bLiteral=false;
    bool m_bClipboard=false;
    bool m_bRemember=true;
    bool m_bAlerts=true;
    bool m_bPresence=true;
    QString m_strAddress;
    QString m_strPin;
    QString m_strFolder;
    QStringList m_lstKeys=restoreShortcuts();

    static QString Path()
    {
        return QDir(DataRoot()).filePath("preferences.json");
    }

    QString Error(bool *pinIssue=nullptr) const
    {
        if (pinIssue) {
            *pinIssue=false;
        }
        const auto problem=shortcutProblem(m_lstKeys);
        if (!problem.isEmpty()) {
            return problem;
        }
        if (!m_strAddress.isEmpty())
        {
            const QUrl c_objUrl(m_strAddress,QUrl::StrictMode);
            if (!c_objUrl.isValid()||c_objUrl.host().isEmpty()||c_objUrl.scheme()!="https"||c_objUrl.path()!="/pine"||!c_objUrl.userInfo().isEmpty()||c_objUrl.hasQuery()||c_objUrl.hasFragment())
            {
                return "请填写 https://主机:18765/pine 或留空。";
            }
        }
        static const QRegularExpression s_rePin("^[A-F0-9]{64}$");
        if (!m_strPin.isEmpty()&&!s_rePin.match(m_strPin).hasMatch())
        {
            if (pinIssue) {
                *pinIssue=true;
            }
            return "指纹应为 64 位十六进制。";
        }
        return {};
    }

    // 旧配置可能缺少字体和字号项，逐项补默认值并限制到控件支持的范围。
    static Preferences Load()
    {
        Preferences objResult;
        const auto c_objJson=QJsonDocument::fromJson(ReadBytes(Path())).object();
        objResult.m_nTheme=qBound(0,c_objJson["theme"].toInt(2),6);
        objResult.faces=EditorFonts::fromJson(c_objJson["fonts"].toObject());
        const auto sizesJson=c_objJson["typography"].toArray();
        for (int i=0;i<objResult.sizes.size() && i<sizesJson.size();++i) {
            objResult.sizes[i]=qBound(i==8?100:8,sizesJson.at(i).toInt(objResult.sizes[i]),i==8?220:64);
        }
        objResult.sidebarWidth=qBound(minSidebar,c_objJson["sidebarWidth"].toInt(defaultSidebar),maxSidebar);
        objResult.m_nMargin=qBound(0,c_objJson["margin"].toInt(32),500);
        objResult.m_bFast=c_objJson["fast"].toBool(true);
        objResult.m_bLiteral=c_objJson["literal"].toBool(false);
        objResult.m_bClipboard=c_objJson["clipboardImage"].toBool(false);
        objResult.m_bRemember=c_objJson["remember"].toBool(true);
        objResult.m_bAlerts=c_objJson["alerts"].toBool(true);
        objResult.m_bPresence=c_objJson["presence"].toBool(true);
        objResult.m_strFolder=c_objJson["folder"].toString();
        objResult.m_strAddress=c_objJson["address"].toString();
        objResult.m_strPin=c_objJson["pin"].toString();
        objResult.m_lstKeys=restoreShortcuts(c_objJson["keys"].toArray());
        if (!objResult.Error().isEmpty())
        {
            return Preferences();
        }
        return objResult;
    }

    // 整份配置校验通过后再原子替换，失败时保留上次保存的文件。
    bool Save() const
    {
        if (!Error().isEmpty()||!QDir().mkpath(DataRoot()))
        {
            return false;
        }
        QJsonObject objData;
        objData["theme"]=m_nTheme;
        QJsonArray sizesJson;
        for (int size:sizes) {
            sizesJson.append(size);
        }
        objData["typography"]=sizesJson;
        objData["fonts"]=faces.toJson();
        objData["sidebarWidth"]=sidebarWidth;
        objData["margin"]=m_nMargin;
        objData["fast"]=m_bFast;
        objData["literal"]=m_bLiteral;
        objData["clipboardImage"]=m_bClipboard;
        objData["remember"]=m_bRemember;
        objData["alerts"]=m_bAlerts;
        objData["presence"]=m_bPresence;
        objData["address"]=m_strAddress;
        objData["pin"]=m_strPin;
        objData["folder"]=m_strFolder;
        objData["keys"]=QJsonArray::fromStringList(m_lstKeys);
        const auto c_bufData=QJsonDocument(objData).toJson();
        QSaveFile objFile(Path());
        return objFile.open(QIODevice::WriteOnly)&&objFile.write(c_bufData)==c_bufData.size()&&objFile.commit();
    }
};

class OptionsDialog : public QDialog
{
    Theme colors;
    QFormLayout *typographyForm=nullptr;
    QFormLayout *shortcutForm=nullptr;
    Preferences m_objDraft;
    ShortcutPane *shortcuts=nullptr;
    QButtonGroup *themeButtons=nullptr;
    TypographyPane *typography=nullptr;
    QSpinBox *m_pMargin=nullptr;
    QPushButton *advanced=nullptr;
    QLineEdit *m_pAddress=nullptr;
    QLineEdit *m_pPin=nullptr;
    QLabel *m_pError=nullptr;
    QStackedWidget *m_pPages=nullptr;
    // 各页共用表单边距和滚动区域，窄窗口仍能访问下方选项。
    QFormLayout *Page(const QString &title,bool scrollable=true) {
        auto page=new QWidget(m_pPages);
        auto form=new QFormLayout(page);
        form->setContentsMargins(25,14,25,12);
        form->setVerticalSpacing(12);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto heading=new QLabel(title,page);
        heading->setObjectName("heading");
        if (title=="字体与排版") {
            auto bar=new QHBoxLayout();
            bar->addWidget(heading,1);
            auto reset=new QPushButton("恢复默认排版",page);
            reset->setObjectName("resetTypography");
            reset->setAutoDefault(false);
            bar->addWidget(reset);
            connect(reset,&QPushButton::clicked,this,[this] {
                if (typography) {
                    typography->reset(Preferences().sizes);
                }
            });
            form->addRow(bar);
        } else {
            form->addRow(heading);
        }
        if (scrollable) {
            auto scroll=new QScrollArea(m_pPages);
            scroll->setObjectName("settingsScroll");
            scroll->setWidgetResizable(true);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidget(page);
            m_pPages->addWidget(scroll);
        } else {
            m_pPages->addWidget(page);
        }
        return form;
    }

    SettingSwitch *addSwitch(QFormLayout *form,const QString &title,const QString &description,bool &value) {
        auto button=new SettingSwitch(title,description,colors,this);
        button->setChecked(value);
        connect(button,&QPushButton::toggled,this,[&value](bool enabled){value=enabled;});
        form->addRow(button);
        return button;
    }

    void networkPage(QFormLayout *form,SettingSwitch *discovery) {
        auto here=addSwitch(form,"自动发现局域网好友","同网成员可见你的昵称和身份短码，关闭后暂停同网聊天。",m_objDraft.m_bPresence);
        here->setAccessibleName("局域网自动发现");
        // 两个入口共用同一份草稿，直到保存时才改变真实的网络状态。
        connect(here,&QPushButton::toggled,discovery,&QPushButton::setChecked);
        connect(discovery,&QPushButton::toggled,here,&QPushButton::setChecked);
        auto guide=new QWidget(this);
        auto steps=new QGridLayout(guide);
        steps->setHorizontalSpacing(12);
        steps->setContentsMargins(5,8,5,8);
        steps->setVerticalSpacing(14);
        const QStringList titles{"连接同一网络","查找好友","核对身份"};
        const QStringList details{"双方登录 PineNote 并开启自动发现，无需填写 IP。",
                                   "在好友栏打开「局域网 / 加好友」，选择「添加好友」。",
                                   "核对对方的短码并发送申请，对方同意后即可聊天。"};
        for (int i=0;i<titles.size();++i) {
            auto number=new QLabel(QString::number(i+1),guide);
            number->setObjectName("stepIndex");
            number->setFixedSize(24,24);
            number->setAlignment(Qt::AlignCenter);
            auto title=new QLabel(titles[i],guide);
            styleSettingTitle(title);
            auto hint=new QLabel(details[i],guide);
            hint->setWordWrap(true);
            hint->setObjectName("stepDetail");
            steps->addWidget(number,i,0);
            steps->addWidget(title,i,1);
            steps->addWidget(hint,i,2);
        }
        steps->setColumnStretch(2,1);
        auto note=new QLabel("找不到好友时，请检查两台电脑的网络和防火墙设置。",guide);
        note->setObjectName("settingsHint");
        note->setWordWrap(true);
        steps->addWidget(note,3,0,1,3);
        form->addRow(guide);
        advanced=new QPushButton(this);
        advanced->setObjectName("legacyOptions");
        advanced->setCheckable(true);
        advanced->setAutoDefault(false);
        advanced->setCursor(Qt::PointingHandCursor);
        form->addRow(advanced);
        m_pAddress=new QLineEdit(m_objDraft.m_strAddress,this);
        m_pAddress->setObjectName("legacyAddress");
        m_pAddress->setPlaceholderText("https://主机:18765/pine");
        m_pPin=new QLineEdit(m_objDraft.m_strPin,this);
        m_pPin->setObjectName("legacyPin");
        m_pPin->setPlaceholderText("64 位 SHA-256 指纹，可留空");
        form->addRow("共享服务地址",m_pAddress);
        form->addRow("证书指纹",m_pPin);
        auto toggle=[this,form,guide](bool visible) {
            advanced->setText(visible?"−   收起原版服务参数  ·  仅保存参数":"+   展开原版服务参数  ·  仅保存参数");
            form->setRowVisible(guide,!visible);
            form->setRowVisible(m_pAddress,visible);
            form->setRowVisible(m_pPin,visible);
        };
        advanced->setChecked(!m_objDraft.m_strAddress.isEmpty()||!m_objDraft.m_strPin.isEmpty());
        connect(advanced,&QPushButton::toggled,this,toggle);
        toggle(advanced->isChecked());
    }

    void showPage(int index) {
        // 只为访问过的页面创建字体列表和键位录制器。切换时保留未保存的值。
        if (index==1&&!typography) {
            typography=new TypographyPane(colors,m_objDraft.faces,m_objDraft.sizes,this);
            typographyForm->addRow(typography);
        }
        if (index==3&&!shortcuts) {
            shortcuts=new ShortcutPane(m_objDraft.m_lstKeys,this);
            shortcuts->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
            shortcutForm->addRow(shortcuts);
            for (auto key:shortcuts->findChildren<QKeySequenceEdit*>()) {
                connect(key,&QKeySequenceEdit::keySequenceChanged,m_pError,&QLabel::clear);
            }
        }
        m_pPages->setCurrentIndex(index);
    }

    // 只读回已经创建的页面，未访问页面沿用打开设置时的草稿。
    void Commit()
    {
        m_objDraft.m_nTheme=themeButtons->checkedId();
        if (typography) {
            m_objDraft.sizes=typography->sizes();
            m_objDraft.faces=typography->fonts();
        }
        m_objDraft.m_nMargin=m_pMargin->value();
        m_objDraft.m_strAddress=m_pAddress->text().trimmed();
        m_objDraft.m_strPin=m_pPin->text().simplified().remove(' ').remove(':').toUpper();
        if (shortcuts) {
            m_objDraft.m_lstKeys=shortcuts->keys();
        }
        // 校验失败时切换到对应页面并定位到出错的输入框。
        int invalid=-1;
        const auto problem=shortcutProblem(m_objDraft.m_lstKeys,&invalid);
        if (!problem.isEmpty()) {
            showShortcuts();
            shortcuts->focusIssue(invalid);
            if (invalid<0) {
                m_pError->setText(problem);
            }
            return;
        }
        bool pinIssue=false;
        const auto issue=m_objDraft.Error(&pinIssue);
        if (!issue.isEmpty()) {
            findChild<QListWidget*>("settingsNav")->setCurrentRow(4);
            advanced->setChecked(true);
            auto field=pinIssue?m_pPin:m_pAddress;
            field->setFocus();
            field->selectAll();
            m_pError->setText(issue);
            return;
        }
        auto pending=m_objDraft;
        if (beforeSave) {
            beforeSave(pending);
        }
        if (!pending.Save()) {
            m_pError->setText("无法写入设置文件");
            return;
        }
        m_objDraft=pending;
        accept();
    }

    // 只在主窗口按下鼠标时收起，不拦截这次点击，也不影响设置里的下拉菜单。
    bool eventFilter(QObject *target,QEvent *event) override {
        if (event->type()==QEvent::MouseButtonPress||event->type()==QEvent::NonClientAreaMouseButtonPress) {
            auto widget=qobject_cast<QWidget*>(target);
            if (widget&&widget->window()==parentWidget()) {
                hide();
            }
        }
        return QDialog::eventFilter(target,event);
    }

    void showEvent(QShowEvent *event) override {
        QDialog::showEvent(event);
        qApp->installEventFilter(this);
    }

    void hideEvent(QHideEvent *event) override {
        qApp->removeEventFilter(this);
        QDialog::hideEvent(event);
    }

    // 无边框窗口只允许从标题区域开始拖动。
    void mousePressEvent(QMouseEvent *_pEvent) override
    {
        if (_pEvent->button()==Qt::LeftButton&&_pEvent->position().y()<=37&&windowHandle()!=nullptr)
        {
            if (windowHandle()->startSystemMove())
            {
                _pEvent->accept();
                return;
            }
        }
        QDialog::mousePressEvent(_pEvent);
    }

public:
    Preferences Result() const
    {
        return m_objDraft;
    }

    std::function<void(Preferences &)> beforeSave;

    OptionsDialog(const Preferences &_objPrefs,const Theme &_objTheme,QWidget *_pParent):QDialog(_pParent),colors(_objTheme),m_objDraft(_objPrefs)
    {
        setWindowTitle("PineNote 设置");
        setAttribute(Qt::WA_DontShowOnScreen,_pParent&&_pParent->testAttribute(Qt::WA_DontShowOnScreen));
        setWindowFlags(Qt::Dialog|Qt::FramelessWindowHint);
        new WindowOutline(this,12);
        const auto area=(_pParent?_pParent->screen():screen())->availableGeometry().size();
        resize(QSize(916,590).boundedTo(area-QSize(24,28)));
        auto *pBorder=new QVBoxLayout(this);
        pBorder->setContentsMargins(0,0,0,0);
        auto *pShell=new QFrame(this);
        pShell->setObjectName("settingsShell");
        pBorder->addWidget(pShell);
        auto *pBody=new QVBoxLayout(pShell);
        pBody->setContentsMargins(3,3,3,7);
        pBody->setSpacing(0);
        auto *pTitleBar=new QWidget(pShell);
        pTitleBar->setObjectName("titleBar");
        pTitleBar->setFixedHeight(38);
        auto *pBar=new QHBoxLayout(pTitleBar);
        pBar->setContentsMargins(10,0,3,0);
        auto *pTree=new QLabel(pTitleBar);
        pTree->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",_objTheme.m_clrAccent,_objTheme.m_clrMuted));
        pBar->addWidget(pTree);
        pBar->addWidget(new QLabel("PineNote  ·  设置",pTitleBar),1);
        auto *pClose=new QToolButton(pTitleBar);
        pClose->setText("×");
        pClose->setObjectName("settingsClose");
        pClose->setAccessibleName("关闭");
        pClose->setFixedSize(34,30);
        connect(pClose,&QToolButton::clicked,this,&QDialog::reject);
        pBar->addWidget(pClose);
        pBody->addWidget(pTitleBar);
        auto *pRoot=new QHBoxLayout();
        pBody->addLayout(pRoot,1);
        pRoot->setContentsMargins(0,0,0,0);
        auto *pList=new QListWidget(this);
        pList->setObjectName("settingsNav");
        pList->setFixedWidth(width()<835?144:172);
        pList->setIconSize(QSize(18,18));
        pList->setSpacing(3);
        const QStringList c_lstTitles={"主题与编辑","字体与排版","好友与账号","快捷键","局域网"};
        const auto c_lstMarks=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts);
        const QStringList c_lstIcons={c_lstMarks.value(5).trimmed(),"#########/#...#...#/#...#...#/....#..../....#..../....#..../....#..../...###.../.........",c_lstMarks.value(2).trimmed(),"#########/#.......#/#.#.#.#.#/#.......#/#.#.#.#.#/#.......#/#.#####.#/#########","...###.../...#.#.../...###.../....#..../.#######./.#.....#./###...###/#.#...#.#/###...###"};
        for (int n=0;n<c_lstTitles.size();++n)
        {
            auto *pItem=new QListWidgetItem(QIcon(new PixelIcon(c_lstIcons[n],_objTheme.m_clrInk,_objTheme.m_clrAccent)),c_lstTitles[n],pList);
            pItem->setSizeHint(QSize(116,38));
        }
        pRoot->addWidget(pList);
        auto *pRight=new QVBoxLayout();
        pRoot->addLayout(pRight,1);
        // 页面位置与左侧导航一一对应，字体和快捷键页先预留位置。
        m_pPages=new QStackedWidget(this);
        pRight->addWidget(m_pPages,1);
        auto *pEdit=Page(c_lstTitles[0]);
        themeButtons=new QButtonGroup(this);
        auto paletteRow=new QHBoxLayout;
        paletteRow->setSpacing(7);
        const auto palettes=ReadText(":/themes.txt").trimmed().split('\n');
        for (int i=0;i<_objTheme.m_lstNames.size();++i) {
            auto pick=new ThemeChoice(colors,_objTheme.m_lstNames[i],palettes.value(i),this);
            themeButtons->addButton(pick,i);
            pick->setChecked(_objPrefs.m_nTheme==i);
            paletteRow->addWidget(pick,1);
        }
        connect(themeButtons,&QButtonGroup::idClicked,this,[this,pList,pTree,c_lstIcons](int theme) {
            if (theme==m_objDraft.m_nTheme) {
                return;
            }
            m_objDraft.m_nTheme=theme;
            setUpdatesEnabled(false);
            colors.Apply(theme,this);
            pTree->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",colors.m_clrAccent,colors.m_clrMuted));
            for (int i=0;i<pList->count();++i) {
                pList->item(i)->setIcon(QIcon(new PixelIcon(c_lstIcons[i],colors.m_clrInk,colors.m_clrAccent)));
            }
            if (typography) {
                typography->refresh();
            }
            setUpdatesEnabled(true);
        });
        pEdit->addRow(paletteRow);
        auto marginRow=new QHBoxLayout;
        marginRow->setContentsMargins(1,6,1,6);
        auto marginText=new QVBoxLayout;
        marginText->setSpacing(3);
        auto marginTitle=new QLabel("正文左右边距",this);
        styleSettingTitle(marginTitle);
        marginText->addWidget(marginTitle);
        auto marginTip=new QLabel("两侧等宽，窄窗口自动缩小。",this);
        marginTip->setObjectName("settingsHint");
        marginTip->setWordWrap(true);
        marginText->addWidget(marginTip);
        marginRow->addLayout(marginText,1);
        m_pMargin=new SettingsNumber(this);
        m_pMargin->setObjectName("margin");
        m_pMargin->setAccessibleName("正文左右边距");
        m_pMargin->setRange(0,500);
        m_pMargin->setSingleStep(4);
        m_pMargin->setSuffix(" px");
        m_pMargin->setValue(_objPrefs.m_nMargin);
        marginRow->addWidget(stepControl(m_pMargin));
        pEdit->addRow(marginRow);
        addSwitch(pEdit,"大文件轻量模式","打开大文件时自动切换到源码，减少排版等待。",m_objDraft.m_bFast);
        addSwitch(pEdit,"保留 Markdown 标记","显示原始格式符，图片和表格也保留源码。",m_objDraft.m_bLiteral);
        addSwitch(pEdit,"长图仅复制到剪贴板","导出图片后可直接粘贴，跳过另存为窗口。",m_objDraft.m_bClipboard);
        typographyForm=Page(c_lstTitles[1]);
        auto *pFriends=Page(c_lstTitles[2]);
        addSwitch(pFriends,"自动登录",QString("在当前 %1 用户下记住登录状态 30 天。").arg(DesktopPlatform::defaults().accountScope),m_objDraft.m_bRemember);
        addSwitch(pFriends,"新消息提醒","在侧栏用红点标记好友申请和未读消息。",m_objDraft.m_bAlerts);
        auto discovery=addSwitch(pFriends,"自动发现局域网好友","登录后查找同网成员，对方可见你的昵称和短码。",m_objDraft.m_bPresence);
        shortcutForm=Page(c_lstTitles[3],false);
        networkPage(Page(c_lstTitles[4]),discovery);
        connect(pList,&QListWidget::currentRowChanged,this,&OptionsDialog::showPage);
        pList->setCurrentRow(0);
        auto *pFooter=new QHBoxLayout();
        pFooter->setContentsMargins(24,10,24,12);
        pFooter->setSpacing(10);
        m_pError=new QLabel(this);
        m_pError->setWordWrap(true);
        m_pError->setObjectName("settingsMessage");
        for (auto field:{m_pAddress,m_pPin}) {
            connect(field,&QLineEdit::textChanged,m_pError,&QLabel::clear);
        }
        connect(pList,&QListWidget::currentRowChanged,m_pError,&QLabel::clear);
        pFooter->addWidget(m_pError,1);
        auto *pCancel=new QPushButton("取消",this);
        pCancel->setAutoDefault(false);
        auto *pSave=new QPushButton("保存设置",this);
        pSave->setDefault(true);
        pSave->setObjectName("primary");
        connect(pCancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(pSave,&QPushButton::clicked,this,&OptionsDialog::Commit);
        pFooter->addWidget(pCancel);
        pFooter->addWidget(pSave);
        pRight->addLayout(pFooter);
    }

    void showShortcuts() {
        findChild<QListWidget*>("settingsNav")->setCurrentRow(3);
    }
};
#endif // _PINENOTE_PREFERENCES_H_
