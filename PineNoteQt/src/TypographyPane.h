#pragma once
#include "Paper.h"
#include "FontChoice.h"
#include "SettingsControls.h"

class SettingsNumber : public QSpinBox {
public:
    explicit SettingsNumber(QWidget *parent):QSpinBox(parent) {
        setFocusPolicy(Qt::StrongFocus);
    }
protected:
    void wheelEvent(QWheelEvent *event) override {
        if (hasFocus()) {
            QSpinBox::wheelEvent(event);
        } else {
            event->ignore();
        }
    }
};

inline QWidget *stepControl(QSpinBox *spin,bool compact=false) {
    auto group=new QWidget(spin->parentWidget());
    group->setObjectName("stepControl");
    auto row=new QHBoxLayout(group);
    row->setContentsMargins(1,1,1,1);
    row->setSpacing(1);
    auto minus=new QToolButton(group);
    auto plus=new QToolButton(group);
    minus->setText("−");
    plus->setText("+");
    minus->setAccessibleName("减小"+spin->accessibleName());
    plus->setAccessibleName("增大"+spin->accessibleName());
    for (auto step:{minus,plus}) {
        step->setObjectName("stepper");
        step->setAutoRepeat(true);
        step->setAutoRepeatInterval(85);
        step->setFixedSize(compact?23:30,30);
    }
    QObject::connect(minus,&QToolButton::clicked,spin,&QSpinBox::stepDown);
    QObject::connect(plus,&QToolButton::clicked,spin,&QSpinBox::stepUp);
    auto updateSteps=[spin,minus,plus] {
        minus->setEnabled(spin->value()>spin->minimum());
        plus->setEnabled(spin->value()<spin->maximum());
    };
    QObject::connect(spin,&QSpinBox::valueChanged,group,updateSteps);
    updateSteps();
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setAlignment(Qt::AlignCenter);
    spin->setKeyboardTracking(false);
    spin->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    spin->setMinimumWidth(compact?53:68);
    row->addWidget(minus);
    row->addWidget(spin,1);
    row->addWidget(plus);
    group->setFixedSize(compact?111:151,34);
    return group;
}

class TypographyPane : public QWidget {
    QList<QSpinBox*> editors;
    QList<FontChoice*> choices;
    QBoxLayout *fontFields=nullptr;
    QList<QBoxLayout*> fontPairs;

    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        const bool compact=event->size().width()<495;
        const auto direction=compact?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight;
        if (fontFields->direction()==direction) {
            return;
        }
        fontFields->setDirection(direction);
        fontFields->setSpacing(compact?8:14);
        for (auto pair:fontPairs) {
            pair->setDirection(compact?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
            pair->setSpacing(compact?16:6);
            pair->setStretch(1,compact?1:0);
        }
    }
    Paper *preview=nullptr;
    QLabel *level=nullptr;
    int activeTitle=0;
    int target=0;
    QTimer redraw;

    static QString label(const QString &name) {
        const auto &names=DesktopPlatform::defaults().fontNames;
        return names.value(name,name);
    }

