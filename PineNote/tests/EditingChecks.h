// Copyright (c) 2026 zaxen
// 用真实编辑窗口的快捷键分派、光标和布局验证编辑操作。
#pragma once
#include <qpa/qwindowsysteminterface.h>

// 清单折行后，勾选框仍应对齐首行，正文的续行缩进保持一致。
inline int checkWrappedTasks(Theme &theme) {
    Paper edit(theme,nullptr);
    edit.setReadOnly(true);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(456,635);
    edit.show();
    const QString note="## 行前清单\n\n- [ ] 查看明天的天气，确认沿途的补给点和最后一班回程车的时间。\n- [x] 查看明天的天气，确认沿途的补给点和最后一班回程车的时间。\n  + [ ] 带上纸质地图\n  * [X] 准备雨具\n\n下午三点在溪边集合。";
    QFile log("ui-tasks.log");
    if (!log.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 328;
    }
    for (int size:{14,8,22,34}) {
        edit.m_pSyntax->sizes[7]=size;
        edit.m_pSyntax->sizes[8]=size==22?165:125;
        edit.loadNote(note,false,false);
        auto doc=edit.document();
        doc->size();
        const auto a=doc->findBlockByNumber(2);
        const auto b=a.next();
        auto box=[doc](const QTextBlock &block) {
            return Paper::checkRect(block,doc->documentLayout()->blockBoundingRect(block).toAlignedRect());
        };
        const auto rect=box(a);
        const auto first=a.layout()->lineAt(0);
        const auto x=first.cursorToX(6);
        const auto checked=b.layout()->lineAt(0).cursorToX(6);
        const auto wrapped=a.layout()->lineCount()>1?a.layout()->lineAt(1).x():x;
        const auto center=doc->documentLayout()->blockBoundingRect(a).top()+first.y()+first.height()/2;
        log.write(QString("size=%1 start=%2 checked=%3 wrap=%4 center=%5 actual=%6 left=%7 child=%8\n")
            .arg(size).arg(x).arg(checked).arg(wrapped).arg(center).arg(rect.center().y()).arg(rect.left()).arg(box(b.next()).left()).toUtf8());
        if (size==14) {
            edit.grab().save("review-checklist.png");
        }
        if (!rect.isValid()||qAbs(x-checked)>1||qAbs(x-wrapped)>1.5||qAbs(center-rect.center().y())>2||
            box(b.next()).left()<=rect.left()||doc->lastBlock().blockFormat().leftMargin()!=0) {
            return 329;
        }
        edit.Mode(false,true);
        if (a.blockFormat().leftMargin()!=0||a.blockFormat().textIndent()!=0||edit.toPlainText()!=note) {
            return 330;
        }
    }
    return 0;
}

