/**
 * Copyright (c) 2026 zaxen
 * @file Editor.h
 * @brief 静态插件、导航、设置与混排编辑回归
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 静态插件、导航、设置与混排编辑回归
 */
#ifndef _PINENOTE_EDITOR_H_ // 防止重复包含
#define _PINENOTE_EDITOR_H_ ///< 头文件保护
#include <QtCore/private/qzipreader_p.h>
inline void DrainEvents(int);
#include "EditingChecks.h"
#include "SessionChecks.h"
#include "TypographyChecks.h"
#include "UiTiming.h"
#include "PaintChecks.h"
#include "CompositionChecks.h"
#include "LiveSettings.h"
#include "SourceChecks.h"

inline int checkExports(Paper &source) {
    auto &theme=source.m_pSyntax->m_objTheme;
    // 第一行也要直接按最终样式渲染，与强制重新高亮后的画面逐像素比较。
    Paper flat(theme,nullptr);
    flat.setReadOnly(true);
    flat.setFocusPolicy(Qt::NoFocus);
    flat.setCursorWidth(0);
    flat.setAttribute(Qt::WA_DontShowOnScreen);
    flat.resize(800,550);
    flat.show();
    const QStringList samples{"~~~cpp\nint x = 2;\n~~~\n\n# 正文\n- [ ] 记录\n","# 风经过松林\n\n**准备**",
                              "- [x] 完成\n- [ ] 整理","| 位置 | 景色 |\n| --- | --- |\n| 山谷 | 晨雾 |"};
    for (const auto &text:samples) {
        flat.loadNote(text,false,false);
        auto rendered=flat.viewport()->grab().toImage();
        if (flat.m_pSyntax->m_nCaret!=-1||rendered.isNull()) {
            return 326;
        }
        flat.m_pSyntax->rehighlight();
        if (flat.viewport()->grab().toImage()!=rendered) {
            return 327;
        }
    }
    const auto initial=source.toPlainText();
    const auto cursor=source.textCursor();
    const auto changed=source.document()->isModified();
    const auto undo=source.document()->availableUndoSteps();
    NoteExport note(theme,source);
    QString error;
    if (!note.write("review-long.png",error)||!note.write("review-long.jpg",error)) {
        return 121;
    }
    if (source.toPlainText()!=initial||source.textCursor().position()!=cursor.position()||
        source.textCursor().anchor()!=cursor.anchor()||source.document()->isModified()!=changed||
        source.document()->availableUndoSteps()!=undo) {
        return 122;
    }
    QImage saved("review-long.png");
    if (saved.isNull()||saved.width()!=880||saved.height()!=note.imageHeight()||QImage("review-long.jpg").size()!=saved.size()) {
        return 123;
    }
    Paper sample(theme,nullptr);
    sample.m_pSyntax->m_strRoot=QDir::currentPath();
    auto title=QString("# 读书笔记 & 进度\n\n**原生排版** 和 *斜体*。\n\n");
    auto content=QString("## 第一节\n| 编号 | 内容 |\n| --- | --- |\n| 1 | 你好 |\n\n~~~cpp\nint n = 1 < 2;\n~~~\n\n- [x] 完成\n");
    sample.loadNote(title+content+"![预览](review-long.png)\n"+content.repeated(8)+"结尾标记",false,false);
    NoteExport mixed(theme,sample);
    if (!mixed.write("export-check.docx",error)||!mixed.write("export-check.pdf",error)) {
        return 124;
    }
    QZipReader zip("export-check.docx");
    const auto xml=zip.fileData("word/document.xml");
    if (!xml.contains("<w:tbl>")||!xml.contains("Heading1")||!xml.contains("int n = 1 &lt; 2;")||
        !xml.contains("结尾标记")||zip.fileData("word/media/figure1.png").isEmpty()) {
        return 125;
    }
    for (const auto &part:zip.fileInfoList()) {
        if (part.filePath.endsWith(".xml")||part.filePath.endsWith(".rels")) {
            QXmlStreamReader reader(zip.fileData(part.filePath));
            while (!reader.atEnd()) {
                reader.readNext();
            }
            if (reader.hasError()) {
                return 126;
            }
        }
    }
    if (!mixed.write("review-multipage.png",error)) {
        return 127;
    }
    sample.loadNote(QString(1400,'\n'),false,false);
    NoteExport tooTall(theme,sample);
    if (!tooTall.picture(error).isNull()||!error.contains("16,000")) {
        return 128;
    }
    return 0;
}

/**
 * @brief 验证隔离账号和双向消息
 * @return 零表示通过
 * @note 验证隔离账号和双向消息
 */
