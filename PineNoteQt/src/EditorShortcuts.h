/**
 * Copyright (c) 2026 zaxen
 * @file EditorShortcuts.h
 * @brief 编辑器命令、默认键位和旧配置迁移
 * @author zaxen
 * @note 设置页、工具栏和菜单共用一份键位表
 */
#pragma once
#include "Base.h"

struct EditorShortcut {
    QString name;
    QString key;
    QString group;
    bool editorOnly=true;
};

inline const QList<EditorShortcut> &editorShortcuts() {
    // 设置按位置存储。保留原来六个命令的顺序，新增项只在末尾追加。
    static const QList<EditorShortcut> items{
        {"保存","Ctrl+S","文件",false},
        {"另存为","Ctrl+Shift+S","文件",false},
        {"打开","Ctrl+O","文件",false},
        {"新建","Ctrl+N","文件",false},
        {"加粗","Ctrl+B","文字"},
        {"斜体","Ctrl+I","文字"},
        {"一级标题","Ctrl+1","标题"},
        {"二级标题","Ctrl+2","标题"},
        {"三级标题","Ctrl+3","标题"},
        {"四级标题","Ctrl+4","标题"},
        {"五级标题","Ctrl+5","标题"},
        {"六级标题","Ctrl+6","标题"},
        {"正文","Ctrl+0","标题"},
        {"加深一级","Ctrl+=","标题"},
        {"减浅一级","Ctrl+-","标题"},
        {"代码块","Ctrl+Shift+K","段落"},
        {"表格","Ctrl+T","段落"},
        {"引用","Ctrl+Shift+Q","段落"},
        {"任务列表","Ctrl+Shift+X","段落"},
        {"有序列表","Ctrl+Shift+[","段落"},
        {"无序列表","Ctrl+Shift+]","段落"},
        {"行内代码","Ctrl+Shift+\x60","文字"},
        {"删除线","Alt+Shift+5","文字"},
        {"插入链接","Ctrl+K","文字"},
        {"导出长图","Ctrl+Shift+E","文件",false},
        {"导出 PDF / DOCX","Ctrl+Shift+P","文件",false},
        {"源码 / 高亮","Ctrl+/","视图",false},
        {"大纲","Ctrl+Shift+1","视图",false},
        {"切换侧栏","Ctrl+Shift+L","视图",false},
        {"设置","Ctrl+,","视图",false},
        {"快捷键","F1","视图",false}
    };
    return items;
}

inline bool usableShortcut(const QKeySequence &sequence) {
    if (sequence.count()!=1 || sequence[0].key()==Qt::Key_unknown) {
        return false;
    }
    const auto key=sequence[0].key();
    const auto mods=sequence[0].keyboardModifiers();
    if (!(mods&(Qt::ControlModifier|Qt::AltModifier)) && !(key>=Qt::Key_F1&&key<=Qt::Key_F12)) {
        return false;
    }
    static const QSet<QString> reserved{
        "Ctrl+A","Ctrl+C","Ctrl+V","Ctrl+X","Ctrl+Z","Ctrl+Y","Ctrl+Shift+Z","Ctrl+Shift+V",
        "Ctrl+Insert","Ctrl+Backspace","Ctrl+Del","Ctrl+Space","Ctrl+Return","Ctrl+Enter",
        "Ctrl+Tab","Ctrl+Shift+Tab","Alt+F4","Alt+Tab","Alt+Space","Ctrl+Esc","Ctrl+Alt+Del"
    };
    return !reserved.contains(sequence.toString(QKeySequence::PortableText))
        && !(key>=Qt::Key_Home&&key<=Qt::Key_PageDown);
}

inline QStringList restoreShortcuts(const QJsonArray &saved={}) {
    const auto &items=editorShortcuts();
    QStringList result;
    QSet<QString> used;
    for (int i=0;i<items.size();++i) {
        const auto custom=i<saved.size()&&saved.at(i).isString();
        QString key=custom?saved.at(i).toString():items[i].key;
        if (!key.isEmpty()) {
            const auto sequence=QKeySequence::fromString(key,QKeySequence::PortableText);
            key=usableShortcut(sequence)?sequence.toString(QKeySequence::PortableText):items[i].key;
            if (used.contains(key)) {
                // 用户过去自定义的键位优先，冲突的新命令保留菜单入口。
                key.clear();
            } else {
                used.insert(key);
            }
        }
        result.append(key);
    }
    return result;
}