    QWidget *fontRow(Theme &theme,const EditorFonts &selected) {
        auto panel=new QWidget(this);
        fontFields=new QHBoxLayout(panel);
        fontFields->setContentsMargins(0,0,0,0);
        fontFields->setSpacing(14);
        const auto &base=DesktopPlatform::defaults();
        const QStringList titles{"正文字体","标题字体","代码字体"};
        const QStringList hints{"默认 · "+label(base.textFont),"跟随正文","默认 · "+label(base.codeFont)};
        const QStringList values{selected.body,selected.title,selected.code};
        const QStringList ids{"bodyFont","titleFont","codeFont"};
        for (int i=0;i<3;++i) {
            auto column=new QVBoxLayout();
            column->setSpacing(6);
            auto caption=new QLabel(titles[i],panel);
            styleSettingTitle(caption);
            auto box=new FontChoice(theme,panel);
            box->setObjectName(ids[i]);
            box->setAccessibleName(titles[i]);
            box->addItem(hints[i],QString());
            caption->setBuddy(box);
            column->addWidget(caption);
            column->addWidget(box);
            fontFields->addLayout(column,1);
            fontPairs.append(column);
            choices.append(box);
        }
        // 先列出支持中文的字体，保留用户安装的西文字体，等宽列表独立筛选。
        const auto chinese=QFontDatabase::families(QFontDatabase::SimplifiedChinese);
        const QSet<QString> cjk(chinese.cbegin(),chinese.cend());
        auto all=QFontDatabase::families();
        std::stable_partition(all.begin(),all.end(),[&cjk](const QString &name){return cjk.contains(name);});
        for (const auto &name:all) {
            if (name.startsWith('@')||QFontDatabase::isPrivateFamily(name)) {
                continue;
            }
            const auto shown=label(name);
            choices[0]->addItem(shown,name);
            choices[1]->addItem(shown,name);
            if (QFontDatabase::isFixedPitch(name)) {
                choices[2]->addItem(shown,name);
            }
        }
        for (int i=0;i<choices.size();++i) {
            auto box=choices[i];
            box->setCurrentIndex(qMax(0,box->findData(values[i])));
            connect(box,&QComboBox::currentIndexChanged,this,[this,i] {
                focusSample(i==0?7:i==1?activeTitle:6);
            });
        }
        return panel;
    }

    // 连续调整字号时合并预览请求，切换到行距或正文字号时仍展示上次选中的标题。
    void focusSample(int index) {
        if (index<0||index>=editors.size()) {
            return;
        }
        target=index;
        if (index<6) {
            activeTitle=index;
        }
        redraw.start();
    }

    bool eventFilter(QObject *obj,QEvent *event) override {
        if (event->type()==QEvent::FocusIn) {
            const int index=editors.indexOf(qobject_cast<QSpinBox*>(obj));
            if (index!=target) {
                focusSample(index);
            }
        }
        return QWidget::eventFilter(obj,event);
    }

    void revealSample() {
        if (target<6) {
            preview->verticalScrollBar()->setValue(0);
            return;
        }
        auto doc=preview->document();
        auto layout=doc->documentLayout();
        const auto block=doc->find(target==6?"int light":"清晨").block();
        if (!block.isValid()) {
            return;
        }
        const auto start=target==6?block.previous():block;
        const auto end=target==6?block:block.next();
        const auto bottom=layout->blockBoundingRect(end).bottom();
        const auto top=layout->blockBoundingRect(start).top();
        // 超出预览高度时跟随正在调整的一组，避免每次加减字号都要重新向下滚动。
        const int desired=bottom>preview->viewport()->height()-6?qMax(0,qFloor(top)-8):0;
        preview->verticalScrollBar()->setValue(desired);
    }

