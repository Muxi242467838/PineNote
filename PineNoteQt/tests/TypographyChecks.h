#pragma once

inline int checkCompactSettings(QWidget &parent,Theme &theme) {
    auto saved=Preferences::Load();
    OptionsDialog dialog(saved,theme,&parent);
    dialog.setAttribute(Qt::WA_DontShowOnScreen);
    dialog.resize(724,486);
    dialog.show();
    QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(dialog.windowHandle());
    auto nav=dialog.findChild<QListWidget*>("settingsNav");
    nav->setCurrentRow(1);
    DrainEvents(30);
    auto body=dialog.findChild<QComboBox*>("bodyFont");
    auto list=dialog.findChild<QStackedWidget*>();
    auto scroll=list?qobject_cast<QScrollArea*>(list->currentWidget()):nullptr;
    auto h1=dialog.findChild<QSpinBox*>("typeSize0");
    if (!body||!scroll||!h1||!dialog.grab().save("review-type-small.png")) {
        return 269;
    }
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    DrainEvents(8);
    dialog.grab().save("review-type-small-bottom.png");
    h1->setValue(63);
    body->setCurrentIndex(1);
    nav->setCurrentRow(0);
    DrainEvents(8);
    dialog.grab().save("review-settings-small.png");
    nav->setCurrentRow(1);
    if (body->currentIndex()!=1||h1->value()!=63) {
        return 270;
    }
    nav->setCurrentRow(3);
    dialog.resize(638,448);
    DrainEvents(28);
    auto shortcutList=dialog.findChild<QScrollArea*>("shortcutScroll");
    auto first=dialog.findChild<QKeySequenceEdit*>("shortcut6");
    auto second=dialog.findChild<QKeySequenceEdit*>("shortcut7");
    if (!shortcutList||!first||!second||!dialog.grab().save("review-keys-compact.png")) {
        return 338;
    }
    if (dialog.width()>638||shortcutList->horizontalScrollBar()->maximum()||
        first->mapTo(shortcutList->viewport(),QPoint()).y()>=second->mapTo(shortcutList->viewport(),QPoint()).y()) {
        return 339;
    }
    for (auto box:shortcutList->findChildren<QKeySequenceEdit*>()) {
        auto name=box->parentWidget()->findChild<QLabel*>();
        if (!name||name->width()<name->fontMetrics().horizontalAdvance(name->text())||
            box->mapTo(shortcutList->viewport(),QPoint(box->width(),0)).x()>shortcutList->viewport()->width()) {
            return 340;
        }
    }
    auto hint=dialog.findChild<QLabel*>("shortcutHint");
    auto find=dialog.findChild<QLineEdit*>("shortcutSearch");
    auto restore=dialog.findChild<QPushButton*>("shortcutReset");
    auto save=dialog.findChild<QPushButton*>("primary");
    if (!hint||!find||!restore||!save) {
        return 341;
    }
    second->setKeySequence(first->keySequence());
    DrainEvents(8);
    if (!hint->text().contains("一级标题")||!hint->text().contains("二级标题")||
        first->accessibleDescription().isEmpty()||second->accessibleDescription().isEmpty()||
        !first->findChild<QLineEdit*>()->property("issue").toBool()||!dialog.grab().save("review-key-warning.png")) {
        return 342;
    }
    first->setKeySequence(QKeySequence("Ctrl+C"));
    if (!hint->text().contains("系统编辑键")||!second->accessibleDescription().isEmpty()) {
        return 343;
    }
    restore->click();
    if (hint->property("issue").toBool()||!first->accessibleDescription().isEmpty()||
        second->keySequence()!=QKeySequence("Ctrl+2")) {
        return 344;
    }
    find->setText("一级标题");
    first->setKeySequence(second->keySequence());
    nav->setCurrentRow(0);
    save->click();
    DrainEvents(12);
    if (!dialog.isVisible()||!first->hasFocus()||nav->currentRow()!=3||!find->text().isEmpty()||
        !second->isVisible()||Preferences::Load().m_lstKeys!=saved.m_lstKeys) {
        return 345;
    }
    first->setKeySequence(QKeySequence("Ctrl+1"));
    dialog.resize(916,590);
    DrainEvents(20);
    if (hint->property("issue").toBool()||first->mapTo(shortcutList->viewport(),QPoint()).y()!=
        second->mapTo(shortcutList->viewport(),QPoint()).y()||shortcutList->horizontalScrollBar()->maximum()) {
        return 346;
    }
    body->setCurrentIndex(0);
    dialog.resize(616,382);
    QFile compactLog("ui-compact.log");
    if (!compactLog.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 347;
    }
    QTextStream compact(&compactLog);
    for (int n:{0,1,2,3,4}) {
        nav->setCurrentRow(n);
        DrainEvents(12);
        auto area=n==3?shortcutList:qobject_cast<QScrollArea*>(list->currentWidget());
        if (!area) {
            return 348;
        }
        compact<<n<<" size="<<dialog.width()<<"x"<<dialog.height()<<" viewport="<<area->viewport()->width()
               <<" horizontal="<<area->horizontalScrollBar()->maximum()<<" vertical="<<area->verticalScrollBar()->maximum()<<Qt::endl;
        if (dialog.width()>616||area->horizontalScrollBar()->maximum()>0) {
            return 351;
        }
        if (n==1&&body->width()<body->fontMetrics().horizontalAdvance(body->currentText())+40) {
            return 352;
        }
        for (auto item:area->findChildren<QPushButton*>("prefToggle")) {
            compact<<item->text()<<" "<<item->width()<<"x"<<item->height()<<" need="<<item->heightForWidth(item->width())<<Qt::endl;
            if (item->height()<item->heightForWidth(item->width())) {
                return 353;
            }
        }
        area->verticalScrollBar()->setValue(0);
        if (!dialog.grab().save(QString("review-narrow-%1.png").arg(n))) {
            return 354;
        }
    }
    dialog.reject();
    if (Preferences::Load().faces!=saved.faces||Preferences::Load().sizes!=saved.sizes) {
        return 271;
    }
    return 0;
}

