#pragma once

// 固定内容和视口，对比相同机器同一缩放下的中位数，不将耗时当作跨机器硬性阈值。
inline void measureUi(Window &window,Paper &source) {
    QFile file("ui-timing.log");
    if (!file.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return;
    }
    auto measure=[&](const char *name,const auto &work,int count=5) {
        QList<qint64> cost;
        for (int i=-1;i<count;++i) {
            QElapsedTimer clock;
            clock.start();
            work();
            const auto duration=clock.nsecsElapsed()/1000;
            if (i>=0) {
                cost.append(duration);
            }
        }
        std::sort(cost.begin(),cost.end());
        file.write(QByteArray(name)+" "+QByteArray::number(cost[count/2])+" us\n");
    };
    const auto prefs=Preferences::Load();
    auto &theme=source.m_pSyntax->m_objTheme;
    measure("settings_open",[&] {
        OptionsDialog dialog(prefs,theme,&window);
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        dialog.grab();
    });
    measure("settings_with_type",[&] {
        OptionsDialog dialog(prefs,theme,&window);
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        dialog.findChild<QListWidget*>("settingsNav")->setCurrentRow(1);
        dialog.grab();
    },3);
    {
        OptionsDialog dialog(prefs,theme,&window);
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        dialog.show();
        auto nav=dialog.findChild<QListWidget*>("settingsNav");
        auto cycle=[&] {
            for (int page:{1,2,3,4,0}) {
                nav->setCurrentRow(page);
                dialog.grab();
            }
        };
        measure("settings_cycle",cycle);
        dialog.resize(794,546);
        measure("settings_cycle_794",cycle);
    }
    Paper edit(theme,nullptr);
    edit.setAttribute(Qt::WA_DontShowOnScreen);
    edit.resize(820,600);
    edit.show();
    const QString unit="## 章节\n在松林里散步，写下清晨收集的灵感。\n这条笔记有 **强调文字** 和一个链接 [示例](#demo)。\n~~~cpp\nint sample(int i) {\n    return i * 42;\n}\n~~~\n- [ ] 整理笔记\n\n";
    const auto text=unit.repeated(100);
    edit.loadNote(unit.repeated(2000),true,false);
    edit.document()->size();
    measure("source_insert_20",[&] {
        for (int i=0;i<20;++i) {
            edit.insertPlainText("你");
            edit.undo();
        }
    },3);
    auto typeLetters=[&] {
        for (int i=0;i<20;++i) {
            edit.insertPlainText("字");
        }
    };
    measure("source_type_start_20",typeLetters,3);
    edit.moveCursor(QTextCursor::End);
    measure("source_type_end_20",typeLetters,3);
    edit.moveCursor(QTextCursor::Start);
    edit.document()->size();
    measure("source_heading_20000",[&] {
        edit.m_pSyntax->sizes[0]=edit.m_pSyntax->sizes[0]==25?31:25;
        edit.Mode(true,false);
        edit.document()->size();
    },3);

    // 模拟在没有手动换行的长段落开头拖选，固定相同的视口和取样范围。
    edit.loadNote(QString("松林与石桥在雨后显得格外安静。").repeated(3200)+QString("\n次段").repeated(1250),true,false);
    auto layout=edit.document()->documentLayout();
    const auto paragraphOrigin=layout->blockBoundingRect(edit.document()->begin()).topLeft();
    file.write("wrapped_lines "+QByteArray::number(edit.document()->begin().layout()->lineCount())+"\n");
    measure("source_wrapped_hit_600",[&] {
        for (int i=0;i<600;++i) {
            layout->hitTest(paragraphOrigin+QPointF(8+i%360,6+i%300),Qt::FuzzyHit);
        }
    },3);
    edit.m_pSyntax->sizes=prefs.sizes;
    measure("mixed_load_1000",[&] {
        edit.loadNote(text,false,false);
        edit.document()->size();
    });
    measure("export_prepare_1000",[&] {
        NoteExport note(theme,edit);
        note.imageHeight();
    },3);
    measure("scroll_40",[&] {
        auto scroll=edit.verticalScrollBar();
        for (int i=0;i<40;++i) {
            scroll->setValue(i*80);
            edit.viewport()->grab();
        }
    },3);
    // 中文上屏可能连带刷新相邻代码。固定同一区域，单独测量重复绘制的开销。
    edit.verticalScrollBar()->setValue(0);
    measure("code_damage_120",[&] {
        for (int i=0;i<120;++i) {
            edit.viewport()->grab(QRect(0,95,edit.viewport()->width(),204));
        }
    },3);
    edit.loadNote(QString("这是一段用于光标往返性能检查的纯文本。\n").repeated(700),false,false);
    measure("cursor_200",[&] {
        for (int i=0;i<200;++i) {
            edit.setTextCursor(QTextCursor(edit.document()->findBlockByNumber(i%12)));
        }
    });
    edit.loadNote(QString("这是一段 **强调文字** 和 [链接](https://example.org) 的正文。").repeated(12),false,false);
    measure("inline_240",[&] {
        for (int i=0;i<240;++i) {
            auto cursor=edit.textCursor();
            cursor.setPosition(i);
            edit.setTextCursor(cursor);
        }
    },3);
    const auto before=source.toPlainText();
    const auto beforeCursor=source.textCursor();
    const int anchor=beforeCursor.anchor();
    const int position=beforeCursor.position();
    const auto savedScroll=source.verticalScrollBar()->value();
    source.loadNote(edit.toPlainText(),false,false);
    auto walk=[&](QTextCursor::MoveMode mode) {
        auto cursor=source.textCursor();
        cursor.setPosition(0);
        for (int i=0;i<240;++i) {
            cursor.setPosition(i,mode);
            source.setTextCursor(cursor);
        }
    };
    measure("inline_window_240",[&] {walk(QTextCursor::MoveAnchor);},3);
    measure("select_window_240",[&] {walk(QTextCursor::KeepAnchor);},3);
    source.loadNote(before,false,false);
    auto cursor=source.textCursor();
    cursor.setPosition(anchor);
    cursor.setPosition(position,QTextCursor::KeepAnchor);
    source.setTextCursor(cursor);
    source.verticalScrollBar()->setValue(savedScroll);

    edit.loadNote(QString("轻风吹过山谷。\n").repeated(1400),false,false);
    measure("paint_small_300",[&] {
        for (int i=0;i<300;++i) {
            edit.viewport()->grab(QRect(41,88,6,21));
        }
    },3);
    edit.loadNote(text,false,false);
    auto insertion=edit.document()->find("灵感");
    insertion.clearSelection();
    edit.setTextCursor(insertion);
    measure("insert_undo_20",[&] {
        for (int i=0;i<20;++i) {
            edit.insertPlainText("你");
            edit.undo();
        }
    },3);

    // 对照空代码行与同一围栏里的普通行，验证输入首字前后段落和光标是否跳动。
    QFile spacing("ui-code-height.log");
    if (spacing.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        QTextStream out(&spacing);
        for (const auto [body,code]:{std::pair{14,13},std::pair{30,10},std::pair{10,26},std::pair{8,64}}) {
            edit.m_pSyntax->sizes[7]=body;
            edit.m_pSyntax->sizes[6]=code;
            edit.loadNote("松林\n~~~cpp\nint n;\n\nint i;\n~~~\n尾声",false,false);
            auto doc=edit.document();
            const auto first=doc->findBlockByNumber(2);
            const auto blank=first.next();
            const auto last=blank.next();
            auto top=[&](const QTextBlock &block) {return doc->documentLayout()->blockBoundingRect(block).top();};
            edit.setTextCursor(QTextCursor(blank));
            const auto initial=top(last);
            out<<"body="<<body<<" code="<<code<<" line="<<top(blank)-top(first)<<" blank="<<initial-top(blank)
               <<" cursor="<<edit.cursorRect().height();
            if (body==30||code==26) {
                edit.grab().save(QString("review-empty-code-%1.png").arg(code));
            }
            edit.insertPlainText("x");
            out<<" typedCursor="<<edit.cursorRect().height()<<" shift="<<top(last)-initial<<Qt::endl;
            edit.undo();
        }
    }
}
