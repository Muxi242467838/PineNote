// Copyright (c) 2026 zaxen
// 静态插件、导航、设置与混排编辑回归。
#ifndef _PINENOTE_EDITOR_H_
#define _PINENOTE_EDITOR_H_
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
    // 逐项解析导出的 Word 文档，检查压缩包内的 XML 是否完整。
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

// 测试账号和消息只写入隔离目录，覆盖授权前后的双向收发。
inline int CheckLocalUsers()
{
    LocalUsers objOne;
    LocalUsers objTwo;
    const QString c_strPassword=QUuid::createUuid().toString();
    if (!objOne.Authenticate("test_one",c_strPassword,"甲",true)||!objTwo.Authenticate("test_two",c_strPassword,"乙",true))
    {
        return 81;
    }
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
    const auto c_iOne=objOne.m_iUser;
    const auto c_iTwo=objTwo.m_iUser;
    if (objOne.Change(c_iOne,"申请")||!objOne.Change(c_iTwo,"申请")||objTwo.Change(c_iOne,"申请"))
    {
        return 82;
    }
    if (objOne.Change(c_iTwo,"同意")||objOne.Change(c_iTwo,"发送","禁止")||!objTwo.Change(c_iOne,"同意"))
    {
        return 83;
    }
    if (!objOne.Change(c_iTwo,"发送","你好")||!objTwo.Change(c_iOne,"发送","收到"))
    {
        return 84;
    }
    if (objOne.Authenticate("test_one","wrong-pass","",false)||objOne.m_iUser!=0||!objOne.Authenticate("test_one",c_strPassword,"",false)||objOne.m_iUser!=c_iOne)
    {
        return 85;
    }
    auto objRows=objOne.Run("SELECT body FROM chat WHERE sender=? AND target=?",{c_iTwo,c_iOne});
    if (!objRows.next()||objRows.value(0).toString()!="收到")
    {
        return 86;
    }
    auto objAwards=objTwo.Run("SELECT flags FROM social_awards WHERE uid=?",{c_iOne});
    if (!objAwards.next()||objAwards.value(0).toInt()!=3)
    {
        return 87;
    }
    // 同时检查升级边界、满级后的进度和隐藏成就的解锁时机。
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
    // 两端各用一份数据库，验证不同设备上相同本地编号不会混淆身份。
    const auto c_bufRoot=qgetenv("PINE_QT_DATA");
    const auto c_strOld=QDir(DataRoot()).filePath("accounts-qt.sqlite");
    LocalUsers objLeft;
    LocalUsers objRight;
    qputenv("PINE_QT_DATA",c_bufRoot+"/left");
    const bool c_bLeft=objLeft.Legacy("test_one",c_strPassword,c_strOld);
    qputenv("PINE_QT_DATA",c_bufRoot+"/right");
    const bool c_bRight=objRight.Legacy("test_two",c_strPassword,c_strOld);
    qputenv("PINE_QT_DATA",c_bufRoot);
    Nearby objA(objLeft);
    Nearby objB(objRight);
    if (!c_bLeft||!c_bRight||objLeft.m_iUser!=objRight.m_iUser||!objA.Start()||!objB.Start())
    {
        return 90;
    }
    objA.Deliver(objB);
    objB.Deliver(objA);
    QListWidget people;
    const auto peerCode=QString::fromLatin1(objB.m_bufPublic.toHex().left(10));
    if (objA.List(&people,peerCode)!=1||people.count()!=1||people.item(0)->data(Qt::UserRole+3).toByteArray()!=objB.m_bufPublic) {
        return 165;
    }
    objA.publishLevelsForTest();
    if (!objA.m_lstPackets.isEmpty()) {
        return 112;
    }
    if (!objA.Invite(objB.m_bufPublic)||objA.Invite(objB.m_bufPublic))
    {
        return 91;
    }
    objA.Deliver(objB);
    auto objRequest=objRight.Run("SELECT sender FROM links WHERE target=? AND accepted=0",{objRight.m_iUser});
    if (!objRequest.next())
    {
        return 92;
    }
    const auto c_iSender=objRequest.value(0).toLongLong();
    objRequest.finish();
    if (!objB.Change(c_iSender,"同意"))
    {
        return 93;
    }
    objB.Deliver(objA);
    auto objFriend=objLeft.Run("SELECT target FROM links WHERE accepted=1 AND sender=?",{objLeft.m_iUser});
    if (!objFriend.next())
    {
        return 94;
    }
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
    const auto c_iTarget=objFriend.value(0).toLongLong();
    objFriend.finish();
    if (!objA.Change(c_iTarget,"发送","你好，局域网")||objA.m_lstPackets.isEmpty())
    {
        return 95;
    }
    // 重复投递同一消息，收件方只保留一条，回执清除发送队列。
    const auto c_bufPacket=objA.m_lstPackets.last();
    objA.m_lstPackets.append(c_bufPacket);
    objA.Deliver(objB);
    objB.Deliver(objA);
    auto objChat=objRight.Run("SELECT count(*) FROM chat WHERE body='你好，局域网'",{});
    if (!objChat.next()||objChat.value(0).toInt()!=1||objLeft.Run("SELECT 1 FROM lan_events WHERE status='msg'",{}).next())
    {
        return 96;
    }
    objFriend.finish();
    objChat.finish();
    peerLevel.finish();
    // 签名修改和清空都应到达，切换账号不能读到其他账号缓存的签名。
    for (const QString &bio:QStringList{"<松树> 🌲",QString(100,QChar(0x5C71)),""}) {
        if (!objLeft.saveProfile(objLeft.m_strNick,bio)) {
            return 575;
        }
        objA.profileChanged();
        objA.Deliver(objB);
        if (objRight.peerBio(c_iSender)!=bio) {
            return 576;
        }
        QScopedValueRollback<qint64> switchUser(objRight.m_iUser,0);
        if (!objRight.peerBio(c_iSender).isEmpty()) {
            return 577;
        }
    }
    // 重复邀请只生成一条消息，接收前没有正文，丢失首块后从缺口重试。
    QTemporaryDir imageDir;
    QImage sharedImage(320,200,QImage::Format_ARGB32);
    sharedImage.fill(QColor(125,38,211,130));
    if (!imageDir.isValid()||!sharedImage.save(imageDir.filePath("image.png"))) {
        return 517;
    }
    const auto text=QString("# 共享笔记\n中文和表情 🌲\n").repeated(500).toUtf8()+
        "![图](image.png)\n![重复](image.png)\n![跳过](../other.png)\n~~~\n![代码](code.png)\n~~~";
    const auto source=imageDir.filePath("image.png");
    if (!QDir(imageDir.path()).mkdir("sub")||!QFile::copy(source,imageDir.filePath("copy.any"))||
        DesktopPlatform::decodePicture(source,40000000).size()!=sharedImage.size()) {
        return 571;
    }
    const auto links=QString("![](../image.png)\n![](../copy.any)\n![](%1)\n![](../missing.png)")
        .arg(QUrl::fromLocalFile(source).toString(QUrl::FullyEncoded)).toUtf8();
    const auto external=NoteBundle::collect(links,imageDir.filePath("sub"));
    QString restoredText;
    QHash<QString,QImage> previews;
    if (external.outside.size()!=2||external.skipped!=1||
        !NoteBundle::unpack(NoteBundle::pack(links,external).bytes,restoredText,previews)||previews.size()!=3) {
        return 572;
    }
    const auto pictures=NoteBundle::collect(text,imageDir.path());
    const auto snapshot=NoteBundle::pack(text,pictures).bytes;
    if (pictures.files.size()!=1||pictures.skipped!=1||!snapshot.startsWith(NoteBundle::magic)) {
        return 518;
    }
    if (objA.shareNote(c_iTarget,"../无效.md",snapshot)||objA.shareNote(c_iTarget,"空.md",{})||
        objA.shareNote(c_iTarget,"过大.md",QByteArray(NoteShares::limit+1,'x'))) {
        return 511;
    }
    if (!objA.shareNote(c_iTarget,"目录测试.md",snapshot)||objA.m_lstPackets.isEmpty()) {
        return 505;
    }
    objA.m_lstPackets.append(objA.m_lstPackets.last());
    objA.Deliver(objB);
    objB.Deliver(objA);
    auto offer=objRight.Run("SELECT seq,content FROM note_shares",{});
    if (!offer.next()||!offer.value(1).isNull()) {
        return 506;
    }
    const auto seq=offer.value(0).toLongLong();
    if (offer.next()||!objB.receiveNote(seq,c_iSender)) {
        return 507;
    }
    objB.Deliver(objA);
    if (objA.m_lstPackets.size()<2) {
        return 508;
    }
    objA.m_lstPackets.removeFirst();
    objA.Deliver(objB);
    DrainEvents(550);
    if (!objB.shares.retry()) {
        return 509;
    }
    for (int i=0;i<10&&objB.shares.progress()>=0&&objB.shares.progress()<100;++i) {
        objB.Deliver(objA);
        objA.Deliver(objB);
    }
    auto copy=objB.shares.lookup(seq,c_iSender);
    auto bundle=objB.shares.takePreview(seq,c_iSender);
    QHash<QString,QImage> images;
    QString body;
    if (NoteBundle::unpack(bundle.chopped(1),body,images)||!NoteBundle::unpack(bundle,body,images)||
        body.toUtf8()!=text||images.size()!=1||images.value("image.png").pixel(0,0)!=sharedImage.pixel(0,0)) {
        return 519;
    }
    if (!copy.next()||!copy.value(2).isNull()||objB.shares.lookup(seq,c_iSender+99).next()||
        bundle!=snapshot||!objB.shares.takePreview(seq,c_iSender).isEmpty()||
        objLeft.Run("SELECT 1 FROM lan_events WHERE status='note1'",{}).next()) {
        return 510;
    }
    copy.finish();
    if (!objB.receiveNote(seq,c_iSender)) {
        return 512;
    }
    objB.shares.cancel();
    objB.Deliver(objA);
    objA.Deliver(objB);
    if (objB.shares.progress()!=-1||objRight.Run("SELECT 1 FROM note_shares WHERE content IS NOT NULL",{}).next()) {
        return 513;
    }
    // 模拟历史好友两端关系编号不同、首次发送丢失和确认包重复。
    auto previous=objRight.Run("SELECT body FROM lan_events WHERE owner=? AND peer=? AND status='bond'",{objRight.m_iUser,c_iSender});
    if (!previous.next()) {
        return 521;
    }
    const auto oldBond=previous.value(0).toString();
    previous.finish();
    const auto changeBond=[&](const QString &bond) {
        return objRight.Run("UPDATE lan_events SET body=? WHERE owner=? AND peer=? AND status='bond'",
            {bond,objRight.m_iUser,c_iSender}).numRowsAffected()==1;
    };
    if (!changeBond("legacy")||!objA.shareNote(c_iTarget,"重试.md",QByteArray("hello"))) {
        return 522;
    }
    objA.m_lstPackets.clear();
    objA.retryForTest();
    objA.Deliver(objB);
    if (objRight.Run("SELECT 1 FROM note_shares WHERE name='重试.md'",{}).next()) {
        return 523;
    }
    objB.Deliver(objA);
    if (objA.m_lstPackets.isEmpty()) {
        return 524;
    }
    objA.m_lstPackets.append(objA.m_lstPackets.last());
    objA.Deliver(objB);
    objB.Deliver(objA);
    auto recovered=objRight.Run("SELECT seq FROM note_shares WHERE name='重试.md'",{});
    if (!recovered.next()||objLeft.Run("SELECT 1 FROM lan_events WHERE status='note1'",{}).next()) {
        return 525;
    }
    const auto recoveredId=recovered.value(0).toLongLong();
    if (recovered.next()||!objB.receiveNote(recoveredId,c_iSender)) {
        return 526;
    }
    objB.Deliver(objA);
    objA.Deliver(objB);
    if (objB.shares.takePreview(recoveredId,c_iSender)!="hello"||!changeBond(oldBond)) {
        return 527;
    }
    // 解除关系的通知可重试，但迟到的旧通知不能破坏重新建立的关系。
    if (!objA.Change(c_iTarget,"删除")||objA.Change(c_iTarget,"发送","不允许")||objA.shareNote(c_iTarget,"拒绝.md",snapshot)||objA.m_lstPackets.isEmpty()) {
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
    return 0;
}

// 连续执行两次应恢复原文，混合标记只切换指定的那一层。
inline int CheckFormats()
{
    QTextEdit objEdit;
    const QString c_strFence="\n~~~\n";
    for (const auto &strMark:QStringList{"**","*",QString(QChar(96)),"## ","> ",c_strFence})
    {
        const QString c_strTail=strMark.endsWith(' ')?QString():strMark;
        for (const auto &strInput:QStringList{"","原文","甲\n乙"})
        {
            objEdit.setPlainText(strInput);
            objEdit.selectAll();
            ToggleFormat(objEdit,strMark,c_strTail);
            const QString c_strOn=objEdit.toPlainText();
            ToggleFormat(objEdit,strMark,c_strTail);
            if (objEdit.toPlainText()!=strInput||c_strOn==strInput)
            {
                return 72;
            }
            objEdit.undo();
            if (objEdit.toPlainText()!=c_strOn)
            {
                return 73;
            }
        }
    }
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
    objEdit.setPlainText("**测试**");
    auto objCursor=objEdit.textCursor();
    objCursor.setPosition(3);
    objEdit.setTextCursor(objCursor);
    ToggleFormat(objEdit,"**","**");
    if (objEdit.toPlainText()!="测试"||objEdit.textCursor().position()!=1)
    {
        return 74;
    }
    return 0;
}


// 等待异步扫描和界面回调，期间继续处理主线程事件。
inline void DrainEvents(int _nMs)
{
    QEventLoop objLoop;
    QTimer::singleShot(_nMs,&objLoop,&QEventLoop::quit);
    objLoop.exec();
}

inline bool awaitNote(Window &window) {
    QElapsedTimer timer;
    timer.start();
    while (window.isOpening()&&timer.elapsed()<8000) {
        DrainEvents(2);
    }
    return !window.isOpening();
}

// 通过真实的标签点击和按键路径检查语言编辑，再检查设置草稿。
inline int CheckDetails(Window &_objWindow,Paper *_pPaper)
{
    if (!_pPaper||!_pPaper->m_pSyntax)
    {
        return 61;
    }
    DrainEvents(200);
    const auto c_strBefore=_pPaper->toPlainText();
    for (int nKey:{Qt::Key_Escape,Qt::Key_Return})
    {
        QTextCursor objHeader(_pPaper->document()->findBlockByNumber(1));
        _pPaper->setTextCursor(objHeader);
        QPointF ptHit(22,_pPaper->cursorRect(objHeader).center().y());
        QMouseEvent objPress(QEvent::MouseButtonPress,ptHit,_pPaper->viewport()->mapToGlobal(ptHit),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(_pPaper->viewport(),&objPress);
        if (!_pPaper->m_pLanguage)
        {
            return 62;
        }
        _pPaper->m_pLanguage->setText("python");
        QKeyEvent objKey(QEvent::KeyPress,nKey,Qt::NoModifier);
        QApplication::sendEvent(_pPaper->m_pLanguage,&objKey);
        if (nKey==Qt::Key_Return)
        {
            if (!_pPaper->toPlainText().contains("~~~python"))
            {
                return 63;
            }
            _pPaper->undo();
        }
        if (_pPaper->toPlainText()!=c_strBefore||_pPaper->m_pLanguage)
        {
            return 64;
        }
    }
    // 用真实设置窗口检查紧凑布局和不同页面间共享的偏好。
    const auto c_objSaved=Preferences::Load();
    if (auto issue=checkCompactSettings(_objWindow,_pPaper->m_pSyntax->m_objTheme)) {
        return issue;
    }
    OptionsDialog objDialog(c_objSaved,_pPaper->m_pSyntax->m_objTheme,&_objWindow);
    objDialog.setAttribute(Qt::WA_DontShowOnScreen);
    objDialog.show();
    QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(objDialog.windowHandle());
    auto *pMargin=objDialog.findChild<QSpinBox*>("margin");
    auto *pKey=objDialog.findChild<QKeySequenceEdit*>("shortcut0");
    auto *pSave=objDialog.findChild<QPushButton*>("primary");
    auto *pList=objDialog.findChild<QListWidget*>();
    if (!pMargin||pKey||!pSave||!pList||pList->count()!=5||objDialog.findChild<QSpinBox*>("typeSize0"))
    {
        return 65;
    }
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
            // 搜索快捷键后检查录入、取消、冲突定位和恢复。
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
        if (objDialog.grab().isNull())
        {
            return 66;
        }
    }
    // 独立修改标题、代码和行距，验证保存后的排版与字体选择。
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
    pMargin->setValue(123);
    pKey->setKeySequence(QKeySequence::fromString(c_objSaved.m_lstKeys[1]));
    pSave->click();
    if (!objDialog.isVisible()||Preferences::Load().m_nMargin!=c_objSaved.m_nMargin)
    {
        return 67;
    }
    pKey->setKeySequence(QKeySequence::fromString(c_objSaved.m_lstKeys[0]));
    if (!objDialog.findChild<QLabel*>("settingsMessage")->text().isEmpty()) {
        return 290;
    }
    pSave->click();
    if (Preferences::Load().faces!=selectedFonts) {
        return 263;
    }
    if (Preferences::Load().m_nTheme!=4) {
        return 143;
    }
    if (Preferences::Load().m_bFast==c_objSaved.m_bFast) {
        return 144;
    }
    if (objDialog.result()!=QDialog::Accepted||Preferences::Load().m_nMargin!=123||Preferences::Load().sizes[0]!=31||Preferences::Load().sizes[6]!=16||Preferences::Load().sizes[8]!=145||!c_objSaved.Save())
    {
        return 68;
    }
    return 0;
}

// 行距调整只能影响显示，重做、撤销和反向选区都要保留。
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
    const auto sizes=edit.m_pSyntax->sizes;
    auto wheel=[&](int delta) {
        QWheelEvent event(QPointF(32,32),QPointF(32,32),{},QPoint(0,delta),Qt::NoButton,Qt::ControlModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(edit.viewport(),&event);
    };
    wheel(60);
    wheel(60);
    auto hint=edit.findChild<QLabel*>("zoomHint");
    if (!hint||!hint->isVisible()||hint->text()!="110%"||edit.unscaledSizes()!=sizes||
        edit.m_pSyntax->sizes[7]<=sizes[7]||doc->size().height()<=height) {
        return 481;
    }
    wheel(-120);
    DrainEvents(1050);
    if (hint->isVisible()||edit.m_pSyntax->sizes!=sizes||doc->isModified()||!doc->isRedoAvailable()) {
        return 482;
    }
    if (edit.toPlainText()!="甲\n乙\n丙"||edit.textCursor().position()!=1||edit.textCursor().anchor()!=4||
        doc->size().height()!=height) {
        return 486;
    }
    // 缩放会重算高亮，行距测试单独记录此次排版后的版本。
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

// 通过实际视口检查图片边界、上下留白及侧栏改变宽度后的重排。
inline int checkPictureLayout(Theme &theme) {
    QTemporaryDir folder;
    QImage sample(1600,1000,QImage::Format_RGB32);
    const QColor ink(225,41,103);
    sample.fill(ink);
    if (!folder.isValid()||!sample.save(folder.filePath("wide.png"))) {
        return 419;
    }
    Paper view(theme,nullptr);
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.resize(1040,900);
    view.show();
    view.m_pSyntax->m_strRoot=folder.path();
    view.m_pSyntax->sizes[8]=185;
    const QString note="前文\n![图](wide.png)\n后文";
    view.loadNote(note,false,false);
    QFile report("ui-images.log");
    report.open(QIODevice::WriteOnly|QIODevice::Truncate);
    QTextStream log(&report);
    for (int width:{1040,420,820}) {
        view.resize(width,900);
        DrainEvents(20);
        auto doc=view.document();
        auto layout=doc->documentLayout();
        const auto top=layout->blockBoundingRect(doc->begin().next()).top();
        const auto end=layout->blockBoundingRect(doc->lastBlock()).top();
        const auto frame=view.viewport()->grab().toImage();
        const auto scale=frame.devicePixelRatio();
        const int y=qRound((top+20)*scale);
        int left=0,right=frame.width()-1;
        if (y<0||y>=frame.height()) {
            return 420;
        }
        while (left<frame.width()&&frame.pixelColor(left,y)!=ink) {
            ++left;
        }
        while (right>=0&&frame.pixelColor(right,y)!=ink) {
            --right;
        }
        const auto actual=(right-left+1)/scale;
        log<<"width="<<width<<" actual="<<actual<<" expected="<<view.imageArea().width()
           <<" top="<<top<<" end="<<end<<" space="<<end-top-actual*0.625<<Qt::endl;
        if (qAbs(actual-view.imageArea().width())>2||qAbs(left+right+1-frame.width())>3||
            qAbs(end-top-actual*0.625-12)>3||doc->isModified()||doc->isUndoAvailable()) {
            return 421;
        }
    }
    const auto point=view.viewport()->rect().center();
    QMouseEvent press(QEvent::MouseButtonPress,point,view.viewport()->mapToGlobal(point),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(view.viewport(),&press);
    if (!view.pictureFocus||!view.pictureFocus->isVisible()) {
        return 514;
    }
    QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(view.pictureFocus,&escape);
    DrainEvents(10);
    if (view.pictureFocus||view.document()->isModified()) {
        return 515;
    }
    if (view.m_pSyntax->pictureSize(QSize(600,4000)).height()<=view.height()) {
        return 520;
    }
    view.moveCursor(QTextCursor::NextBlock);
    const auto row=view.textCursor().block();
    if (row.blockFormat().lineHeight()!=185||view.toPlainText()!=note) {
        return 422;
    }
    return 0;
}

// 用独立 MIME 数据走编辑器粘贴入口，不覆盖用户的剪贴板。
inline int checkPicturePaste(Theme &theme) {
    QTemporaryDir folder;
    if (!folder.isValid()) {
        return 412;
    }
    Paper edit(theme,nullptr);
    edit.loadNote("前后",false,false);
    edit.m_pSyntax->m_strRoot=folder.path();
    edit.moveCursor(QTextCursor::Right);
    QImage sample(3840,2160,QImage::Format_ARGB32);
    sample.fill(QColor(20,70,110,180));
    QMimeData bitmap;
    bitmap.setImageData(sample);
    if (!edit.canInsertFromMimeData(&bitmap)) {
        return 413;
    }
    edit.insertFromMimeData(&bitmap);
    const auto text=edit.toPlainText();
    const auto block=edit.document()->findBlockByNumber(1);
    const auto mark=dynamic_cast<Markdown::Decoration*>(block.userData());
    if (!text.startsWith("前\n![图片](assets/")||!text.endsWith(".png)\n后")||!mark||
        mark->kind!=Markdown::Decoration::Picture||!edit.m_pSyntax->Preview(mark->imagePath)) {
        return 414;
    }
    if (mark->imageSize!=sample.size()||edit.m_pSyntax->Preview(mark->imagePath)->size()!=sample.size()) {
        return 516;
    }
    const auto saved=folder.filePath(mark->imagePath);
    edit.undo();
    if (edit.toPlainText()!="前后") {
        return 415;
    }
    edit.redo();
    if (edit.toPlainText()!=text||QImage(saved).pixel(0,0)!=sample.pixel(0,0)) {
        return 416;
    }
    edit.loadNote("前文\n后文",false,false);
    edit.moveCursor(QTextCursor::EndOfBlock);
    edit.insertFromMimeData(&bitmap);
    if (edit.document()->blockCount()!=3||edit.textCursor().blockNumber()!=2||
        edit.document()->lastBlock().text()!="后文") {
        return 423;
    }
    edit.undo();
    if (edit.toPlainText()!="前文\n后文") {
        return 424;
    }
    edit.loadNote("",false,false);
    edit.m_pSyntax->m_strRoot.clear();
    QMimeData local;
    local.setUrls({QUrl::fromLocalFile(saved)});
    edit.insertFromMimeData(&local);
    const auto picture=dynamic_cast<Markdown::Decoration*>(edit.document()->begin().userData());
    if (!picture||picture->kind!=Markdown::Decoration::Picture||!edit.m_pSyntax->Preview(picture->imagePath)) {
        return 417;
    }
    edit.selectAll();
    QMimeData plain;
    plain.setText("文字");
    edit.insertFromMimeData(&plain);
    edit.setReadOnly(true);
    edit.insertFromMimeData(&bitmap);
    return edit.toPlainText()=="文字"&&!edit.canInsertFromMimeData(&bitmap)?0:418;
}

// 同名同长度也可能是外部改动，分别覆盖分块两端、文件末字节、空文件和长度变化。
inline int checkSnapshot() {
    QTemporaryFile sample;
    if (!sample.open()) {
        return 406;
    }
    const auto path=sample.fileName();
    sample.close();
    if (!matchesNoteSnapshot(path,QByteArray())||matchesNoteSnapshot(path+".missing",QByteArray())) {
        return 407;
    }
    const QByteArray bytes=QByteArray(noteChunkSize-1,'a')+QString("桥").toUtf8()+QByteArray(noteChunkSize,'b');
    QFile disk(path);
    if (!disk.open(QIODevice::WriteOnly)||disk.write(bytes)!=bytes.size()) {
        return 408;
    }
    disk.close();
    if (!matchesNoteSnapshot(path,bytes)||matchesNoteSnapshot(path,QByteArrayView(bytes).chopped(1))||
        matchesNoteSnapshot(path,bytes+"z")) {
        return 409;
    }
    for (qsizetype offset:{qsizetype(0),noteChunkSize-1,noteChunkSize,bytes.size()-1}) {
        auto altered=bytes;
        altered[offset]='?';
        if (matchesNoteSnapshot(path,altered)) {
            return 410;
        }
    }
    return 0;
}

// 目录刷新使用真实临时文件。切回同一目录时检查选中项、筛选结果和视口是否保持稳定。
inline int checkFileRefresh(const Theme &theme) {
    QTemporaryDir folder;
    if (!folder.isValid()) {
        return 394;
    }
    auto add=[&](int number) {
        QFile file(folder.filePath(QString("笔记%1.md").arg(number,3,10,QChar('0'))));
        return file.open(QIODevice::WriteOnly);
    };
    for (int i=1;i<=80;++i) {
        if (!add(i)) {
            return 395;
        }
    }

    int resets=0;
    Sidebar side(new QWidget,nullptr,theme);
    side.setAttribute(Qt::WA_DontShowOnScreen);
    side.resize(280,464);
    side.Navigate(1);
    side.show();
    auto list=side.findChild<QTreeView*>("fileList");
    auto filter=side.findChild<QLineEdit*>("fileSearch");
    if (!list||!filter) {
        return 396;
    }
    auto model=list->model();
    QObject::connect(model,&QAbstractItemModel::modelReset,&side,[&] { ++resets; });
    auto settle=[&] {
        QElapsedTimer limit;
        limit.start();
        do {
            DrainEvents(5);
            if (side.findChildren<QFutureWatcherBase*>().isEmpty()) {
                return true;
            }
        } while (limit.elapsed()<3000);
        return false;
    };

    side.Browse(folder.path());
    if (!settle()||model->rowCount()!=80) {
        return 397;
    }
    filter->setText("笔记0");
    auto selected=[&] { return list->currentIndex().data().toString(); };
    auto firstVisible=[&] { return list->indexAt(QPoint(6,3)).data().toString(); };
    list->setCurrentIndex(model->index(53,0));
    list->scrollTo(list->currentIndex(),QAbstractItemView::PositionAtCenter);
    DrainEvents(15);
    const auto current=selected();
    const auto first=firstVisible();
    if (current.isEmpty()||first.isEmpty()||list->verticalScrollBar()->value()<=0) {
        return 398;
    }

    // 不让事件循环提前交付结果，模拟快速来回切页时多个刷新请求重叠。
    resets=0;
    for (int i=0;i<12;++i) {
        side.Browse(folder.path());
    }
    const int visible=model->rowCount();
    const int jobs=side.findChildren<QFutureWatcherBase*>().size();
    if (!settle()) {
        return 399;
    }
    const bool stable=selected()==current&&firstVisible()==first;
    QFile report("ui-folders.log");
    if (!report.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 400;
    }
    QTextStream out(&report);
    out<<"unchanged visible="<<visible<<" jobs="<<jobs<<" resets="<<resets<<" stable="<<stable<<Qt::endl;
    if (visible!=80||jobs!=1||resets||!stable) {
        return 404;
    }

    // 在原列表前方增加文件后，旧行号已变化，仍应回到相同文件。
    if (!add(0)) {
        return 401;
    }
    side.Browse(folder.path());
    if (!settle()||model->rowCount()!=81) {
        return 402;
    }
    const bool retained=selected()==current&&firstVisible()==first;
    out<<"changed selected="<<selected()<<" first="<<firstVisible()<<" retained="<<retained<<Qt::endl;
    if (!retained||resets!=1||filter->text()!="笔记0") {
        return 405;
    }

    const QString child="归档/测试/笔记001.md";
    if (!QDir(folder.path()).mkpath("归档/测试")||!QFile(folder.filePath(child)).open(QIODevice::WriteOnly)) {
        return 483;
    }
    side.Browse(folder.path());
    if (!settle()||model->rowCount()!=82) {
        return 484;
    }
    filter->clear();
    auto dir=model->index(0,0);
    if (dir.data().toString()!="归档"||list->isExpanded(dir)) {
        return 492;
    }
    list->setCurrentIndex(dir);
    list->scrollTo(dir,QAbstractItemView::PositionAtTop);
    DrainEvents(20);
    auto view=list->viewport();
    const QPoint arrow(list->indentation()/2,list->visualRect(dir).center().y());
    QMouseEvent press(QEvent::MouseButtonPress,arrow,view->mapToGlobal(arrow),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(view,&press);
    QMouseEvent release(QEvent::MouseButtonRelease,arrow,view->mapToGlobal(arrow),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(view,&release);
    DrainEvents(20);
    const auto branch=view->grab(QRect(0,list->visualRect(dir).top(),list->indentation(),list->visualRect(dir).height())).toImage();
    if (branch.isNull()||branch.pixelColor(0,0)!=theme.m_clrPanel||
        branch.pixelColor(branch.width()/2,branch.height()/2)!=theme.m_clrAccent) {
        return 504;
    }
    if (!list->isExpanded(dir)) {
        return 493;
    }
    filter->setText("归档");
    QString opened;
    side.m_fnOpen=[&](const QString &path) { opened=path; };
    dir=model->index(0,0);
    auto nested=model->index(0,0,dir);
    auto file=model->index(0,0,nested);
    list->activated(dir);
    if (!opened.isEmpty()||!list->isExpanded(dir)||!list->isExpanded(nested)||file.data().toString()!="笔记001.md") {
        return 494;
    }
    list->activated(file);
    if (model->rowCount()!=1||opened!=folder.filePath(child)) {
        return 485;
    }

    filter->clear();
    dir=model->index(0,0);
    if (!list->isExpanded(dir)||list->isExpanded(model->index(0,0,dir))) {
        return 495;
    }
    // 真正切换目录时必须立即清除旧条目，不能用旧文件名打开新路径。
    side.Browse(folder.filePath("missing"));
    if (model->rowCount()||!settle()||model->rowCount()) {
        return 403;
    }
    return 0;
}

// 从主窗口验证侧栏切换、目录筛选、设置持久化和长文打开行为。
inline int CheckWorkspace(Window &_objWindow,Paper *_pPaper,const QString &_strDir)
{
    if (_pPaper==nullptr||_strDir.isEmpty())
    {
        return 31;
    }
    if (const auto result=checkLineSpacing(_pPaper->m_pSyntax->m_objTheme)) {
        return result;
    }
    if (const auto issue=checkPictureLayout(_pPaper->m_pSyntax->m_objTheme)) {
        return issue;
    }
    if (const auto issue=checkPicturePaste(_pPaper->m_pSyntax->m_objTheme)) {
        return issue;
    }
    if (const auto issue=checkSnapshot()) {
        return issue;
    }
    if (const auto issue=checkFileRefresh(_pPaper->m_pSyntax->m_objTheme)) {
        return issue;
    }
    const int c_nDetails=CheckDetails(_objWindow,_pPaper);
    if (c_nDetails!=0)
    {
        return c_nDetails;
    }
    auto *pStack=_objWindow.findChild<QStackedWidget*>("sidePages");
    auto *pOutline=_objWindow.findChild<QTreeWidget*>();
    if (pStack==nullptr||pOutline==nullptr||pStack->count()!=4)
    {
        return 32;
    }
    const QStringList c_lstNames={"笔记大纲","本地文件","好友列表","好友消息"};
    QList<QToolButton*> lstNav;
    for (const auto &strName:c_lstNames)
    {
        for (auto *pButton:_objWindow.findChildren<QToolButton*>())
        {
            if (pButton->accessibleName()==strName&&!pButton->icon().isNull())
            {
                lstNav.append(pButton);
                break;
            }
        }
    }
    if (lstNav.size()!=4)
    {
        return 33;
    }
    DrainEvents(250);
    auto grip=_objWindow.findChild<QWidget*>("sideGrip");
    if (!grip||!grip->isVisible()||grip->cursor().shape()!=Qt::SizeHorCursor) {
        return 497;
    }
    const QPoint local(2,40);
    const auto origin=grip->mapToGlobal(local);
    auto drag=[&](QEvent::Type type,int distance) {
        const auto button=type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton;
        const auto buttons=type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton;
        QMouseEvent event(type,local,origin+QPoint(distance,0),button,buttons,Qt::NoModifier);
        QApplication::sendEvent(grip,&event);
        DrainEvents(15);
    };
    drag(QEvent::MouseButtonPress,0);
    drag(QEvent::MouseMove,96);
    if (pStack->width()!=317||Preferences::Load().sidebarWidth!=221) {
        return 498;
    }
    drag(QEvent::MouseButtonRelease,96);
    if (Preferences::Load().sidebarWidth!=317) {
        return 499;
    }
    const auto c_rcEditor=QRect(_pPaper->mapTo(&_objWindow,QPoint()),_pPaper->size());
    for (int nIndex:{1,2,3,0})
    {
        lstNav[nIndex]->click();
        QApplication::processEvents();
        if (pStack->currentIndex()!=nIndex||pStack->width()!=317||pStack->currentWidget()->width()!=317||QRect(_pPaper->mapTo(&_objWindow,QPoint()),_pPaper->size())!=c_rcEditor)
        {
            return 34+nIndex;
        }
    }
    lstNav[0]->click();
    DrainEvents(45);
    if (!pStack->isHidden()||_pPaper->width()<=c_rcEditor.width())
    {
        return 38;
    }
    lstNav[0]->click();
    DrainEvents(30);
    if (pStack->width()!=317||!grip->isVisible()) {
        return 500;
    }
    const auto normalSize=_objWindow.size();
    _objWindow.resize(600,460);
    DrainEvents(30);
    if (pStack->width()>=317||_pPaper->width()<280) {
        return 501;
    }
    _objWindow.resize(normalSize);
    DrainEvents(30);
    if (pStack->width()!=317) {
        return 502;
    }
    drag(QEvent::MouseButtonDblClick,0);
    if (pStack->width()!=221||Preferences::Load().sidebarWidth!=221) {
        return 503;
    }
    lstNav[0]->click();
    for (int page:{0,1,2,3}) {
        lstNav[page]->click();
        auto view=_pPaper->viewport();
        const QPoint pos(10,10);
        QMouseEvent down(QEvent::MouseButtonPress,pos,view->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(view,&down);
        QMouseEvent up(QEvent::MouseButtonRelease,pos,view->mapToGlobal(pos),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&up);
        DrainEvents(15);
        if (pStack->isHidden()||pStack->currentIndex()!=page||pStack->width()!=221) {
            return 496;
        }
    }
    lstNav[0]->click();
    auto *pSide=dynamic_cast<Sidebar*>(pStack->parentWidget());
    auto *pList=_objWindow.findChild<QTreeView*>("fileList");
    auto *pSearch=_objWindow.findChild<QLineEdit*>("fileSearch");
    if (pSide==nullptr||pList==nullptr||pSearch==nullptr)
    {
        return 39;
    }
    // 目录中混放可识别和无关的文件，检查计数和筛选结果。
    for (const auto &strName:QStringList{"Alpha.TXT","新笔记.markdown","不显示.png"})
    {
        QFile objFile(QDir(_strDir).filePath(strName));
        if (!objFile.open(QIODevice::WriteOnly)||objFile.write("hello")!=5)
        {
            return 40;
        }
    }
    bool folderAction=false;
    for (auto action:_objWindow.actions()) {
        if (action->text()=="打开文件夹"&&!action->icon().isNull()&&action->shortcut()==QKeySequence("Ctrl+Shift+O")) {
            folderAction=true;
        }
    }
    const auto original=_pPaper->toPlainText();
    pSearch->setText("旧筛选");
    pSide->openFolder({});
    if (!folderAction||pStack->currentIndex()!=0||pSearch->text()!="旧筛选") {
        return 487;
    }
    pSide->Browse(_strDir+"/missing");
    _objWindow.openPath(_strDir);
    pSide->openFolder(_strDir);
    if (pStack->isHidden()||pStack->currentIndex()!=1||!pSearch->text().isEmpty()||
        _pPaper->toPlainText()!=original||Preferences::Load().m_strFolder!=_strDir) {
        return 488;
    }
    for (int n=0;n<40&&pList->model()->rowCount()!=3;++n)
    {
        DrainEvents(25);
    }
    if (pList->model()->rowCount()!=3)
    {
        return 41;
    }
    pSearch->setText("aLpHa");
    if (pList->model()->rowCount()!=1)
    {
        return 42;
    }
    pSearch->returnPressed();
    if (!awaitNote(_objWindow)||_pPaper->toPlainText()!="hello")
    {
        return 43;
    }
    lstNav[0]->click();
    Preferences objPrefs=Preferences::Load();
    objPrefs.sizes[7]=19;
    objPrefs.faces.body=EditorFonts::available("SimSun");
    objPrefs.m_nMargin=500;
    objPrefs.m_nTheme=3;
    objPrefs.m_bLiteral=true;
    objPrefs.m_lstKeys[0]="Ctrl+D";
    if (!objPrefs.Save()||Preferences::Load().m_lstKeys[0]!="Ctrl+D"||Preferences::Load().m_nMargin!=500)
    {
        return 44;
    }
    // 重复键位和无效地址都不能覆盖上一份可用配置。
    objPrefs.m_lstKeys[1]="Ctrl+D";
    if (objPrefs.Save()||Preferences::Load().m_lstKeys[1]!="Ctrl+Shift+S")
    {
        return 45;
    }
    objPrefs=Preferences::Load();
    objPrefs.m_strAddress="http://example.org/pine";
    if (objPrefs.Save())
    {
        return 46;
    }
    Window objRestored;
    objRestored.setAttribute(Qt::WA_DontShowOnScreen);
    objRestored.resize(650,480);
    objRestored.show();
    QApplication::processEvents();
    auto *pRestored=dynamic_cast<Paper*>(objRestored.findChild<QTextEdit*>());
    if (nullptr==pRestored||!pRestored->m_pSyntax->m_bLiteral||pRestored->width()<220)
    {
        return 47;
    }
    if (pRestored->document()->defaultFont().pointSize()!=19||
        pRestored->document()->defaultFont().families().first()!=objPrefs.faces.families().first()) {
        return 325;
    }
    bool bBound=false;
    for (auto *pAction:objRestored.findChildren<QAction*>())
    {
        if (pAction->text()=="保存"&&pAction->shortcut()==QKeySequence("Ctrl+D"))
        {
            bBound=true;
        }
    }
    if (!bBound)
    {
        return 48;
    }
    const auto c_strPath=QDir(_strDir).filePath("长文.md");
    // 同一篇长文分别检查打开、输入和大纲定位。
    QFile objLong(c_strPath);
    if (!objLong.open(QIODevice::WriteOnly))
    {
        return 49;
    }
    const auto c_bufLong=QString("## 章节\n普通正文\n~~~md\n# 不进入大纲\n~~~\n").toUtf8().repeated(2000);
    objLong.write(c_bufLong);
    objLong.close();
    QElapsedTimer objWatch;
    objWatch.start();
    _objWindow.Open(c_strPath);
    if (!awaitNote(_objWindow)) {
        return 172;
    }
    const auto c_iOpen=objWatch.elapsed();
    if (_pPaper->document()->findBlockByNumber(9999).blockFormat().lineHeight()!=115||_pPaper->document()->isUndoAvailable()) {
        return 110;
    }
    if (!_pPaper->m_pSyntax->m_bPlain||pOutline->topLevelItemCount()!=2000)
    {
        return 50;
    }
    auto *pFirst=pOutline->topLevelItem(0);
    pFirst->setData(0,Qt::UserRole+5,"saved");
    QTextCursor objCursor(_pPaper->document()->findBlockByNumber(1));
    _pPaper->setTextCursor(objCursor);
    objWatch.restart();
    _pPaper->insertPlainText("字");
    const auto c_iEdit=objWatch.nsecsElapsed();
    DrainEvents(350);
    if (pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved")
    {
        return 51;
    }
    QInputMethodEvent commit;
    commit.setCommitString("一次提交中文词组");
    QApplication::sendEvent(_pPaper,&commit);
    DrainEvents(250);
    if (pOutline->topLevelItem(0)->data(0,Qt::UserRole+5).toString()!="saved") {
        return 107;
    }
    // 键盘输入和输入法提交有时会合并到同一次撤销里。
    _pPaper->undo();
    if (_pPaper->toPlainText().toUtf8()!=c_bufLong) {
        _pPaper->undo();
    }
    if (_pPaper->toPlainText().toUtf8()!=c_bufLong)
    {
        return 52;
    }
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
    QFile objStats("stage2-test.log");
    if (objStats.open(QIODevice::WriteOnly))
    {
        objStats.write(QString("10000 lines, 2000 headings, open %1 ms, single insertion %2 us\n").arg(c_iOpen).arg(c_iEdit/1000).toUtf8());
    }
    return 0;
}


// 用临时配置启动隐藏窗口，依次检查静态插件、实际编辑入口和文件读写。
inline int CheckEditor(Window &_objWindow)
{
    const int c_nUsers=CheckLocalUsers();
    if (c_nUsers!=0)
    {
        return c_nUsers;
    }
    const int c_nFormat=CheckFormats();
    if (c_nFormat!=0)
    {
        return c_nFormat;
    }
    _objWindow.setAttribute(Qt::WA_DontShowOnScreen,true);
    _objWindow.show();
    QApplication::processEvents();
    auto *pPaper=dynamic_cast<Paper*>(_objWindow.findChild<QTextEdit*>());
    if (nullptr==pPaper||!pPaper->toPlainText().contains("int main()"))
    {
        return 11;
    }
    // 用隐藏的真实窗口检查四边封闭、圆角裁剪和中心留空。
    QWidget probe(nullptr,Qt::FramelessWindowHint);
    probe.resize(401,237);
    const auto handle=probe.winId();
    for (int radius:{10,13,15,20}) {
        const auto ring=DesktopPlatform::clipWindow(handle,radius,1);
        const auto area=ring.boundingRect();
        const auto center=area.center();
        if (area.isEmpty()||ring.contains(area.topLeft())||ring.contains(area.bottomRight())||
            ring.contains(center)||!ring.contains(QPoint(center.x(),area.top()))||
            !ring.contains(QPoint(center.x(),area.bottom()))||!ring.contains(QPoint(area.left(),center.y()))||
            !ring.contains(QPoint(area.right(),center.y()))) {
            return 573;
        }
    }
    DesktopPlatform::clipWindow(handle,0,0);
    auto outline=new WindowOutline(&probe,12);
    probe.setAttribute(Qt::WA_DontShowOnScreen);
    probe.show();
    if (!outline->testAttribute(Qt::WA_TransparentForMouseEvents)||outline->mask().isEmpty()||
        outline->mask().contains(probe.rect().center())||outline->geometry()!=probe.rect()) {
        return 574;
    }
    probe.hide();
    if (!QSqlDatabase::isDriverAvailable("QSQLITE")||!QImageReader::supportedImageFormats().contains("jpeg")||_objWindow.windowIcon().isNull())
    {
        return 12;
    }
    auto *pThemes=_objWindow.findChild<QComboBox*>();
    if (nullptr==pThemes||pThemes->count()!=7)
    {
        return 13;
    }
    const QString c_strDemo=pPaper->toPlainText();
    for (int n=0;n<7;++n)
    {
        pThemes->setCurrentIndex(n);
        QApplication::processEvents();
        if (n==4&&!_objWindow.grab().save("review-night.png")) {
            return 179;
        }
        if (n==2&&!_objWindow.grab().save("review-stage5.png"))
        {
            return 71;
        }
        if (_objWindow.grab().isNull()||pPaper->toPlainText()!=c_strDemo)
        {
            return 14;
        }
    }
    pThemes->setCurrentIndex(2);
    QApplication::processEvents();
    bool captured=false;
    // 在隔离窗口采集账号和聊天示例，不读取真实用户的会话。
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
    if (!objDir.isValid())
    {
        return 15;
    }
    {
        // 让一个中文字符跨过读取分块边界，同时检查截断的 UTF-8 和二进制数据。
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
    // 保存后对比原始字节，覆盖 BOM、不换行空格、回车换行和混合排版。
    const QString c_strPath=objDir.filePath("测试.md");
    QFile objFile(c_strPath);
    const QByteArray c_bufInput=QByteArray::fromHex("efbbbf")+QString("正文\u00a0空格\r\n~~~cpp\r\nint value;\r\n~~~\r\n- [ ] 任务\r\n| A | B |\r\n|---|---|\r\n| 1 | 2 |\r\n表后正文").toUtf8();
    if (!objFile.open(QIODevice::WriteOnly)||objFile.write(c_bufInput)!=c_bufInput.size())
    {
        return 16;
    }
    objFile.close();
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
    int nTyped=0;
    pPaper->m_fnTyped=[&nTyped](int _nCount)
    {
        nTyped+=_nCount;
    };
    // 在正文、代码和表格后方分别模拟中文组词，核对提交前后的原文和经验。
    const QStringList c_lstCases={"正文","value","表后正文"};
    for (const auto &strNeedle:c_lstCases)
    {
        auto objCursor=pPaper->document()->find(strNeedle);
        if (objCursor.isNull())
        {
            return 17;
        }
        objCursor.setPosition(objCursor.selectionStart());
        pPaper->setTextCursor(objCursor);
        QString strBefore=pPaper->toPlainText();
        QInputMethodEvent objPreedit("nihao",{});
        QApplication::sendEvent(pPaper,&objPreedit);
        pPaper->viewport()->repaint();
        if (!pPaper->m_bComposing||pPaper->toPlainText()!=strBefore)
        {
            return 18;
        }
        QInputMethodEvent objCommit;
        objCommit.setCommitString("你好");
        QApplication::sendEvent(pPaper,&objCommit);
        if (pPaper->m_bComposing||!pPaper->toPlainText().contains("你好"+strNeedle))
        {
            return 19;
        }
    }
    if (nTyped!=6)
    {
        return 20;
    }
    pPaper->m_fnTyped={};
    for (auto *pAction:_objWindow.findChildren<QAction*>())
    {
        if (pAction->text()=="保存")
        {
            pAction->trigger();
            break;
        }
    }
    const auto c_bufSaved=ReadBytes(c_strPath);
    if (!c_bufSaved.startsWith(QByteArray::fromHex("efbbbf"))||!c_bufSaved.contains("\r\n")||!c_bufSaved.contains(QString("\u00a0空格").toUtf8())||c_bufSaved.count(QString("你好").toUtf8())!=3)
    {
        return 21;
    }
    return CheckWorkspace(_objWindow,pPaper,objDir.path());
}
#endif // _PINENOTE_EDITOR_H_
