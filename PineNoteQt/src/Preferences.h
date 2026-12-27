/**
 * Copyright (c) 2026 zaxen
 * @file Preferences.h
 * @brief 独立保存主题、编辑、快捷键和连接偏好
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 独立保存主题、编辑、快捷键和连接偏好
 */
#ifndef _PINENOTE_PREFERENCES_H_ // 防止重复包含
#define _PINENOTE_PREFERENCES_H_ ///< 头文件保护
#include "EditorShortcuts.h"
#include "TypographyPane.h"
#include "SettingsControls.h"

class Preferences ///< 原生版本独立配置
{ // 开始处理
public: ///< 各页面共享的业务选项
    int m_nTheme=2; ///< 默认雾蓝
    QList<int> sizes{25,21,18,16,15,14,13,14,115};
    EditorFonts faces;
    int m_nMargin=32; ///< 左右边距
    bool m_bFast=true; ///< 大文件轻量模式
    bool m_bLiteral=false; ///< 不折叠格式
    bool m_bClipboard=false; ///< 图片仅复制
    bool m_bRemember=true; ///< 启用自动登录
    bool m_bAlerts=true; ///< 红点提醒
    bool m_bPresence=true; ///< 显示在线状态
    QString m_strAddress; ///< 服务器地址
    QString m_strPin; ///< 证书指纹
    QString m_strFolder; ///< 上次打开的目录
    QStringList m_lstKeys=restoreShortcuts();

    /**
     * @brief 获取独立配置文件路径
     * @return 绝对路径
     * @note 获取独立配置文件路径
     */
    static QString Path()
    { // 开始处理
        return QDir(DataRoot()).filePath("preferences.json"); ///< 不读写旧版设置
    } // 结束当前作用域

    /**
     * @brief 校验用户设置
     * @return 空串表示有效
     * @note 校验用户设置
     */
    QString Error(bool *pinIssue=nullptr) const
    { // 开始处理
        if (pinIssue) {
            *pinIssue=false;
        }
        const auto problem=shortcutProblem(m_lstKeys);
        if (!problem.isEmpty()) {
            return problem;
        }
        if (!m_strAddress.isEmpty()) ///< 指定共享主机
        { // 开始处理
            const QUrl c_objUrl(m_strAddress,QUrl::StrictMode); ///< 严格解析
            if (!c_objUrl.isValid()||c_objUrl.host().isEmpty()||c_objUrl.scheme()!="https"||c_objUrl.path()!="/pine"||!c_objUrl.userInfo().isEmpty()||c_objUrl.hasQuery()||c_objUrl.hasFragment()) ///< 限定服务入口
            { // 开始处理
                return "请填写 https://主机:18765/pine 或留空。"; ///< 拒绝非法地址
            } // 结束当前作用域
        } // 结束当前作用域
        static const QRegularExpression s_rePin("^[A-F0-9]{64}$"); ///< 规范化指纹
        if (!m_strPin.isEmpty()&&!s_rePin.match(m_strPin).hasMatch()) ///< 检查长度和内容
        { // 开始处理
            if (pinIssue) {
                *pinIssue=true;
            }
            return "指纹应为 64 位十六进制。"; ///< 无效配置
        } // 结束当前作用域
        return {}; ///< 校验成功
    } // 结束当前作用域

