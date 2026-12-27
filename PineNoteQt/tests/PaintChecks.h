#pragma once

// 在实际主窗口的视口记录失效区域。隐藏窗口无法观察系统合成效果，像素覆盖率只作同机对比。
class PaintCounter final : public QObject {
    QWidget *target;
public:
    QRect observed;
    int calls=0;
    int whole=0;
    int crossed=0;
    qint64 pixels=0;
    qint64 inside=0;

    explicit PaintCounter(QWidget *widget):target(widget) {
        target->installEventFilter(this);
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        if (obj==target&&event->type()==QEvent::Paint) {
            const auto &region=static_cast<QPaintEvent*>(event)->region();
            ++calls;
            if (region.intersects(observed)) {
                ++crossed;
            }
            qint64 area=0;
            for (const auto &rect:region) {
                area+=qint64(rect.width())*rect.height();
                const auto intersection=observed.intersected(rect);
                inside+=qint64(intersection.width())*intersection.height();
            }
            pixels+=area;
            if (area>=qint64(target->width())*target->height()) {
                ++whole;
            }
        }
        return false;
    }
    void report(QFile &log,const QString &name,int steps) {
        const auto total=qMax<qint64>(1,qint64(steps)*target->width()*target->height());
        log.write(QString("%1 steps=%2 paints=%3 full=%4 code=%5 meanCoverage=%6%\n")
            .arg(name).arg(steps).arg(calls).arg(whole).arg(crossed).arg(100.0*pixels/total,0,'f',2).toUtf8());
        if (!observed.isEmpty()) {
            const auto area=qint64(steps)*observed.width()*observed.height();
            log.write(QString("codeCoverage=%1%\n").arg(100.0*inside/area,0,'f',2).toUtf8());
        }
        inside=0;
        calls=whole=crossed=0;
        pixels=0;
    }
};

inline int checkPaintRegions(Window &window,Paper &edit) {
    QFile log("ui-paint.log");
    if (!log.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        return 294;
    }
    Writing::LevelBar *level=nullptr;
    for (auto button:window.findChildren<QAbstractButton*>()) {
        if (auto bar=dynamic_cast<Writing::LevelBar*>(button)) {
            level=bar;
            break;
        }
    }
    if (!level) {
        return 295;
    }
    const auto wasHidden=level->isHidden();
    level->setValue(310);
    level->show();
    const QString sample="## 清晨\n\n开始\n\n~~~cpp\nint count = 10;\n~~~\n\n- [ ] 完成\n";
    edit.loadNote(sample,false,false);
    auto cursor=edit.document()->find("开始");
    cursor.clearSelection();
    edit.setTextCursor(cursor);
    edit.setFocus();
    DrainEvents(220);
    const auto doc=edit.document();
    const auto block=doc->findBlockByNumber(5);
    auto saved=edit.m_fnTyped;
    int typed=0;
    edit.m_fnTyped=[&](int count) {
        typed+=count;
        level->setValue(322+typed);
    };
    PaintCounter paper(edit.viewport());
    PaintCounter bar(level);
    paper.observed=doc->documentLayout()->blockBoundingRect(block).toAlignedRect()
        .translated(0,-edit.verticalScrollBar()->value()).intersected(edit.viewport()->rect());
    for (int i=1;i<=12;++i) {
        level->setValue(310+i);
        DrainEvents(8);
    }
    paper.report(log,"xp_editor",12);
    bar.report(log,"xp_bar",12);
    for (int i=0;i<12;++i) {
        QKeyEvent letter(QEvent::KeyPress,Qt::Key_A,Qt::NoModifier,"a");
        QApplication::sendEvent(&edit,&letter);
        DrainEvents(8);
    }
    paper.report(log,"latin_editor",12);
    bar.report(log,"latin_bar",12);
    const QString keys="zhongwen";
    const auto before=edit.toPlainText();
    const auto height=doc->documentLayout()->blockBoundingRect(edit.textCursor().block()).toAlignedRect();
    log.write(QString("active=[%1,%2] code=[%3,%4]\n").arg(height.top()).arg(height.bottom())
        .arg(paper.observed.top()).arg(paper.observed.bottom()).toUtf8());
    int changed=0;
    int updates=0;
    auto change=QObject::connect(doc,&QTextDocument::contentsChange,&paper,[&](int,int,int) { ++changed; });
    auto damage=QObject::connect(doc->documentLayout(),&QAbstractTextDocumentLayout::update,&paper,[&](const QRectF &rect) {
        if (++updates==1) {
            log.write(QString("firstDamage=[%1,%2]\n").arg(rect.top()).arg(rect.bottom()).toUtf8());
        }
    });
    for (int i=1;i<=keys.size();++i) {
        QInputMethodEvent preedit(keys.left(i),{});
        QApplication::sendEvent(&edit,&preedit);
        DrainEvents(8);
    }
    QObject::disconnect(change);
    QObject::disconnect(damage);
    log.write(QString("preedit notices=%1 layoutUpdates=%2\n").arg(changed).arg(updates).toUtf8());
    const bool local=changed==0&&paper.crossed==0;
    paper.report(log,"pinyin_editor",int(keys.size()));
    bar.report(log,"pinyin_bar",int(keys.size()));
    const bool composing=edit.m_bComposing&&edit.toPlainText()==before&&typed==12;
    QInputMethodEvent commit;
    commit.setCommitString("中文");
    QApplication::sendEvent(&edit,&commit);
    DrainEvents(12);
    paper.report(log,"commit_editor",1);
    bar.report(log,"commit_bar",1);
    edit.m_fnTyped=saved;
    level->setValue(0);
    level->setHidden(wasHidden);
    if (!composing||edit.m_bComposing||typed!=14||!edit.toPlainText().contains("开始aaaaaaaaaaaa中文")) {
        return 296;
    }
    if (!local||block.text()!="int count = 10;"||paper.observed.isEmpty()) {
        return 297;
    }
    return 0;
}
