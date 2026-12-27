#pragma once

// 同一份纯文本分别交给增量布局和 Qt 原生布局，比较实际光标、换行、选择和文档高度。
inline int checkSourceLayout(Theme &theme) {
    Paper edit(theme,nullptr);
    Paper reference(theme,nullptr);
    reference.setReadOnly(true);
    for (auto view:{&edit,&reference}) {
        view->setAttribute(Qt::WA_DontShowOnScreen);
        view->resize(594,424);
        view->show();
        view->setCursorWidth(0);
    }
    auto doc=edit.document();
    auto other=reference.document();
    const QString unit="## 河谷\n松林里有一条小路。穿过草地，走过溪水，天色渐晚。"
        "清晨的石桥和松影，在纸上写成一段长长的文字。\n~~~cpp\n\tint width = 12;\n~~~\n\n- [ ] 写下今天的天气\n";
    const auto original=unit.repeated(240);
    QFile file("ui-source.log");
    if (!file.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 374;
    }
    QTextStream log(&file);
    edit.loadNote(original,true,false);
    reference.loadNote(original,true,false);
    if (!dynamic_cast<SourceLayout*>(doc->documentLayout())||dynamic_cast<SourceLayout*>(other->documentLayout())) {
        return 375;
    }
    auto geometry=[&](QString name) {
        auto layout=doc->documentLayout();
        auto native=other->documentLayout();
        native->documentSize();
        layout->blockBoundingRect(doc->lastBlock());
        DrainEvents(22);
        const auto height=layout->documentSize().height();
        const auto expected=native->documentSize().height();
        log<<name<<" h="<<height<<" native="<<expected<<" scroll="<<edit.verticalScrollBar()->maximum()
           <<" reference="<<reference.verticalScrollBar()->maximum()<<Qt::endl;
        if (doc->toPlainText()!=other->toPlainText()||doc->blockCount()!=other->blockCount()) {
            return 376;
        }
        for (int i:{0,1,2,3,6,7,8,376,904,doc->blockCount()-1}) {
            auto a=doc->findBlockByNumber(i);
            auto b=other->findBlockByNumber(i);
            auto rect=edit.cursorRect(QTextCursor(a)).translated(0,edit.verticalScrollBar()->value());
            auto raw=reference.cursorRect(QTextCursor(b)).translated(0,reference.verticalScrollBar()->value());
            const auto diff=rect.topLeft()-raw.topLeft();
            if (diff.manhattanLength()>1||a.layout()->lineCount()!=b.layout()->lineCount()||rect.height()!=raw.height()) {
                log<<"block="<<i<<" xy="<<rect.x()<<","<<rect.y()<<" vs "<<raw.x()<<","<<raw.y()
                   <<" lines="<<a.layout()->lineCount()<<","<<b.layout()->lineCount()<<Qt::endl;
                return 377;
            }
            if (a.length()>1) {
                QTextCursor cursor(a);
                cursor.setPosition(a.position()+a.length()/2);
                edit.setTextCursor(cursor);
                edit.ensureCursorVisible();
                const auto inside=edit.cursorRect().center();
                if (!edit.viewport()->rect().contains(inside)||edit.cursorForPosition(inside).position()!=cursor.position()) {
                    log<<"hit="<<i<<" pos="<<cursor.position()<<" reported="<<edit.cursorForPosition(inside).position()
                       <<" xy="<<inside.x()<<","<<inside.y()<<Qt::endl;
                    return 378;
                }
            }
        }
        return qAbs(height-expected)>2?379:0;
    };
    if (auto issue=geometry("initial")) {
        return issue;
    }
    for (auto view:{&edit,&reference}) {
        view->moveCursor(QTextCursor::Start);
        auto cursor=view->textCursor();
        cursor.setPosition(2);
        cursor.setPosition(81,QTextCursor::KeepAnchor);
        view->setTextCursor(cursor);
        view->verticalScrollBar()->setValue(0);
    }
    DrainEvents(12);
    auto actual=edit.viewport()->grab().toImage();
    auto expected=reference.viewport()->grab().toImage();
    actual.save("review-source-large.png");
    expected.save("review-source-reference.png");
    int different=0;
    if (actual.size()!=expected.size()) {
        return 380;
    }
    for (int y=0;y<actual.height();++y) {
        for (int x=0;x<actual.width();++x) {
            different+=int(actual.pixel(x,y)!=expected.pixel(x,y));
        }
    }
    log<<"selected pixel difference="<<different<<Qt::endl;

    auto replace=[&](int block,int count,const QString &text) {
        for (auto document:{doc,other}) {
            auto cursor=QTextCursor(document->findBlockByNumber(block));
            cursor.setPosition(cursor.position()+count,QTextCursor::KeepAnchor);
            cursor.insertText(text);
        }
    };
    replace(1,13,"早晨\n\n夜晚\n");
    replace(4,67,"转换\n");
    replace(0,0,QString("长句").repeated(82));
    replace(1105,2,"末尾");
    if (auto issue=geometry("mutated")) {
        return issue;
    }
    for (int i=0;i<4;++i) {
        doc->undo();
        other->undo();
    }
    if (auto issue=geometry("undo")) {
        return issue;
    }
    if (doc->toPlainText()!=original||doc->isModified()||doc->isUndoAvailable()) {
        return 381;
    }
    for (auto view:{&edit,&reference}) {
        view->moveCursor(QTextCursor::Start);
        view->resize(443,419);
        view->m_pSyntax->sizes[6]=18;
        view->m_pSyntax->sizes[8]=152;
        view->relayout([&] {
            view->Mode(true,false);
            view->applyLeading();
        });
    }
    if (auto issue=geometry("resize")) {
        return issue;
    }

    edit.moveCursor(QTextCursor::Start);
    edit.setTextCursor(doc->find("松林"));
    auto caret=edit.textCursor();
    caret.clearSelection();
    edit.setTextCursor(caret);
    const auto block=caret.block();
    QInputMethodEvent preedit("zhongwen",{{QInputMethodEvent::Cursor,8,1,QVariant()}});
    QApplication::sendEvent(&edit,&preedit);
    edit.viewport()->grab();
    if (block.layout()->preeditAreaText()!="zhongwen"||doc->isModified()||edit.toPlainText()!=original) {
        return 382;
    }
    QInputMethodEvent commit;
    commit.setCommitString("中文");
    QApplication::sendEvent(&edit,&commit);
    if (!edit.toPlainText().contains("松林中文里")||!block.layout()->preeditAreaText().isEmpty()) {
        return 383;
    }
    edit.Mode(false,false);
    if (dynamic_cast<SourceLayout*>(doc->documentLayout())||!doc->isModified()||!doc->isUndoAvailable()) {
        return 384;
    }
    edit.undo();
    edit.Mode(true,false);
    if (doc->isModified()||edit.toPlainText()!=original) {
        return 385;
    }
    edit.loadNote(QString("短\n").repeated(360)+unit.repeated(213),true,false);
    edit.moveCursor(QTextCursor::End);
    edit.ensureCursorVisible();
    DrainEvents(25);
    log<<"jump y="<<edit.cursorRect().y()<<" page="<<edit.viewport()->height()<<" max="<<edit.verticalScrollBar()->maximum()
       <<" value="<<edit.verticalScrollBar()->value()<<Qt::endl;
    if (!edit.viewport()->rect().intersects(edit.cursorRect().adjusted(-1,0,1,0))) {
        return 386;
    }
    edit.loadNote("简短的正文",false,false);
    if (dynamic_cast<SourceLayout*>(doc->documentLayout())||doc->isModified()||doc->isUndoAvailable()) {
        return 387;
    }
    return 0;
}