    /**
     * @brief 从应用数据目录读取设置
     * @return 经过验证的配置
     * @note 从应用数据目录读取设置
     */
    static Preferences Load()
    { // 开始处理
        Preferences objResult; ///< 默认值
        const auto c_objJson=QJsonDocument::fromJson(ReadBytes(Path())).object(); ///< 解析配置
        objResult.m_nTheme=qBound(0,c_objJson["theme"].toInt(2),6); ///< 防止无效下标
        objResult.faces=EditorFonts::fromJson(c_objJson["fonts"].toObject());
        const auto sizesJson=c_objJson["typography"].toArray();
        for (int i=0;i<objResult.sizes.size() && i<sizesJson.size();++i) {
            objResult.sizes[i]=qBound(i==8?100:8,sizesJson.at(i).toInt(objResult.sizes[i]),i==8?220:64);
        }
        objResult.m_nMargin=qBound(0,c_objJson["margin"].toInt(32),500); ///< 旧版边界
        objResult.m_bFast=c_objJson["fast"].toBool(true); ///< 轻量源码
        objResult.m_bLiteral=c_objJson["literal"].toBool(false); ///< 语法标记
        objResult.m_bClipboard=c_objJson["clipboardImage"].toBool(false); ///< 仅复制
        objResult.m_bRemember=c_objJson["remember"].toBool(true); ///< 自动登录
        objResult.m_bAlerts=c_objJson["alerts"].toBool(true); ///< 红点
        objResult.m_bPresence=c_objJson["presence"].toBool(true); ///< 在线状态
        objResult.m_strFolder=c_objJson["folder"].toString(); ///< 本地目录
        objResult.m_strAddress=c_objJson["address"].toString(); ///< 服务地址
        objResult.m_strPin=c_objJson["pin"].toString(); ///< 验证指纹
        objResult.m_lstKeys=restoreShortcuts(c_objJson["keys"].toArray());
        if (!objResult.Error().isEmpty()) ///< 损坏配置
        { // 开始处理
            return Preferences(); ///< 回到安全默认值
        } // 结束当前作用域
        return objResult; ///< 配置可用
    } // 结束当前作用域

    /**
     * @brief 原子保存偏好设置
     * @return 成功返回真
     * @note 原子保存偏好设置
     */
    bool Save() const
    { // 开始处理
        if (!Error().isEmpty()||!QDir().mkpath(DataRoot())) ///< 先验证再写入
        { // 开始处理
            return false; ///< 配置或路径无效
        } // 结束当前作用域
        QJsonObject objData; ///< 不持久化口令
        objData["theme"]=m_nTheme; ///< 外观
        QJsonArray sizesJson;
        for (int size:sizes) {
            sizesJson.append(size);
        }
        objData["typography"]=sizesJson;
        objData["fonts"]=faces.toJson();
        objData["margin"]=m_nMargin; ///< 页边距
        objData["fast"]=m_bFast; ///< 轻量模式
        objData["literal"]=m_bLiteral; ///< 语法展开
        objData["clipboardImage"]=m_bClipboard; ///< 图片导出目标
        objData["remember"]=m_bRemember; ///< 自动登录
        objData["alerts"]=m_bAlerts; ///< 消息提醒
        objData["presence"]=m_bPresence; ///< 隐私
        objData["address"]=m_strAddress; ///< 服务器
        objData["pin"]=m_strPin; ///< 证书
        objData["folder"]=m_strFolder; ///< 目录
        objData["keys"]=QJsonArray::fromStringList(m_lstKeys); ///< 快捷键
        const auto c_bufData=QJsonDocument(objData).toJson(); ///< UTF-8 编码
        QSaveFile objFile(Path()); ///< 原子替换
        return objFile.open(QIODevice::WriteOnly)&&objFile.write(c_bufData)==c_bufData.size()&&objFile.commit(); ///< 检查完整写入
    } // 结束当前作用域
}; // 结束当前作用域

class OptionsDialog : public QDialog ///< 分页设置
{ // 开始处理
    Theme colors;
    QFormLayout *typographyForm=nullptr;
    QFormLayout *shortcutForm=nullptr;
    Preferences m_objDraft; ///< 保留取消语义
    ShortcutPane *shortcuts=nullptr;
    QButtonGroup *themeButtons=nullptr; ///< 主题选择
    TypographyPane *typography=nullptr;
    QSpinBox *m_pMargin=nullptr; ///< 页边距
    QPushButton *advanced=nullptr;
    QLineEdit *m_pAddress=nullptr; ///< 服务入口
    QLineEdit *m_pPin=nullptr; ///< 证书指纹
    QLabel *m_pError=nullptr; ///< 保存失败提示
    QStackedWidget *m_pPages=nullptr; ///< 同一时间只显示一页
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
            title->setObjectName("fieldLabel");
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