// 按实际坐标点击装饰元素，验证重新高亮后的命中位置。
inline int checkDecorations(Theme &theme) {
    if (auto issue=checkWrappedTasks(theme)) {
        return issue;
    }
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(520,400);
    edit.show();
    const QString sample="列表\n- [ ] 整理资料\n> 还需确认\n~~~md\n- [ ] 示例\n~~~\n正文";
    edit.loadNote(sample,false,false);
    auto block=edit.document()->findBlockByNumber(1);
    auto metadata=[](const QTextBlock &line) {
        return dynamic_cast<const Markdown::Decoration*>(line.userData());
    };
    using Mark=Markdown::Decoration;
    if (!metadata(block)||metadata(block)->kind!=Mark::Task||!metadata(block.next())||
        metadata(block.next())->kind!=Mark::Quote||metadata(edit.document()->findBlockByNumber(4))) {
        return 272;
    }
    // 验证悬停不会改动正文，移出勾选区后恢复文本指针。
    auto handAt=[&](int offset) {
        const auto area=edit.document()->documentLayout()->blockBoundingRect(block).toAlignedRect();
        const auto pos=Paper::checkRect(block,area).center()+QPoint(offset,0);
        QMouseEvent move(QEvent::MouseMove,pos,edit.viewport()->mapToGlobal(pos),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(edit.viewport(),&move);
        return edit.viewport()->cursor().shape()==Qt::PointingHandCursor;
    };
    if (!edit.viewport()->hasMouseTracking()||!handAt(0)||handAt(30)||edit.toPlainText()!=sample) {
        return 425;
    }
    auto click=[&](QTextBlock line,int offset=0) {
        const auto area=edit.document()->documentLayout()->blockBoundingRect(line).toAlignedRect();
        const auto box=Paper::checkRect(line,area);
        const auto pos=(box.isValid()?box.center():QPoint(area.left()+10,area.center().y()))+QPoint(offset,0);
        QMouseEvent down(QEvent::MouseButtonPress,pos,edit.viewport()->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(edit.viewport(),&down);
        QMouseEvent up(QEvent::MouseButtonRelease,pos,edit.viewport()->mapToGlobal(pos),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(edit.viewport(),&up);
    };
    click(block);
    if (!handAt(0)||block.text()!="- [x] 整理资料"||!metadata(block)||metadata(block)->kind!=Mark::Done) {
        return 273;
    }
    edit.undo();
    if (!metadata(block)||metadata(block)->kind!=Mark::Task||edit.toPlainText()!=sample) {
        return 274;
    }
    edit.moveCursor(QTextCursor::Start);
    click(block,17);
    click(edit.document()->findBlockByNumber(4));
    if (edit.toPlainText()!=sample) {
        return 275;
    }
    edit.Mode(false,true);
    if (handAt(0)) {
        return 426;
    }
    click(block);
    edit.Mode(true,false);
    if (metadata(block)||edit.toPlainText()!=sample) {
        return 276;
    }
    edit.Mode(false,false);
    auto cursor=QTextCursor(block);
    cursor.select(QTextCursor::BlockUnderCursor);
    cursor.insertText("\n普通段落");
    if (metadata(cursor.block())) {
        return 277;
    }
    return 0;
}

// 空代码行输入首字、撤销和切换模式都不应让相邻行跳动。
inline int checkEmptyCode(Paper &edit) {
    const QString sample="正文\n~~~cpp\nint n;\n\nint i;\n~~~\n结尾";
    auto doc=edit.document();
    for (const auto [body,code]:{std::pair{14,13},std::pair{30,10},std::pair{10,26},std::pair{8,64}}) {
        edit.m_pSyntax->sizes[7]=body;
        edit.m_pSyntax->sizes[6]=code;
        for (int leading:{100,115,220}) {
            edit.m_pSyntax->sizes[8]=leading;
            edit.loadNote(sample,false,false);
            const auto blank=doc->findBlockByNumber(3);
            auto top=[&] {return doc->documentLayout()->blockBoundingRect(blank.next()).top();};
            edit.setTextCursor(QTextCursor(blank));
            const auto origin=top();
            const auto cursorHeight=edit.cursorRect().height();
            if (blank.charFormat().fontPointSize()!=code||doc->isModified()||doc->isUndoAvailable()) {
                return 357;
            }
            edit.insertPlainText("x");
            if (qAbs(top()-origin)>1||qAbs(cursorHeight-edit.cursorRect().height())>1||
                blank.begin().fragment().charFormat().hasProperty(QTextFormat::FontPointSize)) {
                return 358;
            }
            edit.undo();
            if (doc->isUndoAvailable()||doc->isModified()||edit.toPlainText()!=sample||qAbs(top()-origin)>1) {
                return 359;
            }
            edit.redo();
            if (blank.text()!="x"||qAbs(top()-origin)>1) {
                return 360;
            }
            edit.undo();
            edit.Mode(true,false);
            if (blank.charFormat().hasProperty(QTextFormat::FontPointSize)||doc->defaultFont().pointSize()!=code) {
                return 361;
            }
            edit.Mode(false,true);
            if (blank.charFormat().fontPointSize()!=code||doc->isModified()) {
                return 362;
            }
        }
    }
    edit.m_pSyntax->sizes[6]=11;
    edit.m_pSyntax->sizes[7]=24;
    edit.loadNote(sample,false,false);
    auto blank=doc->findBlockByNumber(3);
    edit.setTextCursor(QTextCursor(blank));
    edit.insertPlainText("第一行\n\n新行");
    edit.Mode(true,false);
    for (auto block=doc->begin();block.isValid();block=block.next()) {
        if (block.charFormat().hasProperty(QTextFormat::FontPointSize)) {
            return 363;
        }
        for (auto part=block.begin();!part.atEnd();++part) {
            if (part.fragment().charFormat().hasProperty(QTextFormat::FontPointSize)) {
                return 364;
            }
        }
    }
    edit.undo();
    edit.Mode(false,false);
    if (edit.toPlainText()!=sample||doc->isModified()) {
        return 365;
    }
    auto start=doc->find("~~~cpp");
    start.removeSelectedText();
    if (blank.charFormat().hasProperty(QTextFormat::FontPointSize)) {
        return 366;
    }
    edit.undo();
    if (blank.charFormat().fontPointSize()!=11||doc->isModified()) {
        return 367;
    }
    edit.setTextCursor(QTextCursor(blank));
    for (int i=0;i<3;++i) {
        QKeyEvent key(QEvent::KeyPress,Qt::Key_A,Qt::NoModifier,"a");
        QApplication::sendEvent(&edit,&key);
    }
    if (blank.text()!="aaa") {
        return 372;
    }
    edit.undo();
    if (edit.toPlainText()!=sample||doc->isModified()) {
        return 373;
    }
    return 0;
}

inline int checkCodeSpacing(Theme &theme) {
    if (auto issue=checkDecorations(theme)) {
        return issue;
    }
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(640,510);
    edit.show();
    // 包括相邻标记共用边界、反向移动和编辑后撤销。
    edit.loadNote("开头 **加粗**[链接](#test) 结尾\n普通行",false,false);
    auto visible=[&](int pos) {
        const auto ranges=edit.document()->begin().layout()->formats();
        for (const auto &span:ranges) {
            if (span.start<=pos&&pos<span.start+span.length&&span.format.fontPointSize()>0&&span.format.fontPointSize()<1) {
                return false;
            }
        }
        return true;
    };
    auto move=[&](int at) {
        auto caret=edit.textCursor();
        caret.setPosition(at);
        edit.setTextCursor(caret);
    };
    for (int pos:{0,2,3,5,8,9,10,16,20,21,20,10,9,8,2}) {
        move(pos);
        if (visible(3)!=(pos>=3&&pos<=9)||visible(9)!=(pos>=9&&pos<=20)) {
            return 244;
        }
    }
    move(6);
    edit.insertPlainText("测试");
    move(10);
    if (!visible(3)||visible(11)) {
        return 245;
    }
    edit.undo();
    move(10);
    if (visible(3)||!visible(9)) {
        return 246;
    }
    edit.moveCursor(QTextCursor::End);
    if (visible(9)) {
        return 247;
    }
    const QString source="前文\n~~~javascript\nlet a=1;\nlet b=2;\n~~~\n后文";
    for (int font:{8,13,26,64}) {
        for (int leading:{100,115,220}) {
            edit.m_pSyntax->sizes[6]=font;
            edit.m_pSyntax->sizes[8]=leading;
            edit.loadNote(source,false,false);
            auto doc=edit.document();
            const auto head=doc->findBlockByNumber(1);
            const auto label=edit.badgeRect(head);
            const auto first=doc->documentLayout()->blockBoundingRect(head.next());
            if (first.top()-label.bottom()<6||head.blockFormat().bottomMargin()!=8||
                head.next().blockFormat().bottomMargin()!=0||head.next().next().blockFormat().bottomMargin()!=0) {
                return 180;
            }
            edit.Mode(false,true);
            if (head.blockFormat().bottomMargin()!=0) {
                return 181;
            }
            edit.Mode(true,false);
            edit.Mode(false,false);
            if (head.blockFormat().bottomMargin()!=8||edit.toPlainText()!=source||doc->isUndoAvailable()||doc->isModified()) {
                return 182;
            }
        }
    }
    edit.loadNote("~~~cpp\nint n;\n~~~",false,false);
    auto cursor=edit.textCursor();
    cursor.movePosition(QTextCursor::EndOfBlock);
    cursor.insertText("\n");
    if (edit.document()->begin().next().blockFormat().bottomMargin()!=0) {
        return 183;
    }
    edit.undo();
    if (edit.toPlainText()!="~~~cpp\nint n;\n~~~"||edit.document()->isUndoAvailable()) {
        return 184;
    }
    return checkEmptyCode(edit);
}

// 通过窗口实际分发按键，核对命令、工具栏选中状态和撤销行为。
inline int checkEditorKeys(Window &window,Paper &edit) {
    const auto &defaults=DesktopPlatform::defaults();
    if (edit.document()->defaultFont().family()!=defaults.textFont||edit.badgeFont().family()!=defaults.textFont||
        !qApp->styleSheet().contains(defaults.controlFont)||!qApp->styleSheet().contains(defaults.textFont)) {
        return 243;
    }
    const auto keys=restoreShortcuts();
    auto old=QJsonArray::fromStringList(keys.mid(0,6));
    old[0]="Ctrl+T";
    const auto migrated=restoreShortcuts(old);
    if (!shortcutProblem(migrated).isEmpty()||migrated[0]!="Ctrl+T"||migrated.count("Ctrl+T")!=1||
        !shortcutProblem(keys).isEmpty()||keys.contains("")||usableShortcut(QKeySequence("Ctrl+C"))||
        usableShortcut(QKeySequence("A"))) {
        return 185;
    }
    QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(window.windowHandle());
    edit.setFocus();
    if (!edit.hasFocus()) {
        return 186;
    }
    auto press=[&](int key,Qt::KeyboardModifiers modifiers=Qt::ControlModifier) {
        return QWindowSystemInterface::handleShortcutEvent(window.windowHandle(),0,key,modifiers,0,0,0);
    };
    const auto both=Qt::ControlModifier|Qt::ShiftModifier;
    const auto load=[&](const QString &text) {
        edit.loadNote(text,false,false);
        edit.setFocus();
    };
    auto checked=[&](const QString &name) {
        for (auto action:window.findChildren<QAction*>()) {
            if (action->text()==name&&action->isCheckable()) {
                return action->isChecked();
            }
        }
        return false;
    };
    load("*春日*\n**山林**\n***风声***");
    auto caret=edit.textCursor();
    caret.setPosition(3);
    edit.setTextCursor(caret);
    if (!checked("斜体")||checked("加粗")) {
        return 291;
    }
    // Delete 删除右侧标记时光标不移动，也应该更新格式按钮。
    QKeyEvent remove(QEvent::KeyPress,Qt::Key_Delete,Qt::NoModifier);
    QApplication::sendEvent(&edit,&remove);
    DrainEvents(5);
    if (edit.textCursor().position()!=3||checked("斜体")) {
        return 292;
    }
    edit.undo();
    for (const QString &word:QStringList{"风声","春日","山林"}) {
        auto found=edit.document()->find(word);
        auto selection=found;
        selection.setPosition(found.selectionEnd());
        selection.setPosition(found.selectionStart(),QTextCursor::KeepAnchor);
        edit.setTextCursor(selection);
        if (checked("斜体")!=(word!="山林")||checked("加粗")!=(word!="春日")) {
            return 293;
        }
    }
    // 逐级切换标题，重复同一级别时应恢复为普通段落。
    load("标题文字");
    for (int level=1;level<=6;++level) {
        if (!press(Qt::Key_0+level)||edit.toPlainText()!=QString(level,'#')+" 标题文字") {
            return 187;
        }
    }
    if (!press(Qt::Key_0)||edit.toPlainText()!="标题文字"||!press(Qt::Key_Equal)||
        !press(Qt::Key_Equal)||edit.toPlainText()!="## 标题文字"||!press(Qt::Key_Minus)||edit.toPlainText()!="# 标题文字") {
        return 188;
    }
    load("第一行\n第二行\n第三行");
    auto cursor=edit.textCursor();
    cursor.setPosition(8);
    cursor.setPosition(0,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    if (!press(Qt::Key_3)||edit.toPlainText()!="### 第一行\n### 第二行\n第三行"||edit.textCursor().position()>=edit.textCursor().anchor()) {
        return 189;
    }
    edit.undo();
    if (edit.toPlainText()!="第一行\n第二行\n第三行") {
        return 190;
    }
    const QString between="~~~cpp\n代码\n~~~\n正文\n~~~\n第二段\n~~~";
    edit.loadNote(between,true,false);
    edit.setTextCursor(edit.document()->find("正文"));
    if (!press(Qt::Key_K,both)||edit.toPlainText().count("~~~")!=4||
        !press(Qt::Key_K,both)||edit.toPlainText()!=between) {
        return 209;
    }
    edit.setTextCursor(edit.document()->find("第二段"));
    if (!press(Qt::Key_K,both)||edit.toPlainText()!="~~~cpp\n代码\n~~~\n正文\n第二段") {
        return 210;
    }
    load("段前\nint main()\n段后");
    edit.setTextCursor(edit.document()->find("main"));
    const QString marker=QString(3,QChar(96));
    if (!press(Qt::Key_K,both)||edit.toPlainText()!="段前\n"+marker+"\nint main()\n"+marker+"\n段后"||
        edit.textCursor().selectedText()!="main") {
        return 191;
    }
    if (!press(Qt::Key_K,both)||edit.toPlainText()!="段前\nint main()\n段后"||edit.textCursor().selectedText()!="main") {
        return 192;
    }
    load("~~~cpp\nint a;\n~~~");
    edit.setTextCursor(edit.document()->find("int a"));
    if (!press(Qt::Key_K,both)||edit.toPlainText()!="int a;") {
        return 193;
    }
    // 从空文档插入表格，检查跨列、跨行和表头分隔线的行为。
    load("");
    if (!press(Qt::Key_T)||edit.textCursor().selectedText()!="标题 1"||edit.document()->blockCount()!=4) {
        return 194;
    }
    const auto table=edit.toPlainText();
    const auto tab=[&](int key=Qt::Key_Tab,Qt::KeyboardModifiers mods=Qt::NoModifier) {
        QKeyEvent event(QEvent::KeyPress,key,mods);
        QApplication::sendEvent(&edit,&event);
    };
    tab();
    if (edit.textCursor().selectedText()!="标题 2") {
        return 195;
    }
    tab();
    tab();
    if (edit.textCursor().blockNumber()!=2||edit.textCursor().positionInBlock()!=2) {
        return 196;
    }
    tab(Qt::Key_Backtab,Qt::ShiftModifier);
    if (edit.textCursor().selectedText()!="标题 3") {
        return 197;
    }
    for (int i=0;i<7;++i) {
        tab();
    }
    if (edit.document()->blockCount()!=5||edit.textCursor().blockNumber()!=4||edit.textCursor().positionInBlock()!=2) {
        return 198;
    }
    edit.undo();
    if (edit.toPlainText()!=table) {
        return 199;
    }
    edit.setTextCursor(edit.document()->find("标题 2"));
    tab(Qt::Key_Return,Qt::ControlModifier);
    if (edit.document()->blockCount()!=5||edit.textCursor().blockNumber()!=2||edit.textCursor().positionInBlock()!=5) {
        return 200;
    }
    edit.loadNote(table,true,false);
    edit.setTextCursor(edit.document()->find("标题 3"));
    tab();
    if (edit.textCursor().blockNumber()!=2||edit.textCursor().positionInBlock()!=2) {
        return 221;
    }
    tab(Qt::Key_Backtab,Qt::ShiftModifier);
    if (edit.textCursor().selectedText()!="标题 3") {
        return 222;
    }
    const QString pipeCode="~~~text\n"+table+"\n~~~";
    for (bool raw:{false,true}) {
        edit.loadNote(pipeCode,raw,false);
        edit.setTextCursor(edit.document()->find("标题 3"));
        QKeyEvent event(QEvent::KeyPress,Qt::Key_Tab,Qt::NoModifier,"\t");
        if (TableEditing::navigate(edit,&event)||!press(Qt::Key_T)||edit.toPlainText()!=pipeCode) {
            return 223;
        }
        QApplication::sendEvent(&edit,&event);
        if (!edit.toPlainText().contains('\t')) {
            return 224;
        }
    }

    // 表格的分隔行决定整列对齐。光标留在原行编辑、撤销和重做时也要即时生效。
    const QString grid="| 春 | 夏 |\n| --- | --- |\n| 晴 | 雨 |\n| 东 | 西 |\n| 山 | 水 |\n"
                       "| 秋 | 冬 |\n| :---: | --- |\n| 风 | 雪 |";
    load(grid);
    auto alignment=[&](int index) {
        const auto row=TableEditing::row(edit.document()->findBlockByNumber(index));
        return row?int(row->m_lstAlign.value(0)):-1;
    };
    auto changeDivider=[&](const QString &text) {
        auto cell=QTextCursor(edit.document()->findBlockByNumber(1));
        cell.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
        edit.setTextCursor(cell);
        edit.insertPlainText(text);
    };
    QFile tableLog("ui-table.log");
    if (!tableLog.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 391;
    }
    QTextStream trace(&tableLog);
    auto inspectTable=[&](const QString &step,int expected) {
        bool correct=true;
        trace<<step<<" expected="<<expected<<" actual=";
        for (int index=0;index<8;++index) {
            int column=alignment(index);
            trace<<column<<" ";
            correct=correct&&column==(index<5?expected:int(Qt::AlignHCenter));
        }
        trace<<Qt::endl;
        return correct;
    };
    bool tableOk=inspectTable("start",Qt::AlignLeft);
    changeDivider("| ---: | --- |");
    tableOk=inspectTable("changed",Qt::AlignRight)&&tableOk;
    edit.moveCursor(QTextCursor::End);
    tableOk=inspectTable("leave",Qt::AlignRight)&&tableOk;
    edit.undo();
    tableOk=inspectTable("undo",Qt::AlignLeft)&&tableOk;
    edit.redo();
    tableOk=inspectTable("redo",Qt::AlignRight)&&tableOk;
    changeDivider("| -- | --- |");
    tableOk=inspectTable("invalid",-1)&&tableOk;
    changeDivider("| :---: | --- |");
    tableOk=inspectTable("repair",Qt::AlignHCenter)&&tableOk;
    trace<<"consistent="<<tableOk<<Qt::endl;
    if (!tableOk) {
        return 392;
    }

    const QString tsv="项目\t进度\n排版\t完成\n导出\t待确认";
    load(tsv);
    edit.selectAll();
    if (!press(Qt::Key_T)||edit.toPlainText()!="| 项目 | 进度 |\n| --- | --- |\n| 排版 | 完成 |\n| 导出 | 待确认 |") {
        return 201;
    }
    edit.undo();
    if (edit.toPlainText()!=tsv) {
        return 202;
    }
    load("甲\n乙");
    edit.selectAll();
    if (!press(Qt::Key_BracketLeft,both)||edit.toPlainText()!="1. 甲\n2. 乙"||
        !press(Qt::Key_BracketRight,both)||edit.toPlainText()!="- 甲\n- 乙"||
        !press(Qt::Key_X,both)||edit.toPlainText()!="- [ ] 甲\n- [ ] 乙"||
        !press(Qt::Key_X,both)||edit.toPlainText()!="甲\n乙") {
        return 203;
    }
    load("示例");
    edit.selectAll();
    if (!press(Qt::Key_B)||edit.toPlainText()!="**示例**"||!press(Qt::Key_B)||edit.toPlainText()!="示例"||
        !press(Qt::Key_K)||edit.textCursor().selectedText()!="https://"||edit.toPlainText()!="[示例](https://)") {
        return 204;
    }
    load("文本");
    edit.selectAll();
    if (!press(Qt::Key_5,Qt::AltModifier|Qt::ShiftModifier)||edit.toPlainText()!="~~文本~~"||
        !press(Qt::Key_5,Qt::AltModifier|Qt::ShiftModifier)||!press(Qt::Key_I)||edit.toPlainText()!="*文本*"||
        !press(Qt::Key_I)||!press(Qt::Key_QuoteLeft,both)||edit.toPlainText()!=QChar(96)+QString("文本")+QChar(96)) {
        return 211;
    }
    load("# 春日观测笔记\n\n## 数据清理\n\n~~~python\nsamples = [2, 4, 7, 3]\ntotal = sum(samples)\n~~~\n\n## 观察记录\n\n点按表格中的单元格即可修改。\n\n地点\t时段\t记录\n松林\t清晨\t薄雾\n溪边\t午后\t晴朗\n\n- [x] 整理观测数据\n- [ ] 补充照片");
    auto sample=edit.document()->find("地点");
    sample.setPosition(edit.document()->find("晴朗").selectionEnd(),QTextCursor::KeepAnchor);
    edit.setTextCursor(sample);
    if (!press(Qt::Key_T)) {
        return 212;
    }
    edit.moveCursor(QTextCursor::Start);
    edit.moveCursor(QTextCursor::Down);
    DrainEvents(210);
    if (!window.grab().save("review-editing.png")) {
        return 213;
    }
    const auto cell=edit.document()->find("清晨").block();
    const auto box=edit.document()->documentLayout()->blockBoundingRect(cell);
    const auto click=box.center()-QPointF(0,edit.verticalScrollBar()->value());
    QMouseEvent mouse(QEvent::MouseButtonPress,click,edit.viewport()->mapToGlobal(click),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(edit.viewport(),&mouse);
    if (edit.textCursor().selectedText()!="清晨") {
        return 218;
    }
    // 中文组词时保留输入法对按键的处理权。
    load("正文");
    QInputMethodEvent composition("pin",{});
    QApplication::sendEvent(&edit,&composition);
    if (press(Qt::Key_T)||press(Qt::Key_2)||edit.toPlainText()!="正文") {
        return 205;
    }
    QInputMethodEvent cancel;
    QApplication::sendEvent(&edit,&cancel);
    QLineEdit input(&window);
    input.show();
    input.setFocus();
    if (!input.hasFocus()||press(Qt::Key_1)||press(Qt::Key_T)||press(Qt::Key_K,both)||edit.toPlainText()!="正文") {
        return 206;
    }
    edit.setFocus();
    return checkCodeSpacing(edit.m_pSyntax->m_objTheme);
}