inline int checkReadingPosition(Theme &theme,const EditorFonts &faces) {
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(610,406);
    edit.show();
    const auto sample=QString("## 出发\n山间来信。沿着小路向前，听远处的风吹过松林。\n").repeated(300);
    edit.loadNote(sample,false,false);
    edit.insertPlainText("序");
    auto selection=edit.document()->find("来信");
    edit.setTextCursor(selection);
    auto doc=edit.document();
    const auto undo=doc->availableUndoSteps();
    auto bar=edit.verticalScrollBar();
    doc->size();
    for (int step=0;step<3;++step) {
        bar->setValue(bar->maximum()*step/2);
        const auto ref=edit.readingPosition();
        edit.m_pSyntax->faces=faces;
        edit.m_pSyntax->sizes[7]=13+step*4;
        edit.m_pSyntax->sizes[8]=110+step*25;
        edit.Mode(false,false);
        edit.applyLeading();
        edit.restoreReadingPosition(ref);
        DrainEvents(12);
        if ((step==0&&bar->value()!=0)||(step==2&&bar->value()!=bar->maximum())||
            (step==1&&qAbs(edit.cursorRect(ref.first).top()-ref.top)>2)) {
            return 248+step;
        }
        if (edit.textCursor().selectedText()!="来信"||doc->availableUndoSteps()!=undo||!doc->isModified()) {
            return 251;
        }
    }
    edit.undo();
    if (edit.toPlainText()!=sample) {
        return 252;
    }
    edit.Mode(true,false);
    if (doc->defaultFont().families().first()!=faces.code) {
        return 253;
    }
    return 0;
}