inline int CheckLocalUsers()
{ // 开始处理
    LocalUsers objOne; ///< 首位用户
    LocalUsers objTwo; ///< 第二位用户
    const QString c_strPassword=QUuid::createUuid().toString(); ///< 随机临时口令
    if (!objOne.Authenticate("test_one",c_strPassword,"甲",true)||!objTwo.Authenticate("test_two",c_strPassword,"乙",true)) ///< 独立账号库
    { // 开始处理
        return 81; ///< 注册失败
    } // 结束当前作用域
    LoginTicket savedLogin(objOne);
    LocalUsers returning;
    LoginTicket resumed(returning);
    if (!savedLogin.remember()||!resumed.restore()||returning.m_iUser!=objOne.m_iUser||
        !resumed.forget()||resumed.restore()) {
        return 129;
    }
    if (auto result=checkSessionChanges(objOne,objTwo)) {
        return result;
    }
    const auto c_iOne=objOne.m_iUser; ///< 第一位
    const auto c_iTwo=objTwo.m_iUser; ///< 第二位
    if (objOne.Change(c_iOne,"申请")||!objOne.Change(c_iTwo,"申请")||objTwo.Change(c_iOne,"申请")) ///< 重复和自加保护
    { // 开始处理
        return 82; ///< 关系检查失败
    } // 结束当前作用域
    if (objOne.Change(c_iTwo,"同意")||objOne.Change(c_iTwo,"发送","禁止")||!objTwo.Change(c_iOne,"同意")) ///< 仅接收方同意
    { // 开始处理
        return 83; ///< 授权错误
    } // 结束当前作用域
    if (!objOne.Change(c_iTwo,"发送","你好")||!objTwo.Change(c_iOne,"发送","收到")) ///< 双向消息
    { // 开始处理
        return 84; ///< 发送失败
    } // 结束当前作用域
    if (objOne.Authenticate("test_one","wrong-pass","",false)||objOne.m_iUser!=0||!objOne.Authenticate("test_one",c_strPassword,"",false)||objOne.m_iUser!=c_iOne) ///< 登录验证
    { // 开始处理
        return 85; ///< 账号未正确恢复
    } // 结束当前作用域
    auto objRows=objOne.Run("SELECT body FROM chat WHERE sender=? AND target=?",{c_iTwo,c_iOne}); ///< 检查落库
    if (!objRows.next()||objRows.value(0).toString()!="收到") ///< 中文内容
    { // 开始处理
        return 86; ///< 会话异常
    } // 结束当前作用域
    auto objAwards=objTwo.Run("SELECT flags FROM social_awards WHERE uid=?",{c_iOne}); ///< 检查联动
    if (!objAwards.next()||objAwards.value(0).toInt()!=3) ///< 首次好友和聊天
    { // 开始处理
        return 87; ///< 触发器失败
    } // 结束当前作用域
    if (Writing::level(999)!=1||Writing::level(1000)!=2||Writing::level(998000)!=999||
        Writing::level(9998000)!=9999||Writing::level(18000000)!=9999||
        Writing::detail(11,9997999)!="未知"||Writing::earned(11,9997999,0)||
        !Writing::earned(11,9998000,0)||Writing::progress(9998000)!=1000||
        Writing::textWidth("Lv.9999",2)+Writing::textWidth("999/1000",2)>160) {
        return 111;
    }
    objRows.finish();
    objAwards.finish();
    if (objOne.Run("INSERT INTO typing_runs VALUES(?,'fixture',998000)",{c_iOne}).numRowsAffected()!=1) {
        return 116;
    }
    const auto c_bufRoot=qgetenv("PINE_QT_DATA"); ///< 保存隔离目录
    const auto c_strOld=QDir(DataRoot()).filePath("accounts-qt.sqlite"); ///< 仅以测试数据模拟原版
    LocalUsers objLeft; ///< 第一台设备
    LocalUsers objRight; ///< 第二台设备
    qputenv("PINE_QT_DATA",c_bufRoot+"/left"); ///< 隔离甲
    const bool c_bLeft=objLeft.Legacy("test_one",c_strPassword,c_strOld); ///< 验证旧凭证
    qputenv("PINE_QT_DATA",c_bufRoot+"/right"); ///< 隔离乙
    const bool c_bRight=objRight.Legacy("test_two",c_strPassword,c_strOld); ///< 第二个原版账号
    qputenv("PINE_QT_DATA",c_bufRoot); ///< 恢复环境
    Nearby objA(objLeft); ///< 甲会话
    Nearby objB(objRight); ///< 乙会话
    if (!c_bLeft||!c_bRight||objLeft.m_iUser!=objRight.m_iUser||!objA.Start()||!objB.Start()) ///< 不同设备本机编号一致
    { // 开始处理
        return 90; ///< 身份初始化失败
    } // 结束当前作用域
    objA.Deliver(objB); ///< 发现甲
    objB.Deliver(objA); ///< 发现乙
    QListWidget people;
    const auto peerCode=QString::fromLatin1(objB.m_bufPublic.toHex().left(10));
    if (objA.List(&people,peerCode)!=1||people.count()!=1||people.item(0)->data(Qt::UserRole+3).toByteArray()!=objB.m_bufPublic) {
        return 165;
    }
    objA.publishLevelsForTest();
    if (!objA.m_lstPackets.isEmpty()) {
        return 112;
    }
    if (!objA.Invite(objB.m_bufPublic)||objA.Invite(objB.m_bufPublic)) ///< 发出并阻止重复申请
    { // 开始处理
        return 91; ///< 申请状态无效
    } // 结束当前作用域
    objA.Deliver(objB); ///< 传递密文
    auto objRequest=objRight.Run("SELECT sender FROM links WHERE target=? AND accepted=0",{objRight.m_iUser}); ///< 确认收件人
    if (!objRequest.next()) ///< 申请未到
    { // 开始处理
        return 92; ///< 接收失败
    } // 结束当前作用域
    const auto c_iSender=objRequest.value(0).toLongLong(); ///< 对端身份
    objRequest.finish(); ///< 释放查询
    if (!objB.Change(c_iSender,"同意")) ///< 确认关系
    { // 开始处理
        return 93; ///< 确认失败
    } // 结束当前作用域
    objB.Deliver(objA); ///< 接收同意
    auto objFriend=objLeft.Run("SELECT target FROM links WHERE accepted=1 AND sender=?",{objLeft.m_iUser}); ///< 另一端也应生效
    if (!objFriend.next()) ///< 缺少关系
    { // 开始处理
        return 94; ///< 同步失败
    } // 结束当前作用域
    people.clear();
    if (objA.List(&people,{})!=1||people.count()!=0) {
        return 166;
    }
    objA.publishLevelsForTest();
    if (objA.m_lstPackets.isEmpty()) {
        return 117;
    }
    objA.Deliver(objB);
    auto peerLevel=objRight.Run("SELECT level FROM peer_levels WHERE peer=?",{c_iSender});
    if (!peerLevel.next()||peerLevel.value(0).toInt()!=999) {
        return 113;
    }
    const auto c_iTarget=objFriend.value(0).toLongLong(); ///< 远端身份
    objFriend.finish(); ///< 释放查询
    if (!objA.Change(c_iTarget,"发送","你好，局域网")||objA.m_lstPackets.isEmpty()) ///< 聊天加密
    { // 开始处理
        return 95; ///< 发信失败
    } // 结束当前作用域
    const auto c_bufPacket=objA.m_lstPackets.last(); ///< 原始密文
    objA.m_lstPackets.append(c_bufPacket); ///< 模拟重传
    objA.Deliver(objB); ///< 投递两次
    objB.Deliver(objA); ///< 确认投递
    auto objChat=objRight.Run("SELECT count(*) FROM chat WHERE body='你好，局域网'",{}); ///< 中文消息去重
    if (!objChat.next()||objChat.value(0).toInt()!=1||objLeft.Run("SELECT 1 FROM lan_events WHERE status='msg'",{}).next()) ///< 确认重试已结束
    { // 开始处理
        return 96; ///< 投递异常
    } // 结束当前作用域
    objFriend.finish();
    objChat.finish();
    peerLevel.finish();
    if (!objA.Change(c_iTarget,"删除")||objA.Change(c_iTarget,"发送","不允许")||objA.m_lstPackets.isEmpty()) {
        return 160;
    }
    const auto removal=objA.m_lstPackets.takeLast();
    objA.retryForTest();
    objA.Deliver(objB);
    objB.Deliver(objA);
    if (objB.Change(c_iSender,"发送","关系已解除")||objLeft.Run("SELECT 1 FROM lan_events WHERE status='remove'",{}).next()) {
        return 161;
    }
    if (!objB.Invite(objA.m_bufPublic)) {
        return 162;
    }
    objB.Deliver(objA);
    if (!objA.Change(c_iTarget,"同意")) {
        return 163;
    }
    objA.Deliver(objB);
    objA.m_lstPackets.append(removal);
    objA.Deliver(objB);
    if (!objB.Change(c_iSender,"发送","新关系仍有效")) {
        return 164;
    }
    objB.Deliver(objA);
    objA.Deliver(objB);
    if (!objRight.Run("CREATE TRIGGER fail_delivery BEFORE INSERT ON chat BEGIN SELECT RAISE(ABORT,'test'); END",{}).isActive()||
        !objA.Change(c_iTarget,"发送","稍后再试")) {
        return 167;
    }
    objA.Deliver(objB);
    objB.Deliver(objA);
    if (!objLeft.Run("SELECT 1 FROM lan_events WHERE status='msg'",{}).next()||
        !objRight.Run("DROP TRIGGER fail_delivery",{}).isActive()) {
        return 168;
    }
    objA.retryForTest();
    objA.Deliver(objB);
    objB.Deliver(objA);
    if (objLeft.Run("SELECT 1 FROM lan_events WHERE status='msg'",{}).next()||
        !objRight.Run("SELECT 1 FROM chat WHERE body='稍后再试'",{}).next()||!objB.Change(c_iSender,"删除")) {
        return 169;
    }
    objB.Deliver(objA);
    objA.Deliver(objB);
    if (!objA.Invite(objB.m_bufPublic)||!objB.Invite(objA.m_bufPublic)) {
        return 170;
    }
    objA.Deliver(objB);
    objB.Deliver(objA);
    objA.Deliver(objB);
    if (!objLeft.Run("SELECT 1 FROM links WHERE accepted=1",{}).next()||
        !objRight.Run("SELECT 1 FROM links WHERE accepted=1",{}).next()) {
        return 171;
    }
    if (objLeft.saveProfile("  ","x")||objLeft.saveProfile("甲",QString(101,'a'))||
        !objLeft.saveProfile("  青松 ","愿你有光")||objLeft.m_strNick!="青松") {
        return 140;
    }
    if (!objLeft.Legacy("test_one",c_strPassword,c_strOld)||objLeft.m_strNick!="青松") {
        return 114;
    }
    auto restored=objLeft.Run("SELECT sum(typed) FROM typing_runs WHERE uid=?",{objLeft.m_iUser});
    if (!restored.next()||restored.value(0).toLongLong()!=998000) {
        return 115;
    }
    return 0; ///< 本地业务通过
} // 结束当前作用域