inline QString shortcutProblem(const QStringList &keys,int *invalid=nullptr,QHash<int,QString> *feedback=nullptr) {
    const auto &items=editorShortcuts();
    if (feedback) {
        feedback->clear();
    }
    if (keys.size()!=items.size()) {
        return "快捷键数量不正确";
    }
    QHash<QString,int> assigned;
    QString first;
    for (int i=0;i<keys.size();++i) {
        if (keys[i].isEmpty()) {
            continue;
        }
        const auto sequence=QKeySequence::fromString(keys[i],QKeySequence::PortableText);
        const auto key=sequence.toString(QKeySequence::PortableText);
        QString issue;
        if (!usableShortcut(sequence)) {
            issue=QString("「%1」请用 Ctrl、Alt 组合或功能键，避开系统编辑键。").arg(items[i].name);
        } else if (assigned.contains(key)) {
            const auto other=assigned.value(key);
            issue=QString("「%1」和「%2」都用了 %3，请修改其中一个。")
                .arg(items[other].name,items[i].name,sequence.toString(QKeySequence::NativeText));
            if (feedback) {
                feedback->insert(other,issue);
            }
        } else {
            assigned.insert(key,i);
            continue;
        }
        if (first.isEmpty()) {
            first=issue;
            if (invalid) {
                *invalid=i;
            }
        }
        if (!feedback) {
            break;
        }
        feedback->insert(i,issue);
    }
    return first;
}

class ShortcutBox : public QKeySequenceEdit {
    QKeySequence original;
    void showHint() {
        if (auto line=findChild<QLineEdit*>()) {
            line->setPlaceholderText(hasFocus()?"按下组合键":"未设置");
        }
    }
    void focusInEvent(QFocusEvent *event) override {
        original=keySequence();
        QKeySequenceEdit::focusInEvent(event);
        showHint();
    }
    void focusOutEvent(QFocusEvent *event) override {
        QKeySequenceEdit::focusOutEvent(event);
        showHint();
    }
    void keyPressEvent(QKeyEvent *event) override {
        const auto key=event->key();
        // 只按下修饰键或按 Esc 时，保留原来的键位。
        if (key==Qt::Key_Control||key==Qt::Key_Shift||key==Qt::Key_Alt||key==Qt::Key_Meta||event->isAutoRepeat()) {
            event->accept();
            return;
        }
        if (event->modifiers()==Qt::NoModifier&&(key==Qt::Key_Backspace||key==Qt::Key_Delete||key==Qt::Key_Escape)) {
            setKeySequence(key==Qt::Key_Escape?original:QKeySequence());
            showHint();
            event->accept();
            return;
        }
        QKeySequenceEdit::keyPressEvent(event);
    }
public:
    explicit ShortcutBox(QWidget *parent):QKeySequenceEdit(parent) {
        setMaximumSequenceLength(1);
        connect(this,&QKeySequenceEdit::editingFinished,this,[this] { showHint(); });
        connect(this,&QKeySequenceEdit::keySequenceChanged,this,[this] { showHint(); });
        showHint();
    }
};

class ShortcutPane : public QWidget {
    QLineEdit *filter=nullptr;
    QScrollArea *scroll=nullptr;
    QList<QKeySequenceEdit*> editors;
    QList<QWidget*> rows;
    QGridLayout *grid=nullptr;
    QMap<QString,QLabel*> groups;
    QLabel *empty=nullptr;
    QLabel *hint=nullptr;
    bool resetting=false;
    int recentIssue=-1;

    static void markIssue(QWidget *field,bool issue) {
        if (field->property("issue").toBool()==issue) {
            return;
        }
        field->setProperty("issue",issue);
        field->style()->unpolish(field);
        field->style()->polish(field);
        field->update();
    }
    void validate(int edited=-1) {
        QHash<int,QString> feedback;
        const auto first=shortcutProblem(keys(),nullptr,&feedback);
        recentIssue=feedback.contains(edited)?edited:-1;
        const auto message=feedback.value(edited,first);
        markIssue(hint,!message.isEmpty());
        hint->setText(message.isEmpty()?"点击键位后按下组合键，Backspace 清除，Esc 还原。":message);
        for (int i=0;i<editors.size();++i) {
            const auto detail=feedback.value(i);
            auto box=editors[i];
            if (box->accessibleDescription()==detail) {
                continue;
            }
            box->setAccessibleDescription(detail);
            if (auto line=box->findChild<QLineEdit*>()) {
                markIssue(line,!detail.isEmpty());
            }
        }
    }
    int columns=1;
    static constexpr int keyWidth=139;
    static constexpr int rowGap=4;

    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        // 用最长命令名测量两栏所需宽度，不随搜索结果或滚动条出现来回跳动。
        int labelWidth=0;
        const auto metrics=fontMetrics();
        for (const auto &item:editorShortcuts()) {
            labelWidth=qMax(labelWidth,metrics.horizontalAdvance(item.name));
        }
        const auto minimum=2*(labelWidth+rowGap+keyWidth)+grid->horizontalSpacing()+
                           grid->contentsMargins().right()+scroll->verticalScrollBar()->sizeHint().width()+6;
        const int next=event->size().width()>=minimum?2:1;
        if (next!=columns) {
            columns=next;
            applyFilter();
        }
    }

    void applyFilter() {
        while (auto item=grid->takeAt(0)) {
            delete item;
        }
        grid->setColumnStretch(1,columns==2?1:0);
        filter->setPlaceholderText(columns==1?"搜索命令或快捷键":"搜索命令或快捷键，如 H2、表格、"+QKeySequence("Ctrl+T").toString(QKeySequence::NativeText));
        const auto search=filter->text().simplified().remove(' ');
        int y=0;
        QWidget *previous=filter;
        for (const QString &group:QStringList{"标题","段落","文字","文件","视图"}) {
            int count=0;
            auto label=groups.value(group);
            label->hide();
            for (int i=0;i<editors.size();++i) {
                const auto &item=editorShortcuts().at(i);
                if (item.group!=group) {
                    continue;
                }
                const QString alias=group=="标题"&&item.name.endsWith("级标题")?"H"+QString::number(QString("一二三四五六").indexOf(item.name.front())+1):QString();
                const auto text=group+QString(item.name).remove(' ')+alias+editors[i]->keySequence().toString();
                const bool match=search.isEmpty()||text.contains(search,Qt::CaseInsensitive);
                rows[i]->setVisible(match);
                if (!match) {
                    continue;
                }
                if (!count) {
                    grid->addWidget(label,y++,0,1,columns);
                    label->show();
                }
                grid->addWidget(rows[i],y+count/columns,count%columns);
                QWidget::setTabOrder(previous,editors[i]);
                previous=editors[i];
                ++count;
            }
            y+=(count+columns-1)/columns;
        }
        empty->setVisible(!y);
        if (!y) {
            grid->addWidget(empty,0,0,1,columns);
        }
        scroll->verticalScrollBar()->setValue(0);
    }
