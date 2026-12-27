#pragma once

inline int checkComposition(Theme &theme) {
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(600,500);
    edit.show();
    auto document=edit.document();
    auto layout=document->documentLayout();
    int typed=0;
    edit.m_fnTyped=[&](int n){typed+=n;};
    auto preedit=[&](const QString &text) {
        QTextCharFormat style;
        style.setFontUnderline(true);
        const int length=int(text.size());
        QInputMethodEvent input(text,{{QInputMethodEvent::TextFormat,0,length,style},
                                      {QInputMethodEvent::Cursor,length,1,QVariant()}});
        QApplication::sendEvent(&edit,&input);
    };
    auto commit=[&](const QString &text,int first=0,int count=0) {
        QInputMethodEvent event;
        event.setCommitString(text,first,count);
        QApplication::sendEvent(&edit,&event);
    };

    const auto keys=QStringLiteral("zhongwen");
    const QString sample="## 清晨\n\n记录今天的天气。\n\n~~~cpp\nint count = 10;\n~~~\n\n- [ ] 完成";
    for (bool source:{false,true}) {
        edit.loadNote(sample,source,false);
        auto cursor=document->find("记录");
        cursor.clearSelection();
        edit.setTextCursor(cursor);
        const auto code=document->findBlockByNumber(5);
        const auto active=cursor.block();
        const auto area=layout->blockBoundingRect(code).toAlignedRect().adjusted(1,1,-1,-1);
        if (!edit.viewport()->rect().contains(area)) {
            return 298;
        }
        const auto image=edit.viewport()->grab(area).toImage();
        const auto height=layout->blockBoundingRect(active).height();
        const auto undo=document->availableUndoSteps();
        const auto atStart=typed;
        for (int i=1;i<=keys.size();++i) {
            preedit(keys.left(i));
            if (!edit.m_bComposing||active.layout()->preeditAreaText()!=keys.left(i)||edit.toPlainText()!=sample||
                document->availableUndoSteps()!=undo||typed!=atStart||document->isModified()) {
                return 299;
            }
            if (edit.viewport()->grab(area).toImage()!=image) {
                return 300;
            }
        }
        // 拼音换行必须允许后面的代码整体下移，取消后再恢复。
        preedit(keys.repeated(12));
        if (layout->blockBoundingRect(active).height()<=height||layout->blockBoundingRect(code).top()<=area.top()) {
            return 301;
        }
        commit({});
        if (edit.m_bComposing||layout->blockBoundingRect(active).height()!=height||edit.viewport()->grab(area).toImage()!=image||
            typed!=atStart||document->isModified()) {
            return 302;
        }
        preedit(keys);
        commit("中文");
        if (typed!=atStart+2||edit.m_bComposing||!edit.toPlainText().contains("记录中文今天")) {
            return 303;
        }
        edit.undo();
        if (edit.toPlainText()!=sample||document->isModified()) {
            return 304;
        }
    }
    // 中文上屏与新一段候选可能在同一个输入事件里到达。
    edit.loadNote("甲乙丙",false,false);
    auto cursor=edit.textCursor();
    cursor.setPosition(1);
    edit.setTextCursor(cursor);
    const auto before=typed;
    preedit("ni");
    QInputMethodEvent chain("hao",{});
    chain.setCommitString("你");
    QApplication::sendEvent(&edit,&chain);
    if (!edit.m_bComposing||edit.toPlainText()!="甲你乙丙"||typed!=before+1) {
        return 305;
    }
    commit("好");
    if (edit.m_bComposing||edit.toPlainText()!="甲你好乙丙"||typed!=before+2) {
        return 306;
    }
    commit("新",-2,2);
    if (edit.toPlainText()!="甲新乙丙"||typed!=before+3) {
        return 307;
    }
    edit.setTextCursor(document->find("新乙"));
    preedit("liang");
    commit("两");
    if (edit.toPlainText()!="甲两丙"||typed!=before+4) {
        return 308;
    }
    QInputMethodEvent select({},{{QInputMethodEvent::Selection,1,1,QVariant()}});
    QApplication::sendEvent(&edit,&select);
    if (edit.textCursor().selectedText()!="两") {
        return 309;
    }

    for (auto line:QStringList{"## 山间来信","**山间来信**","~~~cpp\nint name = 0;\n~~~","- [ ] 写作"}) {
        edit.loadNote(line,false,false);
        auto caret=edit.textCursor();
        caret.setPosition(line.contains("cpp")?line.indexOf("name"):line.size()-2);
        edit.setTextCursor(caret);
        auto block=caret.block();
        edit.viewport()->grab();
        auto original=block.layout()->formats();
        preedit("song");
        commit({});
        if (edit.toPlainText()!=line||block.layout()->formats()!=original) {
            return 310;
        }
    }
    const QString blankSample="正文\n~~~cpp\n\nint a;\n~~~";
    edit.m_pSyntax->sizes[7]=26;
    edit.m_pSyntax->sizes[6]=11;
    edit.loadNote(blankSample,false,false);
    const auto blank=document->findBlockByNumber(2);
    edit.setTextCursor(QTextCursor(blank));
    const auto base=layout->blockBoundingRect(blank.next()).top();
    const auto atStart=typed;
    preedit("zhong");
    if (blank.layout()->preeditAreaText()!="zhong"||edit.toPlainText()!=blankSample||typed!=atStart) {
        return 368;
    }
    commit({});
    if (document->isModified()||qAbs(layout->blockBoundingRect(blank.next()).top()-base)>1) {
        return 369;
    }
    preedit("zhong");
    commit("中");
    if (blank.text()!="中"||typed!=atStart+1||edit.m_bComposing) {
        return 370;
    }
    edit.undo();
    if (edit.toPlainText()!=blankSample||blank.charFormat().fontPointSize()!=11||document->isModified()) {
        return 371;
    }
    return 0;
}