    /**
     * @brief 校验并提交设置
     * @return 无
     * @note 校验并提交设置
     */
    void Commit()
    { // 开始处理
        m_objDraft.m_nTheme=themeButtons->checkedId(); ///< 读取主题
        if (typography) {
            m_objDraft.sizes=typography->sizes();
            m_objDraft.faces=typography->fonts();
        }
        m_objDraft.m_nMargin=m_pMargin->value(); ///< 读取边距
        m_objDraft.m_strAddress=m_pAddress->text().trimmed(); ///< 地址去空格
        m_objDraft.m_strPin=m_pPin->text().simplified().remove(' ').remove(':').toUpper(); ///< 标准指纹
        if (shortcuts) {
            m_objDraft.m_lstKeys=shortcuts->keys();
        }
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
        if (!m_objDraft.Save()) {
            m_pError->setText("无法写入设置文件");
            return;
        }
        accept(); ///< 主窗口应用新设置
    } // 结束当前作用域

    /**
     * @brief 允许从主题标题栏拖动窗口
     * @param [IN,OUT] _pEvent 鼠标事件
     * @return 无
     * @note 允许从主题标题栏拖动窗口
     */
    void mousePressEvent(QMouseEvent *_pEvent) override
    { // 开始处理
        if (_pEvent->button()==Qt::LeftButton&&_pEvent->position().y()<=37&&windowHandle()!=nullptr) ///< 顶部拖动范围
        { // 开始处理
            if (windowHandle()->startSystemMove()) ///< 交给系统移动
            { // 开始处理
                _pEvent->accept(); ///< 已处理
                return; ///< 不传递给正文
            } // 结束当前作用域
        } // 结束当前作用域
        QDialog::mousePressEvent(_pEvent); ///< 其他点击
    } // 结束当前作用域

public: ///< 设置入口
    /**
     * @brief 读取保存结果
     * @return 已确认的设置
     * @note 读取保存结果
     */
    Preferences Result() const
    { // 开始处理
        return m_objDraft; ///< 值拷贝与窗口解耦
    } // 结束当前作用域

