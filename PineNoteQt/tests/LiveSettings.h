#pragma once

// 通过主窗口的真实入口提交草稿，覆盖设置窗口收起、销毁和整窗换肤之后的状态。
inline int checkLiveSettings(Window &window,Paper &edit) {
    QAction *settings=nullptr;
    QAction *source=nullptr;
    for (auto action:window.findChildren<QAction*>()) {
        if (action->text()=="设置") {
            settings=action;
        } else if (action->text()=="源码 / 高亮") {
            source=action;
        }
    }
    auto outline=window.findChild<QTreeWidget*>();
    if (!settings||!source||!outline) {
        return 311;
    }
    settings->trigger();
    auto draft=window.findChild<QSpinBox*>("margin");
    if (!draft||!draft->isVisible()||QApplication::activeModalWidget()) {
        return 489;
    }
    const int oldMargin=Preferences::Load().m_nMargin;
    draft->setValue(oldMargin==75?85:75);
    const int changed=draft->value();
    auto popup=dynamic_cast<OptionsDialog*>(draft->window());
    QPushButton probe(&window);
    probe.setCheckable(true);
    probe.show();
    const QPoint point(3,3);
    QMouseEvent press(QEvent::MouseButtonPress,point,probe.mapToGlobal(point),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(&probe,&press);
    QMouseEvent release(QEvent::MouseButtonRelease,point,probe.mapToGlobal(point),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(&probe,&release);
    probe.hide();
    if (!popup||popup->isVisible()||!probe.isChecked()||Preferences::Load().m_nMargin!=oldMargin) {
        return 490;
    }
    settings->trigger();
    if (!popup->isVisible()||draft->value()!=changed) {
        return 491;
    }
    popup->reject();
    DrainEvents(20);
    QFile report("ui-settings.log");
    if (!report.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 312;
    }
    const auto original=Preferences::Load();
    const auto sample=QString("# 溪谷\n## 早晨\n松林里有一条小路。今天我们沿溪流前行，记录晨雾和树影。\n\n~~~cpp\nint width = 12;\n~~~\n\n").repeated(250);
    edit.loadNote(sample,false,false);
    auto doc=edit.document();
    auto cursor=doc->find("树影");
    cursor.clearSelection();
    cursor.insertText("。");
    cursor=doc->find("小路");
    cursor.setPosition(cursor.selectionEnd());
    cursor.setPosition(cursor.position()-2,QTextCursor::KeepAnchor);
    edit.setTextCursor(cursor);
    DrainEvents(240);
    if (!outline->isVisible()||outline->topLevelItemCount()!=250) {
        return 313;
    }
    auto first=outline->topLevelItem(0);
    first->setExpanded(false);
    first->setData(0,Qt::UserRole+5,"keep");
    const auto steps=doc->availableUndoSteps();
    auto scroll=edit.verticalScrollBar();
    doc->size();
    scroll->setValue(scroll->maximum()/2);
    const auto start=edit.readingPosition();
    auto open=[&](bool save,bool restore,int sourceField=-1) {
        int result=314;
        QTimer timer;
        timer.setSingleShot(true);
        QElapsedTimer apply;
        QObject::connect(&timer,&QTimer::timeout,&window,[&] {
            OptionsDialog *dialog=nullptr;
            for (auto widget:QApplication::topLevelWidgets()) {
                if (auto current=dynamic_cast<OptionsDialog*>(widget);current&&current->isVisible()) {
                    dialog=current;
                    break;
                }
            }
            if (!dialog) {
                if (auto modal=qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    modal->reject();
                }
                return;
            }
            auto list=dialog->findChild<QListWidget*>("settingsNav");
            auto margin=dialog->findChild<QSpinBox*>("margin");
            auto accept=dialog->findChild<QPushButton*>("primary");
            if (!list||!margin||!accept) {
                dialog->reject();
                return;
            }
            for (auto button:dialog->findChildren<QToolButton*>("themeChoice")) {
                if (button->text()==(restore?edit.m_pSyntax->m_objTheme.m_lstNames.value(original.m_nTheme):QString("暮色"))) {
                    button->click();
                }
            }
            margin->setValue(restore?original.m_nMargin:65);
            list->setCurrentRow(1);
            auto body=dialog->findChild<QComboBox*>("bodyFont");
            if (!body||!dialog->findChild<QSpinBox*>("typeSize8")) {
                dialog->reject();
                return;
            }
            if (sourceField>=0) {
                auto control=dialog->findChild<QSpinBox*>("typeSize"+QString::number(sourceField));
                control->setValue(sourceField==0?34:18);
            } else if (restore) {
                dialog->findChild<QPushButton*>("resetTypography")->click();
            } else {
                const int font=body->findData("SimSun");
                body->setCurrentIndex(font>0?font:1);
                dialog->findChild<QSpinBox*>("typeSize7")->setValue(17);
                dialog->findChild<QSpinBox*>("typeSize6")->setValue(16);
                dialog->findChild<QSpinBox*>("typeSize8")->setValue(145);
            }
            if (edit.m_pSyntax->sizes[7]!=((restore||sourceField>=0)?17:original.sizes[7])) {
                result=315;
                dialog->reject();
                return;
            }
            apply.start();
            if (save) {
                accept->click();
            } else {
                dialog->reject();
            }
            result=dialog->result()==(save?QDialog::Accepted:QDialog::Rejected)?0:316;
            if (dialog->isVisible()) {
                dialog->reject();
            }
        });
        settings->trigger();
        timer.start(0);
        DrainEvents(30);
        if (apply.isValid()) {
            const auto saved=apply.elapsed();
            edit.viewport()->grab();
            const auto shown=apply.elapsed();
            doc->size();
            report.write(QString("save=%1 restore=%2 apply=%3 ms drawn=%4 ms all=%5 ms\n")
                .arg(save).arg(restore).arg(saved).arg(shown).arg(apply.elapsed()).toUtf8());
        }
        DrainEvents(210);
        return result;
    };
    if (auto issue=open(false,false)) {
        return issue;
    }
    if (Preferences::Load().sizes!=original.sizes||edit.m_pSyntax->faces!=original.faces||
        qAbs(edit.cursorRect(start.first).top()-start.top)>2) {
        return 317;
    }
    if (auto issue=open(true,false)) {
        return issue;
    }
    auto saved=Preferences::Load();
    const auto font=doc->defaultFont();
    auto distance=[&](const Paper::ReadingPosition &anchor) {
        return qAbs(edit.cursorRect(anchor.first).top()-anchor.top);
    };
    auto sameOutline=[&] {
        auto item=outline->topLevelItem(0);
        return item&&item->data(0,Qt::UserRole+5).toString()=="keep";
    };
    report.write(QString("body=%1 pt offset=%2 treeRetained=%3\n").arg(font.pointSize()).arg(distance(start)).arg(sameOutline()).toUtf8());
    if (saved.faces.body.isEmpty()||saved.m_nTheme!=4||saved.m_nMargin!=65||saved.sizes[8]!=145||
        font.pointSize()!=17||font.families().value(0)!=saved.faces.body||edit.m_pSyntax->faces!=saved.faces) {
        return 318;
    }
    if (distance(start)>2||doc->availableUndoSteps()!=steps||!doc->isModified()||
        edit.textCursor().position()!=cursor.position()||edit.textCursor().anchor()!=cursor.anchor()) {
        return 319;
    }
    if (!sameOutline()||outline->topLevelItem(0)->isExpanded()) {
        return 320;
    }
    auto position=edit.readingPosition();
    source->trigger();
    DrainEvents(25);
    report.write(QString("sourceOffset=%1\n").arg(distance(position)).toUtf8());
    if (distance(position)>2||doc->defaultFont().pointSize()!=16||!edit.m_pSyntax->m_bPlain) {
        return 321;
    }
    const int sourceRevision=doc->revision();
    if (auto issue=open(true,false,0)) {
        return issue;
    }
    report.write(QString("headingWhilePlain revisionDelta=%1 offset=%2\n")
        .arg(doc->revision()-sourceRevision).arg(distance(position)).toUtf8());
    if (doc->revision()!=sourceRevision||doc->defaultFont().pointSize()!=16||distance(position)>2||
        edit.m_pSyntax->sizes[0]!=34||Preferences::Load().sizes[0]!=34) {
        return 355;
    }
    if (auto issue=open(true,false,6)) {
        return issue;
    }
    if (doc->revision()!=sourceRevision||doc->defaultFont().pointSize()!=18||distance(position)>2||doc->availableUndoSteps()!=steps||
        !edit.m_pSyntax->m_bPlain||edit.textCursor().selectedText()!=cursor.selectedText()) {
        return 356;
    }
    source->trigger();
    DrainEvents(25);
    if (distance(position)>2||doc->defaultFont().pointSize()!=17||edit.m_pSyntax->m_bPlain) {
        return 322;
    }
    if (auto issue=open(true,true)) {
        return issue;
    }
    if (Preferences::Load().sizes!=original.sizes||edit.m_pSyntax->faces!=original.faces||
        doc->defaultFont().pointSize()!=original.sizes[7]) {
        return 323;
    }
    edit.undo();
    if (edit.toPlainText()!=sample||doc->isModified()) {
        return 324;
    }
    return 0;
}