/**
 * @brief 验证六种格式与混合标记
 * @return 零表示通过
 * @note 验证六种格式与混合标记
 */
inline int CheckFormats()
{ // 开始处理
    QTextEdit objEdit; ///< 临时编辑器
    const QString c_strFence="\n~~~\n"; ///< 测试多行标记
    for (const auto &strMark:QStringList{"**","*",QString(QChar(96)),"## ","> ",c_strFence}) ///< 全部动作
    { // 开始处理
        const QString c_strTail=strMark.endsWith(' ')?QString():strMark; ///< 行前缀无后缀
        for (const auto &strInput:QStringList{"","原文","甲\n乙"}) ///< 插入点和多段
        { // 开始处理
            objEdit.setPlainText(strInput); ///< 重置
            objEdit.selectAll(); ///< 整段
            ToggleFormat(objEdit,strMark,c_strTail); ///< 打开
            const QString c_strOn=objEdit.toPlainText(); ///< 已应用格式
            ToggleFormat(objEdit,strMark,c_strTail); ///< 关闭
            if (objEdit.toPlainText()!=strInput||c_strOn==strInput) ///< 比较正文
            { // 开始处理
                return 72; ///< 开关失效
            } // 结束当前作用域
            objEdit.undo(); ///< 恢复开启
            if (objEdit.toPlainText()!=c_strOn) ///< 只能撤销一步
            { // 开始处理
                return 73; ///< 分组错误
            } // 结束当前作用域
        } // 结束当前作用域
    } // 结束当前作用域
    for (const QString &marker:QStringList{"***","___","__","**",QString(2,QChar(96))}) {
        objEdit.setPlainText(marker+"正文"+marker);
        auto caret=objEdit.textCursor();
        caret.setPosition(marker.size()+1);
        objEdit.setTextCursor(caret);
        const QString target=marker.startsWith(QChar(96))?QString(QChar(96)):QString("**");
        ToggleFormat(objEdit,target,target);
        const QString keep=marker.size()==3?marker.left(1):QString();
        if (objEdit.toPlainText()!=keep+"正文"+keep||objEdit.textCursor().position()!=keep.size()+1) {
            return 150;
        }
        objEdit.undo();
        if (objEdit.toPlainText()!=marker+"正文"+marker) {
            return 151;
        }
    }
    if (inlineAt("my_test_case",4,4).hasMatch()) {
        return 152;
    }
    objEdit.setPlainText("  ### 标题");
    objEdit.selectAll();
    ToggleFormat(objEdit,"### ","");
    if (objEdit.toPlainText()!="  标题") {
        return 157;
    }
    objEdit.setPlainText("# 原标题");
    objEdit.selectAll();
    ToggleFormat(objEdit,"### ","");
    if (objEdit.toPlainText()!="### 原标题") {
        return 108;
    }
    objEdit.setPlainText("**测试**"); ///< 粗体文本
    auto objCursor=objEdit.textCursor(); ///< 定位
    objCursor.setPosition(3); ///< 词中
    objEdit.setTextCursor(objCursor); ///< 无选区
    ToggleFormat(objEdit,"**","**"); ///< 解除
    if (objEdit.toPlainText()!="测试"||objEdit.textCursor().position()!=1) ///< 光标稳定
    { // 开始处理
        return 74; ///< 词中删除失败
    } // 结束当前作用域
    return 0; ///< 格式正常
} // 结束当前作用域


/**
 * @brief 在隔离的事件循环等待界面提交
 * @param [IN] _nMs 最长等待时间
 * @return 无
 * @note 在隔离的事件循环等待界面提交
 */
inline void DrainEvents(int _nMs)
{ // 开始处理
    QEventLoop objLoop; ///< 仅测试使用
    QTimer::singleShot(_nMs,&objLoop,&QEventLoop::quit); ///< 限制等待时间
    objLoop.exec(); ///< 允许后台扫描结果进入主线程
} // 结束当前作用域

/**
 * @brief 验证代码标签与设置保存
 * @param [IN,OUT] _objWindow 测试窗口
 * @param [IN] _pPaper 已打开文档
 * @return 零表示通过
 * @note 验证代码标签与设置保存
 */
inline bool awaitNote(Window &window) {
    QElapsedTimer timer;
    timer.start();
    while (window.isOpening()&&timer.elapsed()<8000) {
        DrainEvents(2);
    }
    return !window.isOpening();
}