    /**
     * @brief 构建设置窗口
     * @param [IN] _objPrefs 当前设置
     * @param [IN] _objTheme 主题
     * @param [IN] _pParent 所属窗口
     * @return 无
     * @note 按需加载排版和快捷键面板
     */
    OptionsDialog(const Preferences &_objPrefs,const Theme &_objTheme,QWidget *_pParent):QDialog(_pParent),colors(_objTheme),m_objDraft(_objPrefs) ///< 局部副本
    { // 开始处理
        setWindowTitle("PineNote 设置");
        setAttribute(Qt::WA_DontShowOnScreen,_pParent&&_pParent->testAttribute(Qt::WA_DontShowOnScreen)); ///< 标题
        setWindowFlags(Qt::Dialog|Qt::FramelessWindowHint); ///< 关闭系统默认蓝色边框
        setAttribute(Qt::WA_TranslucentBackground); ///< 圆角外侧透明
        const auto area=(_pParent?_pParent->screen():screen())->availableGeometry().size();
        resize(QSize(916,590).boundedTo(area-QSize(24,28))); ///< 初始逻辑尺寸
        auto *pBorder=new QVBoxLayout(this); ///< 外层圆角容器
        pBorder->setContentsMargins(0,0,0,0); ///< 不保留系统边距
        auto *pShell=new QFrame(this); ///< 独立边框
        pShell->setObjectName("settingsShell"); ///< 样式限定
        pBorder->addWidget(pShell); ///< 填充窗体
        auto *pBody=new QVBoxLayout(pShell); ///< 上下分区
        pBody->setContentsMargins(3,3,3,7); ///< 防止内容覆盖圆角
        pBody->setSpacing(0); ///< 紧接内容
        auto *pTitleBar=new QWidget(pShell); ///< 可拖动的主题栏
        pTitleBar->setObjectName("titleBar"); ///< 与当前主题一致
        pTitleBar->setFixedHeight(38); ///< 与原版接近
        auto *pBar=new QHBoxLayout(pTitleBar); ///< 横向标题
        pBar->setContentsMargins(10,0,3,0); ///< 边缘间距
        auto *pTree=new QLabel(pTitleBar); ///< 原版松树标记
        pTree->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",_objTheme.m_clrAccent,_objTheme.m_clrMuted)); ///< 主题像素树
        pBar->addWidget(pTree); ///< 左侧图案
        pBar->addWidget(new QLabel("PineNote  ·  设置",pTitleBar),1); ///< 标题
        auto *pClose=new QToolButton(pTitleBar); ///< 右侧关闭按钮
        pClose->setText("×");
        pClose->setObjectName("settingsClose"); ///< 关闭标记
        pClose->setAccessibleName("关闭"); ///< 键盘提示
        pClose->setFixedSize(34,30); ///< 点击区域
        connect(pClose,&QToolButton::clicked,this,&QDialog::reject); ///< 与取消一致
        pBar->addWidget(pClose); ///< 放入标题栏
        pBody->addWidget(pTitleBar); ///< 顶行
        auto *pRoot=new QHBoxLayout(); ///< 两列
        pBody->addLayout(pRoot,1); ///< 内容区
        pRoot->setContentsMargins(0,0,0,0); ///< 左栏贴边
        auto *pList=new QListWidget(this); ///< 左侧菜单
        pList->setObjectName("settingsNav");
        pList->setFixedWidth(width()<835?144:172);
        pList->setIconSize(QSize(18,18));
        pList->setSpacing(3); ///< 标准宽度
        const QStringList c_lstTitles={"主题与编辑","字体与排版","好友与账号","快捷键","局域网"}; ///< 原版页面
        const auto c_lstMarks=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts); ///< 复用像素图标
        const QStringList c_lstIcons={c_lstMarks.value(5).trimmed(),"#########/#...#...#/#...#...#/....#..../....#..../....#..../....#..../...###.../.........",c_lstMarks.value(2).trimmed(),"#########/#.......#/#.#.#.#.#/#.......#/#.#.#.#.#/#.......#/#.#####.#/#########","...###.../...#.#.../...###.../....#..../.#######./.#.....#./###...###/#.#...#.#/###...###"}; ///< 设置页点阵
        for (int n=0;n<c_lstTitles.size();++n) ///< 主题菜单
        { // 开始处理
            auto *pItem=new QListWidgetItem(QIcon(new PixelIcon(c_lstIcons[n],_objTheme.m_clrInk,_objTheme.m_clrAccent)),c_lstTitles[n],pList); ///< 菜单托管
            pItem->setSizeHint(QSize(116,38)); ///< 统一高度
        } // 结束当前作用域
        pRoot->addWidget(pList); ///< 左侧
        auto *pRight=new QVBoxLayout(); ///< 内容区域
        pRoot->addLayout(pRight,1); ///< 主列伸展
        m_pPages=new QStackedWidget(this); ///< 切换时保留编辑状态
        pRight->addWidget(m_pPages,1); ///< 占据空余空间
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
        marginTitle->setObjectName("fieldLabel");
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
        connect(pList,&QListWidget::currentRowChanged,this,&OptionsDialog::showPage); ///< 无需重建页面
        pList->setCurrentRow(0); ///< 默认进入主题
        auto *pFooter=new QHBoxLayout(); ///< 操作栏
        pFooter->setContentsMargins(24,10,24,12);
        pFooter->setSpacing(10); ///< 底部间距
        m_pError=new QLabel(this); ///< 校验信息
        m_pError->setWordWrap(true);
        m_pError->setObjectName("settingsMessage");
        for (auto field:{m_pAddress,m_pPin}) {
            connect(field,&QLineEdit::textChanged,m_pError,&QLabel::clear);
        } ///< 长消息可折行
        connect(pList,&QListWidget::currentRowChanged,m_pError,&QLabel::clear);
        pFooter->addWidget(m_pError,1); ///< 留出按钮
        auto *pCancel=new QPushButton("取消",this);
        pCancel->setAutoDefault(false); ///< 放弃草稿
        auto *pSave=new QPushButton("保存设置",this); ///< 保存
        pSave->setDefault(true);
        pSave->setObjectName("primary"); ///< 主按钮
        connect(pCancel,&QPushButton::clicked,this,&QDialog::reject); ///< 取消
        connect(pSave,&QPushButton::clicked,this,&OptionsDialog::Commit); ///< 校验
        pFooter->addWidget(pCancel); ///< 左按钮
        pFooter->addWidget(pSave); ///< 右按钮
        pRight->addLayout(pFooter);
    }

    void showShortcuts() {
        findChild<QListWidget*>("settingsNav")->setCurrentRow(3);
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_PREFERENCES_H_