inline int checkFontSearch(QComboBox &box,const Theme &theme) {
    const int initial=box.currentIndex();
    const QPoint point=box.rect().center();
    QMouseEvent down(QEvent::MouseButtonPress,point,box.mapToGlobal(point),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(&box,&down);
    QMouseEvent up(QEvent::MouseButtonRelease,point,box.mapToGlobal(point),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(&box,&up);
    DrainEvents(10);
    auto search=box.findChild<QLineEdit*>("fontSearch");
    auto results=box.findChild<QListView*>("fontList");
    auto popup=box.findChild<QFrame*>("fontPicker");
    if (!search||!results||!popup||!popup->isVisible()||results->model()->rowCount()!=box.count()||
        !popup->grab().save("review-font-list.png")) {
        return 278;
    }
    const auto surface=popup->grab().toImage();
    if (surface.pixelColor(5,surface.height()/2).rgb()!=theme.m_clrPaper.rgb()) {
        return 287;
    }
    auto press=[&](Qt::Key key) {
        QKeyEvent event(QEvent::KeyPress,key,Qt::NoModifier);
        QApplication::sendEvent(search,&event);
    };
    search->setText("PineNote Missing Font 7");
    press(Qt::Key_Return);
    if (!popup->isVisible()||!results->isHidden()||box.currentIndex()!=initial) {
        return 279;
    }
    search->clear();
    press(Qt::Key_Down);
    const auto expected=results->currentIndex().data(Qt::UserRole).toString();
    if (expected.isEmpty()||box.currentIndex()!=initial) {
        return 280;
    }
    press(Qt::Key_Escape);
    if (popup->isVisible()||box.currentIndex()!=initial) {
        return 281;
    }
    QKeyEvent toggle(QEvent::KeyPress,Qt::Key_Space,Qt::NoModifier);
    QApplication::sendEvent(&box,&toggle);
    auto family=box.itemData(1).toString();
    search->setText(family.toLower().remove(' '));
    if (!results->model()->rowCount()||!results->isVisible()) {
        return 282;
    }
    search->clear();
    QInputMethodEvent pending("song",{});
    QApplication::sendEvent(search,&pending);
    QInputMethodEvent commit;
    commit.setCommitString("宋");
    QApplication::sendEvent(search,&commit);
    if (!search->text().contains("宋")) {
        return 283;
    }
    if (box.findData("SimSun")>0&&results->model()->rowCount()==0) {
        return 284;
    }
    search->clear();
    press(Qt::Key_Down);
    press(Qt::Key_Return);
    if (popup->isVisible()||box.currentData().toString()!=expected) {
        return 285;
    }
    box.setCurrentIndex(initial);
    return 0;
}

inline int checkTypography(OptionsDialog &dialog,EditorFonts &selection) {
    auto body=dialog.findChild<QComboBox*>("bodyFont");
    auto title=dialog.findChild<QComboBox*>("titleFont");
    auto code=dialog.findChild<QComboBox*>("codeFont");
    auto h6=dialog.findChild<QSpinBox*>("typeSize5");
    auto reset=dialog.findChild<QPushButton*>("resetTypography");
    auto preview=dynamic_cast<Paper*>(dialog.findChild<QTextEdit*>("typePreview"));
    if (!body||!title||!code||!reset||!preview||!h6||body->count()<2||code->count()<2||
        !preview->isReadOnly()||preview->document()->defaultFont().pointSize()!=preview->m_pSyntax->sizes[7]) {
        return 254;
    }
    if (auto issue=checkFontSearch(*body,preview->m_pSyntax->m_objTheme)) {
        return issue;
    }
    for (int i=1;i<code->count();++i) {
        if (!QFontDatabase::isFixedPitch(code->itemData(i).toString())) {
            return 255;
        }
    }
    auto choose=[](QComboBox *box,const QStringList &preferred) {
        for (const auto &name:preferred) {
            auto index=box->findData(name);
            if (index>=1) {
                box->setCurrentIndex(index);
                return;
            }
        }
        box->setCurrentIndex(1);
    };
    choose(body,{"SimSun","宋体","DengXian","等线"});
    choose(title,{"KaiTi","楷体","SimHei","黑体"});
    choose(code,{"Cascadia Mono","Courier New","Consolas"});
    h6->setValue(19);
    DrainEvents(42);
    selection={body->currentData().toString(),title->currentData().toString(),code->currentData().toString()};
    auto doc=preview->document();
    if (preview->m_pSyntax->faces!=selection||doc->defaultFont().families().first()!=selection.body||
        !doc->begin().text().startsWith("###### ")||!dialog.grab().save("review-type-custom.png")) {
        return 256;
    }
    auto matches=[&](const QString &text,const QString &family,int size) {
        const auto cursor=doc->find(text);
        if (!cursor.isNull()) {
            for (const auto &part:cursor.block().layout()->formats()) {
                const auto fonts=part.format.property(QTextFormat::FontFamilies).toStringList();
                if (fonts.value(0)==family&&part.format.fontPointSize()==size) {
                    return true;
                }
            }
        }
        return false;
    };
    if (!matches("山间",selection.title,19)||!matches("light",selection.code,preview->m_pSyntax->sizes[6])) {
        return 257;
    }
    auto invalid=QJsonObject{{"body","@invalid"},{"title",QString(150,'*')},{"code","NO SUCH FONT PineNote"}};
    if (EditorFonts::fromJson(invalid)!=EditorFonts{}||EditorFonts::fromJson({})!=EditorFonts{}||
        EditorFonts::fromJson(selection.toJson())!=selection) {
        return 258;
    }
    QTemporaryDir folder;
    QString error;
    NoteExport note(preview->m_pSyntax->m_objTheme,*preview);
    const auto word=folder.filePath("test.docx");
    if (!folder.isValid()||!note.write(word,error)||!note.write(folder.filePath("test.pdf"),error)||
        note.picture(error).isNull()) {
        return 259;
    }
    QZipReader zip(word);
    const auto xml=zip.fileData("word/document.xml");
    for (const auto &name:{selection.body,selection.title,selection.code}) {
        if (name.isEmpty()||!xml.contains(name.toHtmlEscaped().toUtf8())) {
            return 260;
        }
    }
    auto fontSize=dialog.findChild<QSpinBox*>("typeSize7");
    auto monoSize=dialog.findChild<QSpinBox*>("typeSize6");
    auto focus=dialog.findChild<QLabel*>("sampleFocus");
    if (!fontSize||!monoSize||!focus) {
        return 331;
    }
    fontSize->setValue(36);
    monoSize->setValue(24);
    DrainEvents(45);
    auto locate=[&](const QString &sample) {
        auto caret=doc->find(sample);
        caret.setPosition(caret.selectionStart());
        return preview->cursorRect(caret).intersects(preview->viewport()->rect());
    };
    if (!focus->text().contains("代码块")||!locate("int light")||!dialog.grab().save("review-type-code.png")) {
        return 332;
    }
    fontSize->setValue(42);
    DrainEvents(45);
    if (!focus->text().contains("正文")||!locate("清晨")) {
        return 333;
    }
    h6->setValue(64);
    DrainEvents(45);
    if (!focus->text().contains("H6")||!locate("山间")||preview->verticalScrollBar()->value()!=0) {
        return 334;
    }
    reset->click();
    if (preview->m_pSyntax->faces!=EditorFonts{}||preview->m_pSyntax->sizes!=Preferences().sizes||
        body->currentIndex()!=0||title->currentIndex()!=0||code->currentIndex()!=0) {
        return 261;
    }
    body->setCurrentIndex(body->findData(selection.body));
    code->setCurrentIndex(code->findData(selection.code));
    DrainEvents(40);
    if (preview->m_pSyntax->faces.families(false,true).first()!=selection.body) {
        return 262;
    }
    title->setCurrentIndex(title->findData(selection.title));
    return checkReadingPosition(preview->m_pSyntax->m_objTheme,selection);
}