public:
    ShortcutPane(const QStringList &keys,QWidget *parent):QWidget(parent) {
        auto layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(8);
        auto tools=new QHBoxLayout();
        filter=new QLineEdit(this);
        filter->setObjectName("shortcutSearch");
        filter->setClearButtonEnabled(true);
        tools->addWidget(filter,1);
        auto reset=new QPushButton("恢复默认快捷键",this);
        reset->setObjectName("shortcutReset");
        reset->setAutoDefault(false);
        tools->addWidget(reset);
        layout->addLayout(tools);
        hint=new QLabel(this);
        hint->setTextFormat(Qt::PlainText);
        hint->setObjectName("shortcutHint");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        scroll=new QScrollArea(this);
        scroll->setObjectName("shortcutScroll");
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto content=new QWidget(scroll);
        grid=new QGridLayout(content);
        grid->setContentsMargins(0,0,8,6);
        grid->setHorizontalSpacing(20);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(0,1);
        grid->setAlignment(Qt::AlignTop);
        scroll->setWidget(content);
        layout->addWidget(scroll,1);
        empty=new QLabel("没有匹配的命令",content);
        empty->setAlignment(Qt::AlignCenter);
        for (int i=0;i<keys.size();++i) {
            const auto &item=editorShortcuts().at(i);
            if (!groups.contains(item.group)) {
                auto title=new QLabel(item.group,content);
                title->setObjectName("shortcutGroup");
                groups.insert(item.group,title);
            }
            auto row=new QWidget(content);
            auto line=new QHBoxLayout(row);
            line->setContentsMargins(0,0,0,0);
            line->setSpacing(rowGap);
            auto name=new QLabel(item.name,row);
            line->addWidget(name,1);
            auto box=new ShortcutBox(row);
            box->setObjectName("shortcut"+QString::number(i));
            box->setAccessibleName(item.name);
            box->setKeySequence(QKeySequence::fromString(keys[i]));
            box->setToolTip("默认键位  "+QKeySequence::fromString(item.key).toString(QKeySequence::NativeText));
            box->setFixedWidth(keyWidth);
            line->addWidget(box);
            connect(box,&QKeySequenceEdit::keySequenceChanged,this,[this,i] {
                if (!resetting) {
                    validate(i);
                }
            });
            editors.append(box);
            rows.append(row);
        }
        connect(reset,&QPushButton::clicked,this,[this] {
            resetting=true;
            for (int i=0;i<editors.size();++i) {
                editors[i]->setKeySequence(QKeySequence::fromString(editorShortcuts().at(i).key));
            }
            resetting=false;
            validate();
            filter->clear();
            filter->setFocus();
        });
        validate();
        connect(filter,&QLineEdit::textChanged,this,[this] { applyFilter(); });
        applyFilter();
    }
    QStringList keys() const {
        QStringList result;
        for (auto box:editors) {
            result.append(box->keySequence().toString(QKeySequence::PortableText));
        }
        return result;
    }
    void focusIssue(int index) {
        // 保存时优先定位刚改错的项，避免反而把焦点移到原本正确的命令上。
        if (recentIssue>=0) {
            index=recentIssue;
        }
        if (index>=0&&index<editors.size()) {
            filter->clear();
            grid->activate();
            editors[index]->setFocus();
            scroll->ensureWidgetVisible(rows[index]);
        }
    }
};