inline int CheckDetails(Window &_objWindow,Paper *_pPaper)
{ // 开始处理
    if (!_pPaper||!_pPaper->m_pSyntax) ///< 校验编辑器
    { // 开始处理
        return 61; ///< 编辑器未准备好
    } // 结束当前作用域
    DrainEvents(200); ///< 等待布局
    const auto c_strBefore=_pPaper->toPlainText(); ///< 保留原文
    for (int nKey:{Qt::Key_Escape,Qt::Key_Return}) ///< 取消和提交
    { // 开始处理
        QTextCursor objHeader(_pPaper->document()->findBlockByNumber(1)); ///< 围栏首行
        _pPaper->setTextCursor(objHeader); ///< 滚动至标签
        QPointF ptHit(22,_pPaper->cursorRect(objHeader).center().y()); ///< 点击标签
        QMouseEvent objPress(QEvent::MouseButtonPress,ptHit,_pPaper->viewport()->mapToGlobal(ptHit),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier); ///< 构造单击
        QApplication::sendEvent(_pPaper->viewport(),&objPress); ///< 交给编辑器
        if (!_pPaper->m_pLanguage) ///< 就地编辑框
        { // 开始处理
            return 62; ///< 点击未生效
        } // 结束当前作用域
        _pPaper->m_pLanguage->setText("python"); ///< 更换语言
        QKeyEvent objKey(QEvent::KeyPress,nKey,Qt::NoModifier); ///< 控制提交
        QApplication::sendEvent(_pPaper->m_pLanguage,&objKey); ///< 发送按键
        if (nKey==Qt::Key_Return) ///< 确认写入
        { // 开始处理
            if (!_pPaper->toPlainText().contains("~~~python")) ///< 检查围栏
            { // 开始处理
                return 63; ///< 提交失败
            } // 结束当前作用域
            _pPaper->undo(); ///< 单步撤销
        } // 结束当前作用域
        if (_pPaper->toPlainText()!=c_strBefore||_pPaper->m_pLanguage) ///< 还原完整内容
        { // 开始处理
            return 64; ///< 取消或撤销失败
        } // 结束当前作用域
    } // 结束当前作用域
    const auto c_objSaved=Preferences::Load(); ///< 暂存设置
    if (auto issue=checkCompactSettings(_objWindow,_pPaper->m_pSyntax->m_objTheme)) {
        return issue;
    }
    OptionsDialog objDialog(c_objSaved,_pPaper->m_pSyntax->m_objTheme,&_objWindow); ///< 使用当前主题
    objDialog.setAttribute(Qt::WA_DontShowOnScreen); ///< 隐藏测试
    objDialog.show();
    QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(objDialog.windowHandle()); ///< 初始化布局
    auto *pMargin=objDialog.findChild<QSpinBox*>("margin"); ///< 边距
    auto *pKey=objDialog.findChild<QKeySequenceEdit*>("shortcut0"); ///< 保存快捷键
    auto *pSave=objDialog.findChild<QPushButton*>("primary"); ///< 确认按钮
    auto *pList=objDialog.findChild<QListWidget*>(); ///< 导航
    if (!pMargin||pKey||!pSave||!pList||pList->count()!=5||objDialog.findChild<QSpinBox*>("typeSize0")) ///< 页面数量
    { // 开始处理
        return 65; ///< 设置缺失
    } // 结束当前作用域
    EditorFonts selectedFonts;
    for (int n=4;n>=0;--n)
    {
        pList->setCurrentRow(n);
        DrainEvents(8);
        if (n==1) {
            DrainEvents(35);
            objDialog.grab().save("review-type.png");
            if (const auto issue=checkTypography(objDialog,selectedFonts)) {
                return issue;
            }
        } else if (n==2) {
            objDialog.grab().save("review-account-options.png");
        } else if (n==4) {
            objDialog.grab().save("review-lan-options.png");
            auto advanced=objDialog.findChild<QPushButton*>("legacyOptions");
            auto address=objDialog.findChild<QLineEdit*>("legacyAddress");
            auto pin=objDialog.findChild<QLineEdit*>("legacyPin");
            if (!advanced||!address||!pin||address->isVisible()||pin->isVisible()) {
                return 264;
            }
            auto switches=objDialog.findChildren<QPushButton*>("prefToggle");
            QList<QPushButton*> discovery;
            for (auto button:switches) {
                if (button->text()=="自动发现局域网好友") {
                    discovery.append(button);
                }
            }
            if (discovery.size()!=2) {
                return 265;
            }
            discovery[0]->click();
            if (discovery[0]->isChecked()==c_objSaved.m_bPresence||discovery[1]->isChecked()!=discovery[0]->isChecked()) {
                return 266;
            }
            discovery[1]->click();
            if (discovery[0]->isChecked()!=c_objSaved.m_bPresence) {
                return 267;
            }
            for (auto field:{address,pin}) {
                advanced->setChecked(true);
                field->setText("x");
                advanced->click();
                pList->setCurrentRow(0);
                pSave->click();
                DrainEvents(10);
                if (!objDialog.isVisible()||!advanced->isChecked()||!field->isVisible()||!field->hasFocus()||
                    !field->hasSelectedText()||pList->currentRow()!=4||!Preferences::Load().m_strAddress.isEmpty()) {
                    return 268;
                }
                field->clear();
                if (!objDialog.findChild<QLabel*>("settingsMessage")->text().isEmpty()) {
                    return 286;
                }
            }
            objDialog.grab().save("review-advanced.png");
            advanced->setChecked(false);
        } else if (n==3) {
            DrainEvents(10);
            pKey=objDialog.findChild<QKeySequenceEdit*>("shortcut0");
            auto search=objDialog.findChild<QLineEdit*>("shortcutSearch");
            auto tableKey=objDialog.findChild<QKeySequenceEdit*>("shortcut16");
            if (!pKey||!search||!tableKey||!objDialog.grab().save("review-shortcuts.png")) {
                return 207;
            }
            search->setText("表格");
            DrainEvents(5);
            if (!tableKey->isVisible()||pKey->isVisible()||tableKey->keySequence()!=QKeySequence("Ctrl+T")) {
                return 208;
            }
            search->setText("H2");
            auto h2=objDialog.findChild<QKeySequenceEdit*>("shortcut7");
            if (!h2||!h2->isVisible()||tableKey->isVisible()) {
                return 214;
            }
            h2->setFocus();
            if (!h2->hasFocus()) {
                return 217;
            }
            QKeyEvent erase(QEvent::KeyPress,Qt::Key_Backspace,Qt::NoModifier);
            QApplication::sendEvent(h2,&erase);
            if (!h2->keySequence().isEmpty()) {
                return 215;
            }
            QKeyEvent restore(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
            QApplication::sendEvent(h2,&restore);
            if (h2->keySequence()!=QKeySequence("Ctrl+2")) {
                return 216;
            }
            QKeyEvent duplicate(QEvent::KeyPress,Qt::Key_1,Qt::ControlModifier);
            QKeyEvent finish(QEvent::KeyRelease,Qt::Key_1,Qt::ControlModifier);
            QApplication::sendEvent(h2,&duplicate);
            QApplication::sendEvent(h2,&finish);
            if (h2->accessibleDescription().isEmpty()||!h2->hasFocus()) {
                return 349;
            }
            QApplication::sendEvent(h2,&restore);
            if (!h2->accessibleDescription().isEmpty()||h2->keySequence()!=QKeySequence("Ctrl+2")) {
                return 350;
            }
            QKeyEvent record(QEvent::KeyPress,Qt::Key_M,Qt::ControlModifier|Qt::ShiftModifier);
            QKeyEvent release(QEvent::KeyRelease,Qt::Key_M,Qt::ControlModifier|Qt::ShiftModifier);
            QApplication::sendEvent(h2,&record);
            QApplication::sendEvent(h2,&release);
            if (h2->keySequence()!=QKeySequence("Ctrl+Shift+M")) {
                return 219;
            }
            QApplication::sendEvent(h2,&restore);
            if (h2->keySequence()!=QKeySequence("Ctrl+2")) {
                return 220;
            }
            search->clear();
        } else if (n==0) {
            objDialog.grab().save("review-settings.png");
        }
        if (objDialog.grab().isNull()) ///< 触发绘制
        { // 开始处理
            return 66; ///< 绘制失败
        } // 结束当前作用域
    } // 结束当前作用域
    auto heading=objDialog.findChild<QSpinBox*>("typeSize0");
    auto code=objDialog.findChild<QSpinBox*>("typeSize6");
    auto line=objDialog.findChild<QSpinBox*>("typeSize8");
    if (!heading||!code||!line) {
        return 101;
    }
    const auto themes=objDialog.findChildren<QToolButton*>("themeChoice");
    const auto switches=objDialog.findChildren<QPushButton*>("prefToggle");
    if (themes.size()!=7||switches.size()<6) {
        return 141;
    }
    const auto globalStyle=qApp->styleSheet();
    for (auto theme:themes) {
        if (theme->text()=="暮色") {
            theme->click();
            objDialog.grab().save("review-dark.png");
        }
    }
    if (qApp->styleSheet()!=globalStyle||objDialog.styleSheet().isEmpty()) {
        return 142;
    }
    pList->setCurrentRow(1);
    DrainEvents(40);
    objDialog.grab().save("review-type-dark.png");
    if (auto font=objDialog.findChild<QComboBox*>("codeFont")) {
        font->showPopup();
        DrainEvents(8);
        auto popup=font->findChild<QFrame*>("fontPicker");
        auto list=font->findChild<QListView*>("fontList");
        if (!popup||!list||!popup->grab().save("review-font-list-dark.png")) {
            return 288;
        }
        auto item=list->model()->index(0,0);
        list->scrollTo(item);
        auto pos=list->visualRect(item).center();
        auto view=list->viewport();
        QMouseEvent down(QEvent::MouseButtonPress,pos,view->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(view,&down);
        QMouseEvent up(QEvent::MouseButtonRelease,pos,view->mapToGlobal(pos),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&up);
        if (popup->isVisible()||font->currentIndex()!=0) {
            return 289;
        }
        font->setCurrentIndex(font->findData(selectedFonts.code));
    }
    pList->setCurrentRow(0);
    for (auto toggle:switches) {
        if (toggle->text().startsWith("大文件")) {
            toggle->click();
        }
    }
    heading->setValue(31);
    code->setValue(16);
    line->setValue(145);
    pMargin->setValue(123); ///< 修改草稿
    pKey->setKeySequence(QKeySequence::fromString(c_objSaved.m_lstKeys[1])); ///< 制造冲突
    pSave->click(); ///< 校验
    if (!objDialog.isVisible()||Preferences::Load().m_nMargin!=c_objSaved.m_nMargin) ///< 不可部分写入
    { // 开始处理
        return 67; ///< 冲突未阻止
    } // 结束当前作用域
    pKey->setKeySequence(QKeySequence::fromString(c_objSaved.m_lstKeys[0]));
    if (!objDialog.findChild<QLabel*>("settingsMessage")->text().isEmpty()) {
        return 290;
    } ///< 清除冲突
    pSave->click(); ///< 正常保存
    if (Preferences::Load().faces!=selectedFonts) {
        return 263;
    }
    if (Preferences::Load().m_nTheme!=4) {
        return 143;
    }
    if (Preferences::Load().m_bFast==c_objSaved.m_bFast) {
        return 144;
    }
    if (objDialog.result()!=QDialog::Accepted||Preferences::Load().m_nMargin!=123||Preferences::Load().sizes[0]!=31||Preferences::Load().sizes[6]!=16||Preferences::Load().sizes[8]!=145||!c_objSaved.Save()) ///< 验证并恢复
    { // 开始处理
        return 68; ///< 持久化失败
    } // 结束当前作用域
    return 0; ///< 全部通过
} // 结束当前作用域

/**
 * @brief 检查第二阶段的导航、偏好设置和编辑器
 * @param [IN,OUT] _objWindow 隔离测试窗口
 * @param [IN] _pPaper 正文编辑器
 * @param [IN] _strDir 测试目录
 * @return 零表示通过
 * @note 检查第二阶段的导航、偏好设置和编辑器
 */
inline int checkLineSpacing(Theme &theme) {
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(600,400);
    edit.show();
    edit.loadNote("甲\n乙\n丙",false,false);
    auto doc=edit.document();
    auto cursor=edit.textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.beginEditBlock();
    cursor.insertText("\n丁");
    cursor.endEditBlock();
    edit.setTextCursor(cursor);
    edit.undo();
    doc->setModified(false);
    cursor=edit.textCursor();
    cursor.setPosition(4);
    cursor.setPosition(1,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    const auto height=doc->size().height();
    const int revision=doc->revision();
    int changes=0;
    QObject::connect(doc,&QTextDocument::contentsChanged,&edit,[&changes](){++changes;});
    edit.m_pSyntax->sizes[8]=185;
    edit.applyLeading();
    if (doc->isModified()||changes||doc->revision()!=revision||!doc->isRedoAvailable()||
        doc->size().height()<=height||edit.textCursor().position()!=1||edit.textCursor().anchor()!=4) {

        return 145;
    }
    edit.redo();
    if (edit.toPlainText()!="甲\n乙\n丙\n丁"||doc->lastBlock().blockFormat().lineHeight()!=185) {
        return 146;
    }
    const int steps=doc->availableUndoSteps();
    edit.m_pSyntax->sizes[8]=125;
    edit.applyLeading();
    if (!doc->isModified()||steps!=doc->availableUndoSteps()) {
        return 147;
    }
    edit.undo();
    if (edit.toPlainText()!="甲\n乙\n丙"||doc->isModified()||doc->isUndoAvailable()) {
        return 148;
    }
    edit.redo();
    for (auto block=doc->begin();block.isValid();block=block.next()) {
        if (block.blockFormat().lineHeight()!=125) {
            return 149;
        }
    }
    return 0;
}

inline int CheckWorkspace(Window &_objWindow,Paper *_pPaper,const QString &_strDir)
{ // 开始处理
    if (_pPaper==nullptr||_strDir.isEmpty()) ///< 合成数据必须就绪
    { // 开始处理
        return 31; ///< 禁止触碰用户目录
    } // 结束当前作用域
    if (const auto result=checkLineSpacing(_pPaper->m_pSyntax->m_objTheme)) {
        return result;
    }
    const int c_nDetails=CheckDetails(_objWindow,_pPaper); ///< 验证细节
    if (c_nDetails!=0) ///< 检查失败
    { // 开始处理
        return c_nDetails; ///< 返回定位码
    } // 结束当前作用域
    auto *pStack=_objWindow.findChild<QStackedWidget*>("sidePages"); ///< 导航面板
    auto *pOutline=_objWindow.findChild<QTreeWidget*>(); ///< 标题树
    if (pStack==nullptr||pOutline==nullptr||pStack->count()!=4) ///< 四页齐全
    { // 开始处理
        return 32; ///< 导航结构不完整
    } // 结束当前作用域
    const QStringList c_lstNames={"笔记大纲","本地文件","好友列表","好友消息"}; ///< 真实导航入口
    QList<QToolButton*> lstNav; ///< 按名称查找
    for (const auto &strName:c_lstNames) ///< 不依赖创建顺序
    { // 开始处理
        for (auto *pButton:_objWindow.findChildren<QToolButton*>()) ///< 逐个比对
        { // 开始处理
            if (pButton->accessibleName()==strName&&!pButton->icon().isNull()) ///< 点阵已解码
            { // 开始处理
                lstNav.append(pButton); ///< 保存匹配
                break; ///< 下一个名称
            } // 结束当前作用域
        } // 结束当前作用域
    } // 结束当前作用域
    if (lstNav.size()!=4) ///< 检查资源
    { // 开始处理
        return 33; ///< 缺失图标
    } // 结束当前作用域
    DrainEvents(250); ///< 完成布局
    const auto c_rcEditor=QRect(_pPaper->mapTo(&_objWindow,QPoint()),_pPaper->size()); ///< 记录初始位置
    for (int nIndex:{1,2,3,0}) ///< 依次点击四页
    { // 开始处理
        lstNav[nIndex]->click(); ///< 真实点击
        QApplication::processEvents(); ///< 排版
        if (pStack->currentIndex()!=nIndex||pStack->width()!=221||QRect(_pPaper->mapTo(&_objWindow,QPoint()),_pPaper->size())!=c_rcEditor) ///< 不应移动正文
        { // 开始处理
            return 34+nIndex; ///< 对应编号失败
        } // 结束当前作用域
    } // 结束当前作用域
    lstNav[0]->click(); ///< 收起大纲
    DrainEvents(45); ///< 更新布局
    if (!pStack->isHidden()||_pPaper->width()<=c_rcEditor.width()) ///< 扩展正文
    { // 开始处理
        return 38; ///< 折叠没有生效
    } // 结束当前作用域
    lstNav[0]->click(); ///< 恢复大纲
    auto *pSide=dynamic_cast<Sidebar*>(pStack->parentWidget()); ///< 取得实际容器
    auto *pList=_objWindow.findChild<QListView*>("fileList"); ///< 文件页
    auto *pSearch=_objWindow.findChild<QLineEdit*>("fileSearch"); ///< 搜索框
    if (pSide==nullptr||pList==nullptr||pSearch==nullptr) ///< 检查控件
    { // 开始处理
        return 39; ///< 未初始化
    } // 结束当前作用域
    for (const auto &strName:QStringList{"Alpha.TXT","新笔记.markdown","不显示.png"}) ///< 合成筛选样例
    { // 开始处理
        QFile objFile(QDir(_strDir).filePath(strName)); ///< 临时文件
        if (!objFile.open(QIODevice::WriteOnly)||objFile.write("hello")!=5) ///< 检查写入
        { // 开始处理
            return 40; ///< 创建失败
        } // 结束当前作用域
    } // 结束当前作用域
    lstNav[1]->click(); ///< 打开文件页
    pSide->Browse(_strDir+"/missing"); ///< 制造过期请求
    pSide->Browse(_strDir); ///< 只接受最后一次扫描
    for (int n=0;n<40&&pList->model()->rowCount()!=3;++n) ///< 有限等待
    { // 开始处理
        DrainEvents(25); ///< 不阻塞事件队列
    } // 结束当前作用域
    if (pList->model()->rowCount()!=3) ///< 原有测试文件加两个合法文件
    { // 开始处理
        return 41; ///< 后缀或异步结果错误
    } // 结束当前作用域
    pSearch->setText("aLpHa"); ///< 混合大小写
    if (pList->model()->rowCount()!=1) ///< 唯一匹配
    { // 开始处理
        return 42; ///< 筛选错误
    } // 结束当前作用域
    pSearch->returnPressed(); ///< 回车打开
    if (!awaitNote(_objWindow)||_pPaper->toPlainText()!="hello") ///< 应进入指定文件
    { // 开始处理
        return 43; ///< 打开错误
    } // 结束当前作用域
    lstNav[0]->click(); ///< 恢复大纲
    Preferences objPrefs=Preferences::Load(); ///< 只在隔离目录读写
    objPrefs.sizes[7]=19;
    objPrefs.faces.body=EditorFonts::available("SimSun");
    objPrefs.m_nMargin=500; ///< 上限
    objPrefs.m_nTheme=3; ///< 丁香
    objPrefs.m_bLiteral=true; ///< 原文显示
    objPrefs.m_lstKeys[0]="Ctrl+D"; ///< 自定义保存
    if (!objPrefs.Save()||Preferences::Load().m_lstKeys[0]!="Ctrl+D"||Preferences::Load().m_nMargin!=500) ///< 持久化
    { // 开始处理
        return 44; ///< 设置丢失
    } // 结束当前作用域
    objPrefs.m_lstKeys[1]="Ctrl+D"; ///< 故意重复
    if (objPrefs.Save()||Preferences::Load().m_lstKeys[1]!="Ctrl+Shift+S") ///< 防止无效写入
    { // 开始处理
        return 45; ///< 重复快捷键未拦截
    } // 结束当前作用域
    objPrefs=Preferences::Load(); ///< 恢复上次有效配置
    objPrefs.m_strAddress="http://example.org/pine"; ///< 无效协议
    if (objPrefs.Save()) ///< 拒绝非加密连接
    { // 开始处理
        return 46; ///< 地址校验异常
    } // 结束当前作用域
    Window objRestored; ///< 验证重新启动时读取配置
    objRestored.setAttribute(Qt::WA_DontShowOnScreen); ///< 隐藏验收窗口
    objRestored.resize(650,480); ///< 窄窗测试
    objRestored.show(); ///< 触发布局
    QApplication::processEvents(); ///< 更新布局
    auto *pRestored=dynamic_cast<Paper*>(objRestored.findChild<QTextEdit*>()); ///< 还原编辑器
    if (nullptr==pRestored||!pRestored->m_pSyntax->m_bLiteral||pRestored->width()<220) ///< 验证边距收缩
    { // 开始处理
        return 47; ///< 窄窗口或原文模式错误
    } // 结束当前作用域
    if (pRestored->document()->defaultFont().pointSize()!=19||
        pRestored->document()->defaultFont().families().first()!=objPrefs.faces.families().first()) {
        return 325;
    }
    bool bBound=false; ///< 保存键映射
    for (auto *pAction:objRestored.findChildren<QAction*>()) ///< 窗口真实动作
    { // 开始处理
        if (pAction->text()=="保存"&&pAction->shortcut()==QKeySequence("Ctrl+D")) ///< 确认绑定
        { // 开始处理
            bBound=true; ///< 设置已生效
        } // 结束当前作用域
    } // 结束当前作用域
    if (!bBound) ///< 缺失按键
    { // 开始处理
        return 48; ///< 绑定失败
    } // 结束当前作用域
    const auto c_strPath=QDir(_strDir).filePath("长文.md"); ///< 长文样例
    QFile objLong(c_strPath); ///< 临时文件
    if (!objLong.open(QIODevice::WriteOnly)) ///< 必须可写
    { // 开始处理
        return 49; ///< 无法创建
    } // 结束当前作用域
    const auto c_bufLong=QString("## 章节\n普通正文\n~~~md\n# 不进入大纲\n~~~\n").toUtf8().repeated(2000); ///< 一万行混合 Markdown
    objLong.write(c_bufLong); ///< 写入样例
    objLong.close(); ///< 释放句柄
    QElapsedTimer objWatch; ///< 测量载入
    objWatch.start(); ///< 开始计时
    _objWindow.Open(c_strPath);
    if (!awaitNote(_objWindow)) {
        return 172;
    }
    const auto c_iOpen=objWatch.elapsed();
    if (_pPaper->document()->findBlockByNumber(9999).blockFormat().lineHeight()!=115||_pPaper->document()->isUndoAvailable()) {
        return 110;
    } ///< 打开耗时
    if (!_pPaper->m_pSyntax->m_bPlain||pOutline->topLevelItemCount()!=2000) ///< 排除围栏内标题
    { // 开始处理
        return 50; ///< 轻量模式或大纲异常
    } // 结束当前作用域
    auto *pFirst=pOutline->topLevelItem(0); ///< 标记重建前第一项
    pFirst->setData(0,Qt::UserRole+5,"saved"); ///< 让测试可检测对象替换
    QTextCursor objCursor(_pPaper->document()->findBlockByNumber(1)); ///< 非结构行
    _pPaper->setTextCursor(objCursor); ///< 定位正文
    objWatch.restart(); ///< 测量插入
    _pPaper->insertPlainText("字"); ///< 真实编辑
    const auto c_iEdit=objWatch.nsecsElapsed(); ///< 单次耗时
    DrainEvents(350); ///< 等待大纲定时器
    if (pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved") ///< 正文不重建树
    { // 开始处理
        return 51; ///< 无效重建
    } // 结束当前作用域
    QInputMethodEvent commit;
    commit.setCommitString("一次提交中文词组");
    QApplication::sendEvent(_pPaper,&commit);
    DrainEvents(250);
    if (pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved") {
        return 107;
    }
    _pPaper->undo();
    if (_pPaper->toPlainText().toUtf8()!=c_bufLong) {
        _pPaper->undo();
    }
    if (_pPaper->toPlainText().toUtf8()!=c_bufLong) ///< 比对全文
    { // 开始处理
        return 52; ///< 撤销内容错误
    } // 结束当前作用域
    auto lineCursor=QTextCursor(_pPaper->document()->findBlockByNumber(1));
    lineCursor.movePosition(QTextCursor::EndOfBlock);
    lineCursor.insertText("\n新行");
    DrainEvents(200);
    auto nextHeading=pOutline->topLevelItem(1);
    if (!nextHeading||pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved") {
        return 153;
    }
    emit pOutline->itemClicked(nextHeading,0);
    if (_pPaper->textCursor().blockNumber()!=6) {
        return 154;
    }
    _pPaper->undo();
    DrainEvents(200);
    auto rename=QTextCursor(_pPaper->document()->firstBlock());
    rename.movePosition(QTextCursor::EndOfBlock);
    rename.insertText("改");
    DrainEvents(200);
    if (pOutline->topLevelItem(0)->text(0)!="章节改"||pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved") {
        return 155;
    }
    _pPaper->undo();
    if (_pPaper->toPlainText().toUtf8()!=c_bufLong) {
        return 156;
    }
    QFile objStats("stage2-test.log"); ///< 仅测试目录输出结果
    if (objStats.open(QIODevice::WriteOnly)) ///< 可记录数据
    { // 开始处理
        objStats.write(QString("10000 lines, 2000 headings, open %1 ms, single insertion %2 us\n").arg(c_iOpen).arg(c_iEdit/1000).toUtf8()); ///< 本机参考值
    } // 结束当前作用域
    return 0; ///< 全部检查通过
} // 结束当前作用域


/**
 * @brief 用临时数据验证编辑器与静态插件
 * @param [IN,OUT] _objWindow 测试窗口
 * @return 零表示通过
 * @note 用临时数据验证编辑器与静态插件
 */
inline int CheckEditor(Window &_objWindow)
{ // 开始处理
    const int c_nUsers=CheckLocalUsers(); ///< 本机社交业务
    if (c_nUsers!=0) ///< 失败
    { // 开始处理
        return c_nUsers; ///< 定位
    } // 结束当前作用域
    const int c_nFormat=CheckFormats(); ///< 先验收开关
    if (c_nFormat!=0) ///< 格式异常
    { // 开始处理
        return c_nFormat; ///< 定位失败
    } // 结束当前作用域
    _objWindow.setAttribute(Qt::WA_DontShowOnScreen,true); ///< 测试不打扰用户
    _objWindow.show(); ///< 完成布局
    QApplication::processEvents(); ///< 初始化视口
    auto *pPaper=dynamic_cast<Paper*>(_objWindow.findChild<QTextEdit*>()); ///< 确认原生正文
    if (nullptr==pPaper||!pPaper->toPlainText().contains("int main()")) ///< 内嵌示例
    { // 开始处理
        return 11; ///< 原始内容缺失
    } // 结束当前作用域
    if (!QSqlDatabase::isDriverAvailable("QSQLITE")||!QImageReader::supportedImageFormats().contains("jpeg")||_objWindow.windowIcon().isNull()) ///< 检查插件
    { // 开始处理
        return 12; ///< 静态插件缺失
    } // 结束当前作用域
    auto *pThemes=_objWindow.findChild<QComboBox*>(); ///< 主题入口
    if (nullptr==pThemes||pThemes->count()!=7) ///< 保留全部主题
    { // 开始处理
        return 13; ///< 主题数量错误
    } // 结束当前作用域
    const QString c_strDemo=pPaper->toPlainText(); ///< 验证主题不改正文
    for (int n=0;n<7;++n) ///< 检查不同调色板
    { // 开始处理
        pThemes->setCurrentIndex(n); ///< 切换
        QApplication::processEvents(); ///< 同步重排
        if (n==4&&!_objWindow.grab().save("review-night.png")) {
            return 179;
        }
        if (n==2&&!_objWindow.grab().save("review-stage5.png")) ///< 暂存合成笔记预览
        { // 开始处理
            return 71; ///< 预览生成失败
        } // 结束当前作用域
        if (_objWindow.grab().isNull()||pPaper->toPlainText()!=c_strDemo) ///< 窗口渲染
        { // 开始处理
            return 14; ///< 内容异常
        } // 结束当前作用域
    } // 结束当前作用域
    pThemes->setCurrentIndex(2);
    QApplication::processEvents();
    bool captured=false;
    for (auto child:_objWindow.findChildren<QObject*>()) {
        if (auto social=dynamic_cast<SocialPanel*>(child)) {
            captured=social->captureExamples();
            break;
        }
    }
    if (!captured) {
        return 106;
    }
    QAction *bold=nullptr;
    for (auto *action:_objWindow.findChildren<QAction*>()) {
        if (action->text()=="加粗") {
            bold=action;
        }
    }
    auto selection=pPaper->document()->find("函数名");
    if (!bold||selection.isNull()) {
        return 102;
    }
    pPaper->setTextCursor(selection);
    bold->trigger();
    if (!bold->isChecked()||!pPaper->toPlainText().contains("**函数名**")) {
        return 103;
    }
    bold->trigger();
    if (bold->isChecked()||pPaper->toPlainText()!=c_strDemo) {
        return 104;
    }
    pPaper->document()->setModified(false);
    pPaper->setTextCursor(pPaper->document()->find("Ctrl + S"));
    if (!bold->isChecked()) {
        return 109;
    }
    _objWindow.grab().save("review-editor.png");
    for (auto action:_objWindow.findChildren<QAction*>()) {
        if (action->text()!="标题"||!action->menu()) {
            continue;
        }
        pPaper->setTextCursor(pPaper->document()->find("写作清单"));
        for (int level:{1,3,4,5,6,2}) {
            action->menu()->actions().at(level-1)->trigger();
            if (!action->isChecked()||!action->menu()->actions().at(level-1)->isChecked()||
                !pPaper->toPlainText().contains(QString(level,'#')+" 写作清单")) {
                return 158;
            }
        }
        if (pPaper->toPlainText()!=c_strDemo) {
            return 159;
        }
        pPaper->document()->setModified(false);
        pPaper->setTextCursor(pPaper->document()->find("Ctrl + S"));
        break;
    }
    if (auto result=checkEditorKeys(_objWindow,*pPaper)) {
        return result;
    }
    if (const auto result=checkLiveSettings(_objWindow,*pPaper)) {
        return result;
    }
    if (const auto result=checkComposition(pPaper->m_pSyntax->m_objTheme)) {
        return result;
    }
    if (const auto result=checkSourceLayout(pPaper->m_pSyntax->m_objTheme)) {
        return result;
    }
    if (const auto result=checkPaintRegions(_objWindow,*pPaper)) {
        return result;
    }
    pPaper->loadNote(c_strDemo,false,false);
    pPaper->setTextCursor(pPaper->document()->find("Ctrl + S"));
    measureUi(_objWindow,*pPaper);
    const int exportResult=checkExports(*pPaper);
    if (exportResult) {
        return exportResult;
    }
    if (pPaper->mapTo(&_objWindow,QPoint(pPaper->width(),0)).x()!=_objWindow.width()) {
        return 105;
    }
    QTemporaryDir objDir;
    if (!objDir.isValid()) ///< 无写入权限
    { // 开始处理
        return 15; ///< 退出
    } // 结束当前作用域
    {
        QTemporaryFile split(objDir.filePath("split-XXXXXX"));
        const QByteArray content=QByteArray(256*1024-1,'a')+QString("中文跨块测试").toUtf8();
        if (!split.open()||split.write(content)!=content.size()) {
            return 177;
        }
        split.close();
        const auto result=QtConcurrent::run(readNote,split.fileName()).result();
        if (!result.error.isEmpty()||!result.large||result.bytes!=content||!result.text.endsWith("中文跨块测试")||
            NoteReadResult::decode(QByteArray::fromHex("e4b8")).error.isEmpty()||
            NoteReadResult::decode(QByteArray(2,0)).error.isEmpty()) {
            return 178;
        }
    }
    const QString c_strPath=objDir.filePath("测试.md"); ///< 中文路径
    QFile objFile(c_strPath); ///< 仅临时文件
    const QByteArray c_bufInput=QByteArray::fromHex("efbbbf")+QString("正文\u00a0空格\r\n~~~cpp\r\nint value;\r\n~~~\r\n- [ ] 任务\r\n| A | B |\r\n|---|---|\r\n| 1 | 2 |\r\n表后正文").toUtf8(); ///< BOM 和换行
    if (!objFile.open(QIODevice::WriteOnly)||objFile.write(c_bufInput)!=c_bufInput.size()) ///< 生成样本
    { // 开始处理
        return 16; ///< 文件写入错误
    } // 结束当前作用域
    objFile.close(); ///< 允许重新打开
    _objWindow.Open(c_strPath);
    _objWindow.cancelOpen();
    DrainEvents(30);
    if (_objWindow.isOpening()||pPaper->toPlainText()!=c_strDemo) {
        return 173;
    }
    _objWindow.Open(c_strPath);
    pPaper->insertPlainText("用户继续写作");
    if (!awaitNote(_objWindow)||!pPaper->toPlainText().contains("用户继续写作")) {
        return 174;
    }
    pPaper->undo();
    if (pPaper->toPlainText()!=c_strDemo||pPaper->document()->isModified()) {
        return 175;
    }
    // 在异步打开完成前移动光标、切换标记可见性不能被当成正文修改。
    _objWindow.Open(c_strPath);
    pPaper->setTextCursor(pPaper->document()->find("函数名"));
    pPaper->setTextCursor(pPaper->document()->find("写作清单"));
    pPaper->Mode(true,false);
    pPaper->Mode(false,false);
    if (!awaitNote(_objWindow)||!pPaper->toPlainText().contains("表后正文")) {
        return 335;
    }
    const auto loaded=pPaper->toPlainText();
    _objWindow.Open(c_strPath);
    auto sameLength=pPaper->document()->find("表后正文");
    sameLength.insertText("未存条目");
    if (_objWindow.isOpening()||!awaitNote(_objWindow)||!pPaper->toPlainText().contains("未存条目")) {
        return 336;
    }
    pPaper->undo();
    if (pPaper->toPlainText()!=loaded||pPaper->document()->isModified()) {
        return 337;
    }
    _objWindow.Open(objDir.filePath("不存在的文件.md"));
    _objWindow.Open(c_strPath);
    if (!awaitNote(_objWindow)) {
        return 176;
    }
    int nTyped=0; ///< 记录有效输入
    pPaper->m_fnTyped=[&nTyped](int _nCount) ///< 测试回调
    { // 开始处理
        nTyped+=_nCount; ///< 累加
    }; // 结束当前作用域
    const QStringList c_lstCases={"正文","value","表后正文"}; ///< 上次输入回归场景
    for (const auto &strNeedle:c_lstCases) ///< 分别在正文、代码和表格后输入
    { // 开始处理
        auto objCursor=pPaper->document()->find(strNeedle); ///< 查找测试位置
        if (objCursor.isNull()) ///< 检查对应原文
        { // 开始处理
            return 17; ///< 未定位
        } // 结束当前作用域
        objCursor.setPosition(objCursor.selectionStart()); ///< 清除选中
        pPaper->setTextCursor(objCursor); ///< 移动插入点
        QString strBefore=pPaper->toPlainText(); ///< 组字前正文
        QInputMethodEvent objPreedit("nihao",{}); ///< 模拟未提交拼音
        QApplication::sendEvent(pPaper,&objPreedit); ///< 传递组合
        pPaper->viewport()->repaint(); ///< 组字期间触发绘制
        if (!pPaper->m_bComposing||pPaper->toPlainText()!=strBefore) ///< 拼音不落盘
        { // 开始处理
            return 18; ///< 组合阶段错误
        } // 结束当前作用域
        QInputMethodEvent objCommit; ///< 最终候选
        objCommit.setCommitString("你好"); ///< 中文提交
        QApplication::sendEvent(pPaper,&objCommit); ///< 交给原生编辑器
        if (pPaper->m_bComposing||!pPaper->toPlainText().contains("你好"+strNeedle)) ///< 检查插入
        { // 开始处理
            return 19; ///< 输入丢失
        } // 结束当前作用域
    } // 结束当前作用域
    if (nTyped!=6) ///< 防止拼音重复计数
    { // 开始处理
        return 20; ///< 计数错误
    } // 结束当前作用域
    pPaper->m_fnTyped={}; ///< 移除局部引用
    for (auto *pAction:_objWindow.findChildren<QAction*>()) ///< 使用真实保存动作
    { // 开始处理
        if (pAction->text()=="保存") ///< 找到工具栏按钮
        { // 开始处理
            pAction->trigger(); ///< 写入临时文档
            break; ///< 避免重复
        } // 结束当前作用域
    } // 结束当前作用域
    const auto c_bufSaved=ReadBytes(c_strPath); ///< 验证文件内容
    if (!c_bufSaved.startsWith(QByteArray::fromHex("efbbbf"))||!c_bufSaved.contains("\r\n")||!c_bufSaved.contains(QString("\u00a0空格").toUtf8())||c_bufSaved.count(QString("你好").toUtf8())!=3) ///< 保留签名及换行
    { // 开始处理
        return 21; ///< 保存不一致
    } // 结束当前作用域
    return CheckWorkspace(_objWindow,pPaper,objDir.path()); ///< 验证侧栏设置和长文
} // 结束当前作用域
#endif // _PINENOTE_EDITOR_H_