    QWidget *sizeGrid(const QList<int> &values) {
        auto panel=new QWidget(this);
        auto grid=new QGridLayout(panel);
        grid->setContentsMargins(0,0,0,0);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(9);
        const QStringList titles{"一级标题","二级标题","三级标题","四级标题","五级标题","六级标题","代码块","正文","行距"};
        for (int i=0;i<titles.size();++i) {
            auto editor=new SettingsNumber(panel);
            editor->setObjectName("typeSize"+QString::number(i));
            editor->setRange(i==8?100:8,i==8?220:64);
            editor->setSingleStep(i==8?5:1);
            editor->setSuffix(i==8?" %":" pt");
            editor->setValue(values[i]);
            editor->setAccessibleName(titles[i]);
            editor->installEventFilter(this);
            editors.append(editor);
            connect(editor,&QSpinBox::valueChanged,this,[this,i] {
                focusSample(i);
            });
        }
        const QList<int> core{7,6,8};
        for (int row=0;row<core.size();++row) {
            const auto index=core[row];
            auto text=new QLabel(index==8?"行距":titles[index]+"字号",panel);
            text->setBuddy(editors[index]);
            grid->addWidget(text,row,0,1,3);
            grid->addWidget(stepControl(editors[index]),row,3,1,3,Qt::AlignRight);
        }
        auto label=new QLabel("标题字号",panel);
        styleSettingTitle(label);
        grid->addWidget(label,3,0,1,6);
        for (int i=0;i<6;++i) {
            const int row=4+i/2;
            const int col=i%2==0?0:4;
            auto caption=new QLabel(QString("H%1").arg(i+1),panel);
            caption->setToolTip(titles[i]);
            caption->setBuddy(editors[i]);
            grid->addWidget(caption,row,col);
            grid->addWidget(stepControl(editors[i],true),row,col+1);
        }
        grid->setColumnStretch(2,1);
        grid->setColumnStretch(3,1);
        grid->setColumnMinimumWidth(2,6);
        grid->setColumnMinimumWidth(3,6);
        grid->setRowStretch(7,1);
        return panel;
    }
public:
    TypographyPane(Theme &theme,const EditorFonts &faces,const QList<int> &values,QWidget *parent):QWidget(parent) {
        setObjectName("typographyPane");
        auto root=new QVBoxLayout(this);
        root->setContentsMargins(0,0,0,0);
        root->setSpacing(20);
        root->addWidget(fontRow(theme,faces));
        const bool narrow=parent->width()<810;
        auto bottom=new QBoxLayout(narrow?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
        bottom->setSpacing(24);
        auto grid=sizeGrid(values);
        bottom->addWidget(grid,1);
        auto sheet=new QFrame(this);
        sheet->setObjectName("previewSheet");
        if (narrow) {
            sheet->setMinimumHeight(322);
        }
        auto sheetLayout=new QVBoxLayout(sheet);
        sheetLayout->setContentsMargins(1,1,1,1);
        sheetLayout->setSpacing(0);
        auto head=new QWidget(sheet);
        head->setObjectName("previewTitle");
        auto line=new QHBoxLayout(head);
        line->setContentsMargins(13,8,12,8);
        line->addWidget(new QLabel("实时预览",head),1);
        level=new QLabel(head);
        level->setObjectName("sampleFocus");
        line->addWidget(level);
        sheetLayout->addWidget(head);
        preview=new Paper(theme,sheet);
        preview->setObjectName("typePreview");
        preview->setReadOnly(true);
        preview->setFocusPolicy(Qt::NoFocus);
        preview->setTextInteractionFlags(Qt::NoTextInteraction);
        preview->setCursorWidth(0);
        preview->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        preview->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        preview->setMinimumSize(212,196);
        sheetLayout->addWidget(preview,1);
        bottom->addWidget(sheet,1);
        root->addLayout(bottom,1);
        QWidget *previous=choices.last();
        for (const auto i:{7,6,8,0,1,2,3,4,5}) {
            QWidget::setTabOrder(previous,editors[i]);
            previous=editors[i];
        }
        redraw.setSingleShot(true);
        redraw.setInterval(20);
        connect(&redraw,&QTimer::timeout,this,&TypographyPane::refresh);
        refresh();
    }
    QList<int> sizes() const {
        QList<int> values;
        for (const auto editor:editors) {
            values.append(editor->value());
        }
        return values;
    }
    EditorFonts fonts() const {
        return {choices[0]->currentData().toString(),choices[1]->currentData().toString(),choices[2]->currentData().toString()};
    }
    void reset(const QList<int> &defaults) {
        for (auto box:choices) {
            box->setCurrentIndex(0);
        }
        for (int i=0;i<editors.size();++i) {
            editors[i]->setValue(defaults[i]);
        }
        activeTitle=0;
        target=0;
        refresh();
    }
    void refresh() {
        // 与正文使用同一个渲染器，样文不关联真实笔记、撤销记录或经验值。
        redraw.stop();
        const auto name=target<6?QString("H%1").arg(target+1):target==6?QString("代码块"):
                        target==7?QString("正文"):QString("行距");
        level->setText(name+"  ·  "+editors[target]->text());
        preview->setUpdatesEnabled(false);
        preview->m_pSyntax->faces=fonts();
        preview->m_pSyntax->sizes=sizes();
        const auto title=QString(activeTitle+1,'#')+" 山间来信";
        preview->loadNote(title+"\n\n清晨 07:30，林间起了薄雾。\n沿着小路走到溪边。\n\n~~~cpp\nint light = 7;\n~~~",false,false);
        revealSample();
        preview->setUpdatesEnabled(true);
    }
};
