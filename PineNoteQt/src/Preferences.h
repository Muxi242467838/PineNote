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
#include "Base.h" // 引入"Base.h"接口

class Preferences ///< 原生版本独立配置
{ // 开始处理
public: ///< 各页面共享的业务选项
    int m_nTheme=2; ///< 默认雾蓝
    QList<int> sizes{25,21,18,16,15,14,13,14,115};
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
    QStringList m_lstKeys={"Ctrl+S","Ctrl+Shift+S","Ctrl+O","Ctrl+N","Ctrl+B","Ctrl+I"}; ///< 快捷键默认值
    QStringList m_lstCommands={"保存","另存为","打开","新建","加粗","斜体"}; ///< 与旧版保持相同顺序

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
    QString Error() const
    { // 开始处理
        if (m_lstKeys.size()!=m_lstCommands.size()) ///< 快捷键数量
        { // 开始处理
            return "快捷键数量不正确"; ///< 防止越界
        } // 结束当前作用域
        QSet<QString> setKeys; ///< 禁止重复分配
        static const QRegularExpression s_reKey(R"(^Ctrl\+(Shift\+)?[BDEFGHIJKLMNOPQRSTUW]$)"); ///< 保留撤销复制粘贴
        for (const auto &strKey:m_lstKeys) ///< 统一校验
        { // 开始处理
            if (!s_reKey.match(strKey).hasMatch()||setKeys.contains(strKey)) ///< 配置冲突
            { // 开始处理
                return "快捷键不能重复或为空，请重新选择。"; ///< 提示用户
            } // 结束当前作用域
            setKeys.insert(strKey); ///< 保存已选快捷键
        } // 结束当前作用域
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
        if (c_objJson["keys"].isArray()) ///< 存在自定义配置
        { // 开始处理
            objResult.m_lstKeys=c_objJson["keys"].toVariant().toStringList(); ///< 转换键序
        } // 结束当前作用域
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
    QList<std::function<void()>> refreshSwitches;
    Preferences m_objDraft; ///< 保留取消语义
    QList<QComboBox*> m_lstEditors; ///< 快捷键选择控件
    QButtonGroup *themeButtons=nullptr; ///< 主题选择
    QList<QSpinBox*> sizeEditors;
    QSpinBox *m_pMargin=nullptr; ///< 页边距
    QLineEdit *m_pAddress=nullptr; ///< 服务入口
    QLineEdit *m_pPin=nullptr; ///< 证书指纹
    QLabel *m_pError=nullptr; ///< 保存失败提示
    QStackedWidget *m_pPages=nullptr; ///< 同一时间只显示一页
    /**
     * @brief 增加设置页面
     * @param [IN] _strTitle 页标题
     * @return 页面布局
     * @note 增加设置页面
     */
    QFormLayout *Page(const QString &_strTitle)
    { // 开始处理
        auto *pPage=new QWidget(m_pPages); ///< 页面由容器拥有
        auto *pForm=new QFormLayout(pPage); ///< 统一排版
        pForm->setContentsMargins(26,17,26,10); ///< 内容留白
        pForm->setVerticalSpacing(13); ///< 行距
        pForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); ///< 输入框随窗口伸缩
        auto *pTitle=new QLabel(_strTitle,pPage); ///< 页标题
        pTitle->setObjectName("heading"); ///< 强调色
        pForm->addRow(pTitle); ///< 首行
        m_pPages->addWidget(pPage); ///< 分页管理
        return pForm; ///< 返回布局
    } // 结束当前作用域

    /**
     * @brief 向页面增加复选项
     * @param [IN] _pForm 目标布局
     * @param [IN] _strText 复选框文字
     * @param [IN,OUT] _bValue 草稿选项
     * @return 无
     * @note 向页面增加复选项
     */
    void Check(QFormLayout *_pForm,const QString &_strText,bool &_bValue)
    { // 开始处理
        auto *pBox=new QPushButton(_strText,this);
        pBox->setCheckable(true);
        pBox->setAutoDefault(false);
        pBox->setObjectName("prefToggle");
        pBox->setIconSize(QSize(45,20));
        auto updateSwitch=[this,pBox](bool on) {
            QPixmap icon(90,40);
            icon.setDevicePixelRatio(2);
            icon.fill(Qt::transparent);
            QPainter painter(&icon);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(on?colors.m_clrAccent:colors.m_clrMuted);
            painter.drawRoundedRect(0,1,34,18,6,6);
            painter.setBrush(colors.m_clrPaper);
            painter.drawRoundedRect(on?18:3,4,13,12,3,3);
            painter.end();
            pBox->setIcon(QIcon(icon));
        };
        refreshSwitches.append([pBox,updateSwitch](){updateSwitch(pBox->isChecked());});
        updateSwitch(_bValue);
        pBox->setChecked(_bValue);
        connect(pBox,&QPushButton::toggled,this,updateSwitch); ///< 载入原值
        connect(pBox,&QPushButton::toggled,this,[&_bValue](bool _bOn) ///< 只修改对话框草稿
        { // 开始处理
            _bValue=_bOn; ///< 退出不保存时自动丢弃
        }); // 结束当前作用域
        _pForm->addRow(pBox); ///< 加入页面
    } // 结束当前作用域

    /**
     * @brief 校验并提交设置
     * @return 无
     * @note 校验并提交设置
     */
    void Commit()
    { // 开始处理
        m_objDraft.m_nTheme=themeButtons->checkedId(); ///< 读取主题
        for (int i=0;i<sizeEditors.size();++i) {
            m_objDraft.sizes[i]=sizeEditors[i]->value();
        }
        m_objDraft.m_nMargin=m_pMargin->value(); ///< 读取边距
        m_objDraft.m_strAddress=m_pAddress->text().trimmed(); ///< 地址去空格
        m_objDraft.m_strPin=m_pPin->text().simplified().remove(' ').remove(':').toUpper(); ///< 标准指纹
        for (int n=0;n<m_lstEditors.size();++n) ///< 收集快捷键
        { // 开始处理
            m_objDraft.m_lstKeys[n]=m_lstEditors[n]->currentText(); ///< 显示值即规范键名
        } // 结束当前作用域
        const auto c_strIssue=m_objDraft.Error(); ///< 核对冲突
        if (!c_strIssue.isEmpty()||!m_objDraft.Save()) ///< 无效时保持原窗口
        { // 开始处理
            m_pError->setText(c_strIssue.isEmpty()?"无法写入设置文件":c_strIssue); ///< 内联反馈
            return; ///< 等待更正
        } // 结束当前作用域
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
     * @brief 构建四页设置窗口
     * @param [IN] _objPrefs 当前设置
     * @param [IN] _objTheme 主题
     * @param [IN] _pParent 所属窗口
     * @return 无
     * @note 构建四页设置窗口
     */
    OptionsDialog(const Preferences &_objPrefs,const Theme &_objTheme,QWidget *_pParent):QDialog(_pParent),colors(_objTheme),m_objDraft(_objPrefs) ///< 局部副本
    { // 开始处理
        setWindowTitle("PineNote 设置"); ///< 标题
        setWindowFlags(Qt::Dialog|Qt::FramelessWindowHint); ///< 关闭系统默认蓝色边框
        setAttribute(Qt::WA_TranslucentBackground); ///< 圆角外侧透明
        resize(794,546); ///< 初始逻辑尺寸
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
        pTitleBar->setFixedHeight(34); ///< 与原版接近
        auto *pBar=new QHBoxLayout(pTitleBar); ///< 横向标题
        pBar->setContentsMargins(10,0,3,0); ///< 边缘间距
        auto *pTree=new QLabel(pTitleBar); ///< 原版松树标记
        pTree->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",_objTheme.m_clrAccent,_objTheme.m_clrMuted)); ///< 主题像素树
        pBar->addWidget(pTree); ///< 左侧图案
        pBar->addWidget(new QLabel("PineNote  ·  设置",pTitleBar),1); ///< 标题
        auto *pClose=new QToolButton(pTitleBar); ///< 右侧关闭按钮
        pClose->setText("×"); ///< 关闭标记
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
        pList->setFixedWidth(174);
        pList->setSpacing(3); ///< 标准宽度
        const QStringList c_lstTitles={"主题与编辑","字体与排版","好友与账号","快捷键","局域网"}; ///< 原版页面
        const auto c_lstMarks=ReadText(":/navigation.txt").split('\n',Qt::SkipEmptyParts); ///< 复用像素图标
        const QStringList c_lstIcons={c_lstMarks.value(5).trimmed(),"#########/#...#...#/#...#...#/....#..../....#..../....#..../....#..../...###.../.........",c_lstMarks.value(2).trimmed(),"#########/#.......#/#.#.#.#.#/#.......#/#.#.#.#.#/#.......#/#.#####.#/#########","...###.../...#.#.../...###.../....#..../.#######./.#.....#./###...###/#.#...#.#/###...###"}; ///< 设置页点阵
        for (int n=0;n<c_lstTitles.size();++n) ///< 主题菜单
        { // 开始处理
            auto *pItem=new QListWidgetItem(QIcon(Sprite(c_lstIcons[n],_objTheme.m_clrInk,_objTheme.m_clrMuted)),c_lstTitles[n],pList); ///< 菜单托管
            pItem->setSizeHint(QSize(130,34)); ///< 统一高度
        } // 结束当前作用域
        pRoot->addWidget(pList); ///< 左侧
        auto *pRight=new QVBoxLayout(); ///< 内容区域
        pRoot->addLayout(pRight,1); ///< 主列伸展
        m_pPages=new QStackedWidget(this); ///< 切换时保留编辑状态
        pRight->addWidget(m_pPages,1); ///< 占据空余空间
        auto stepControl=[this](QSpinBox *spin) {
            auto group=new QWidget(this);
            auto row=new QHBoxLayout(group);
            row->setContentsMargins(0,0,0,0);
            row->setSpacing(3);
            auto minus=new QToolButton(group);
            auto plus=new QToolButton(group);
            minus->setText("−");
            plus->setText("+");
            minus->setAccessibleName("减小"+spin->accessibleName());
            plus->setAccessibleName("增大"+spin->accessibleName());
            for (auto step:{minus,plus}) {
                step->setObjectName("stepper");
                step->setAutoRepeat(true);
                step->setFixedSize(30,32);
            }
            connect(minus,&QToolButton::clicked,spin,&QSpinBox::stepDown);
            connect(plus,&QToolButton::clicked,spin,&QSpinBox::stepUp);
            spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
            spin->setAlignment(Qt::AlignCenter);
            row->addWidget(minus);
            row->addWidget(spin,1);
            row->addWidget(plus);
            return group;
        };
        auto *pEdit=Page(c_lstTitles[0]); ///< 编辑选项
        themeButtons=new QButtonGroup(this);
        auto paletteRow=new QHBoxLayout;
        paletteRow->setSpacing(7);
        const auto palettes=ReadText(":/themes.txt").trimmed().split('\n');
        for (int i=0;i<_objTheme.m_lstNames.size();++i) {
            const auto parts=palettes.value(i).trimmed().split(' ',Qt::SkipEmptyParts);
            auto pick=new QToolButton(this);
            pick->setObjectName("themeChoice");
            pick->setText(_objTheme.m_lstNames[i]);
            pick->setCheckable(true);
            pick->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            pick->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            pick->setIconSize(QSize(48,32));
            QPixmap swatch(96,64);
            swatch.setDevicePixelRatio(2);
            swatch.fill(Qt::transparent);
            QPainter p(&swatch);
            p.setRenderHint(QPainter::Antialiasing);
            auto color=[&](int n){return QColor("#"+parts.value(n));};
            p.setBrush(color(0));
            p.setPen(QPen(color(3),0.7));
            p.drawRoundedRect(1,1,46,30,5,5);
            p.fillRect(5,5,9,22,color(1));
            p.fillRect(6,7,7,4,color(4));
            p.fillRect(18,7,18,4,color(4));
            p.fillRect(18,15,24,2,color(2));
            p.fillRect(18,21,19,2,color(3));
            p.end();
            pick->setIcon(QIcon(swatch));
            themeButtons->addButton(pick,i);
            pick->setChecked(_objPrefs.m_nTheme==i);
            paletteRow->addWidget(pick,1);
        }
        connect(themeButtons,&QButtonGroup::idClicked,this,[this,pList,pTree,c_lstIcons](int theme) {
            setUpdatesEnabled(false);
            colors.Apply(theme,this);
            pTree->setPixmap(Sprite("....#..../...###.../..#####../...###.../..#####../.#######./..#####../.#######./#########/....#..../....#....",colors.m_clrAccent,colors.m_clrMuted));
            for (int i=0;i<pList->count();++i) {
                pList->item(i)->setIcon(QIcon(Sprite(c_lstIcons[i],colors.m_clrInk,colors.m_clrMuted)));
            }
            for (auto &updateSwitch:refreshSwitches) {
                updateSwitch();
            }
            setUpdatesEnabled(true);
        });
        pEdit->addRow(paletteRow);
        m_pMargin=new QSpinBox(this); ///< 页边距
        m_pMargin->setObjectName("margin"); ///< 测试定位
        m_pMargin->setRange(0,500); ///< 合法范围
        m_pMargin->setSingleStep(4); ///< 步长
        m_pMargin->setSuffix(" px"); ///< 单位
        m_pMargin->setValue(_objPrefs.m_nMargin); ///< 载入数值
        pEdit->addRow("左右边距（每侧）",stepControl(m_pMargin)); ///< 与旧版一致
        pEdit->addRow(new QLabel("窗口过窄时自动缩小，保留正文可用宽度。",this)); ///< 说明
        Check(pEdit,"大文件自动使用轻量源码模式",m_objDraft.m_bFast); ///< 长文
        Check(pEdit,"保留格式符，不折叠图片和表格",m_objDraft.m_bLiteral); ///< 展开
        Check(pEdit,"导出图片时仅复制到剪贴板，不弹出保存窗口",m_objDraft.m_bClipboard); ///< 预存导出偏好
        auto typography=Page(c_lstTitles[1]);
        auto sizesGrid=new QGridLayout;
        sizesGrid->setHorizontalSpacing(14);
        sizesGrid->setVerticalSpacing(9);
        const QStringList labels={"一级标题","二级标题","三级标题","四级标题","五级标题","六级标题","代码块","正文","行距"};
        auto sample=new QLabel(this);
        sample->setObjectName("typePreview");
        sample->setFixedHeight(123);
        sample->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        sample->setTextFormat(Qt::RichText);
        sample->setAlignment(Qt::AlignVCenter|Qt::AlignLeft);
        auto showSample=[this,sample,labels](int i){
            const auto titleSize=sizeEditors[i<6?i:0]->value();
            const auto bodySize=sizeEditors[7]->value();
            const auto codeSize=sizeEditors[6]->value();
            const auto leading=sizeEditors[8]->value();
            const double total=(titleSize+bodySize+codeSize)*1.8*leading/100.0;
            const auto scale=qMin(1.0,96.0/total);
            const auto px=[scale](int pt){return qMax(8,qRound(pt*1.33*scale));};
            const auto heading=labels[i]+"预览";
            sample->setText(QString("<div style='line-height:%1%'><b style='font-size:%2px'>松林里的笔记</b>"
                "<span style='font-size:11px'>&nbsp;&nbsp;&nbsp;%3</span><br>"
                "<span style='font-size:%4px'>记录今天的灵感，把想法写成文字。</span><br>"
                "<span style='font-family:Consolas;font-size:%5px'>int count = 42;</span></div>")
                .arg(leading).arg(px(titleSize)).arg(heading).arg(px(bodySize)).arg(px(codeSize)));
            sample->setAccessibleName(labels[i]+"预览");
        };
        for (int i=0;i<labels.size();++i) {
            auto editor=new QSpinBox(this);
            editor->setObjectName("typeSize"+QString::number(i));
            editor->setRange(i==8?100:8,i==8?220:64);
            editor->setSingleStep(i==8?5:1);
            editor->setSuffix(i==8?" %":" pt");
            editor->setValue(_objPrefs.sizes[i]);
            editor->setAccessibleName(labels[i]);
            sizeEditors.append(editor);
            const int column=3*(i%2);
            sizesGrid->addWidget(new QLabel(labels[i],this),i/2,column);
            sizesGrid->addWidget(stepControl(editor),i/2,column+1);
            connect(editor,&QSpinBox::valueChanged,this,[showSample,i](){showSample(i);});
        }
        sizesGrid->setColumnMinimumWidth(2,20);
        sizesGrid->setColumnStretch(1,1);
        sizesGrid->setColumnStretch(4,1);
        auto defaults=new QPushButton("恢复默认排版",this);
        connect(defaults,&QPushButton::clicked,this,[this,showSample](){
            const Preferences defaults;
            for (int i=0;i<sizeEditors.size();++i) {
                sizeEditors[i]->setValue(defaults.sizes[i]);
            }
            showSample(0);
        });
        sizesGrid->addWidget(defaults,4,3,1,2);
        typography->addRow(sizesGrid);
        typography->addRow(sample);
        showSample(0);
        auto *pFriends=Page(c_lstTitles[2]); ///< 账号偏好
        Check(pFriends,"在此 Windows 用户下自动登录（30 天）",m_objDraft.m_bRemember); ///< 记住会话
        Check(pFriends,"在导航栏显示申请和消息红点",m_objDraft.m_bAlerts); ///< 导航提醒
        Check(pFriends,"登录时自动发现局域网好友",m_objDraft.m_bPresence); ///< 隐私
        pFriends->addRow(new QLabel("开启自动发现后，同网成员可见你的昵称和身份短码。",this)); ///< 明确本阶段边界
        auto *pKeys=Page(c_lstTitles[3]); ///< 按键配置
        auto *pGrid=new QGridLayout(); ///< 每行两组
        const QString c_strLetters="BDEFGHIJKLMNOPQRSTUW"; ///< 排除系统常用组合
        for (int n=0;n<m_objDraft.m_lstKeys.size();++n) ///< 六个动作
        { // 开始处理
            auto *pKey=new QComboBox(this); ///< 只允许白名单
            for (const QString &strPrefix:QStringList{"Ctrl+","Ctrl+Shift+"}) ///< 两类组合
            { // 开始处理
                for (const QChar chKey:c_strLetters) ///< 候选键
                { // 开始处理
                    pKey->addItem(strPrefix+chKey); ///< 完整键名
                } // 结束当前作用域
            } // 结束当前作用域
            pKey->setObjectName("shortcut"+QString::number(n)); ///< 按命令索引定位
            pKey->setCurrentText(m_objDraft.m_lstKeys[n]); ///< 原值
            m_lstEditors.append(pKey); ///< 后续校验
            pGrid->addWidget(new QLabel(m_objDraft.m_lstCommands[n],this),n/2,(n%2)*2); ///< 命令名
            pGrid->addWidget(pKey,n/2,(n%2)*2+1); ///< 选择器
        } // 结束当前作用域
        pKeys->addRow(pGrid); ///< 加入快捷键页面
        auto *pReset=new QPushButton("恢复默认快捷键",this); ///< 仅恢复键位
        connect(pReset,&QPushButton::clicked,this,[this]() ///< 保留其它设置
        { // 开始处理
            const Preferences c_objDefault; ///< 默认配置
            for (int n=0;n<m_lstEditors.size();++n) ///< 重置键名
            { // 开始处理
                m_lstEditors[n]->setCurrentText(c_objDefault.m_lstKeys[n]); ///< 更新选择
            } // 结束当前作用域
        }); // 结束当前作用域
        pKeys->addRow(pReset); ///< 快捷操作
        auto *pNetwork=Page(c_lstTitles[4]);
        auto networkNote=new QLabel("两端登录新版后，点击好友页的「局域网 / 加好友」即可查看同网成员，无需填写 IP。若没有发现对方，请确认双方启用了自动发现，并允许 PineNote 通过专用网络防火墙。",this);
        networkNote->setObjectName("presence");
        networkNote->setWordWrap(true);
        pNetwork->addRow(networkNote); ///< 共享地址
        m_pAddress=new QLineEdit(_objPrefs.m_strAddress,this); ///< 主机地址
        m_pAddress->setPlaceholderText("https://主机:18765/pine"); ///< 示例
        m_pPin=new QLineEdit(_objPrefs.m_strPin,this); ///< 证书指纹
        auto advanced=new QCheckBox("显示原版共享服务设置（仅保存参数）",this);
        pNetwork->addRow(advanced);
        pNetwork->addRow("共享服务地址",m_pAddress); ///< 地址项
        pNetwork->addRow("证书指纹（SHA-256）",m_pPin); ///< 指纹项
        auto toggleServer=[this,pNetwork](bool visible) {
            pNetwork->setRowVisible(m_pAddress,visible);
            pNetwork->setRowVisible(m_pPin,visible);
        };
        connect(advanced,&QCheckBox::toggled,this,toggleServer);
        advanced->setChecked(!_objPrefs.m_strAddress.isEmpty());
        toggleServer(advanced->isChecked());
        connect(pList,&QListWidget::currentRowChanged,m_pPages,&QStackedWidget::setCurrentIndex); ///< 无需重建页面
        pList->setCurrentRow(0); ///< 默认进入主题
        auto *pFooter=new QHBoxLayout(); ///< 操作栏
        pFooter->setContentsMargins(24,6,24,15);
        pFooter->setSpacing(10); ///< 底部间距
        m_pError=new QLabel(this); ///< 校验信息
        m_pError->setWordWrap(true); ///< 长消息可折行
        pFooter->addWidget(m_pError,1); ///< 留出按钮
        auto *pCancel=new QPushButton("取消",this); ///< 放弃草稿
        auto *pSave=new QPushButton("保存设置",this); ///< 保存
        pSave->setDefault(true);
        pSave->setObjectName("primary"); ///< 主按钮
        connect(pCancel,&QPushButton::clicked,this,&QDialog::reject); ///< 取消
        connect(pSave,&QPushButton::clicked,this,&OptionsDialog::Commit); ///< 校验
        pFooter->addWidget(pCancel); ///< 左按钮
        pFooter->addWidget(pSave); ///< 右按钮
        pRight->addLayout(pFooter); ///< 加入主列
    } // 结束当前作用域
}; // 结束当前作用域
#endif // _PINENOTE_PREFERENCES_H_
