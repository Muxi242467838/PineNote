#pragma once
#include "Chrome.h"

// 名称始终使用界面字体，只让右侧样例使用候选字体。符号字体也能正常辨认和选择。
class FontSample : public QStyledItemDelegate {
    const Theme &theme;
    const QComboBox &box;
public:
    FontSample(const Theme &colors,QComboBox &owner,QWidget *parent)
        :QStyledItemDelegate(parent),theme(colors),box(owner) {}
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override {
        return {200,34};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override {
        p->save();
        const auto area=opt.rect.adjusted(1,1,-1,-1);
        const auto family=index.data(Qt::UserRole).toString();
        const auto name=index.data(Qt::DisplayRole).toString();
        const bool active=family==box.currentData().toString();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush((opt.state&(QStyle::State_Selected|QStyle::State_MouseOver))?theme.m_clrShade:theme.m_clrPaper);
        p->drawRoundedRect(area,6,6);
        if (active) {
            p->fillRect(area.left()+4,area.top()+8,3,16,theme.m_clrAccent);
        }
        auto label=area.adjusted(13,0,family.isEmpty()?-8:-90,0);
        p->setFont(opt.font);
        p->setPen(active?theme.m_clrAccent:theme.m_clrInk);
        p->drawText(label,Qt::AlignVCenter,p->fontMetrics().elidedText(name,Qt::ElideRight,label.width()));
        if (!family.isEmpty()) {
            auto sample=area.adjusted(area.width()-84,0,-10,0);
            p->setFont(QFont(family,11));
            p->setPen(theme.m_clrAccent);
            p->drawText(sample,Qt::AlignRight|Qt::AlignVCenter,box.objectName()=="codeFont"?"0O 1il":"松 Aa 2");
        }
        p->restore();
    }
};

class FontPickerFrame : public QFrame {
    const Theme &colors;
public:
    FontPickerFrame(const Theme &theme,QWidget *owner)
        :QFrame(owner,Qt::Popup|Qt::FramelessWindowHint),colors(theme) {
        setAttribute(Qt::WA_TranslucentBackground);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(colors.m_clrMuted);
        painter.setBrush(colors.m_clrPaper);
        painter.drawRoundedRect(rect().adjusted(1,1,-1,-1),8,8);
    }
};

class FontChoice : public QComboBox {
    const Theme &theme;
    QFrame *popup=nullptr;
    QLineEdit *search=nullptr;
    QListView *results=nullptr;
    QLabel *empty=nullptr;
    QSortFilterProxyModel *filter=nullptr;
    bool composing=false;

    void selectResult(const QModelIndex &index) {
        const auto row=filter->mapToSource(index).row();
        if (row<0||row>=count()) {
            return;
        }
        setCurrentIndex(row);
        hidePopup();
        setFocus();
    }

    // 搜索时优先指向具体字体，清空关键词后回到已选字体。
    void refreshList() {
        const auto key=search->text().simplified().remove(' ');
        filter->setFilterFixedString(key);
        auto selection=filter->mapFromSource(model()->index(currentIndex(),0));
        if (!selection.isValid()||!key.isEmpty()) {
            selection=filter->index(0,0);
            if (!key.isEmpty()&&filter->rowCount()>1&&selection.data(Qt::UserRole).toString().isEmpty()) {
                selection=filter->index(1,0);
            }
        }
        results->setVisible(selection.isValid());
        empty->setVisible(!selection.isValid());
        results->setCurrentIndex(selection);
        if (selection.isValid()) {
            results->scrollTo(selection,QAbstractItemView::PositionAtCenter);
        }
    }

    void buildPopup() {
        popup=new FontPickerFrame(theme,this);
        popup->setObjectName("fontPicker");
        popup->setAttribute(Qt::WA_DontShowOnScreen,window()->testAttribute(Qt::WA_DontShowOnScreen));
        auto layout=new QVBoxLayout(popup);
        layout->setContentsMargins(7,7,7,7);
        layout->setSpacing(5);
        search=new QLineEdit(popup);
        search->setObjectName("fontSearch");
        search->setClearButtonEnabled(true);
        search->setPlaceholderText("搜索中文或英文字体名");
        search->setAccessibleName("搜索"+accessibleName());
        layout->addWidget(search);
        results=new QListView(popup);
        results->setObjectName("fontList");
        results->setMouseTracking(true);
        results->setUniformItemSizes(true);
        results->setEditTriggers(QAbstractItemView::NoEditTriggers);
        results->setFocusPolicy(Qt::NoFocus);
        results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        results->setItemDelegate(new FontSample(theme,*this,results));
        // 筛选只改变弹窗列表，按 Esc 或点外部退出时保留原来的字体。
        const auto &aliases=DesktopPlatform::defaults().fontNames;
        for (int i=0;i<count();++i) {
            const auto family=itemData(i).toString();
            auto names=itemText(i)+"|"+family+"|"+aliases.key(family);
            setItemData(i,names.remove(' '),Qt::UserRole+1);
        }
        filter=new QSortFilterProxyModel(popup);
        filter->setSourceModel(model());
        filter->setFilterRole(Qt::UserRole+1);
        filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
        results->setModel(filter);
        layout->addWidget(results,1);
        empty=new QLabel("没有匹配的字体",popup);
        empty->setAlignment(Qt::AlignCenter);
        empty->setObjectName("settingsHint");
        layout->addWidget(empty,1);
        search->installEventFilter(this);
        popup->installEventFilter(this);
        connect(search,&QLineEdit::textChanged,this,&FontChoice::refreshList);
        connect(results,&QListView::clicked,this,&FontChoice::selectResult);
    }

public:
    FontChoice(Theme &colors,QWidget *parent):QComboBox(parent),theme(colors) {
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        setMinimumContentsLength(5);
        setCursor(Qt::PointingHandCursor);
        connect(this,&QComboBox::currentTextChanged,this,[this](const QString &text) {
            setToolTip(text);
        });
    }
    void showPopup() override {
        if (!popup) {
            buildPopup();
        }
        composing=false;
        search->clear();
        // 按当前屏幕的可用空间选择向上或向下展开，避免弹窗被任务栏遮住。
        const auto area=screen()->availableGeometry().adjusted(6,6,-6,-6);
        const auto point=mapToGlobal(QPoint());
        const int top=point.y()-area.top()-4;
        const int bottom=area.bottom()-point.y()-height()-3;
        const int w=qMin(area.width(),qMax(width(),300));
        const int h=qMin(327,qMax(120,qMax(top,bottom)));
        const int x=qBound(area.left(),point.x(),area.right()-w+1);
        const int y=bottom>=h||bottom>=top?point.y()+height()+4:point.y()-h-4;
        popup->setGeometry(x,y,w,h);
        refreshList();
        popup->show();
        search->setFocus(Qt::PopupFocusReason);
        results->scrollTo(results->currentIndex(),QAbstractItemView::PositionAtCenter);
        update();
    }
    void hidePopup() override {
        if (popup&&popup->isVisible()) {
            popup->hide();
        } else {
            QComboBox::hidePopup();
        }
    }
protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key()==Qt::Key_Space||event->key()==Qt::Key_Return||event->key()==Qt::Key_Enter) {
            showPopup();
            event->accept();
            return;
        }
        QComboBox::keyPressEvent(event);
    }
    bool eventFilter(QObject *object,QEvent *event) override {
        if (object==popup&&event->type()==QEvent::Hide) {
            QComboBox::hidePopup();
            update();
        }
        if (object==search&&event->type()==QEvent::InputMethod) {
            composing=!static_cast<QInputMethodEvent*>(event)->preeditString().isEmpty();
        }
        if (object==search&&event->type()==QEvent::KeyPress&&!composing) {
            const auto key=static_cast<QKeyEvent*>(event)->key();
            if (key==Qt::Key_Escape) {
                hidePopup();
                setFocus();
                return true;
            }
            if (key==Qt::Key_Return||key==Qt::Key_Enter) {
                selectResult(results->currentIndex());
                return true;
            }
            if (key==Qt::Key_Up||key==Qt::Key_Down||key==Qt::Key_PageUp||key==Qt::Key_PageDown) {
                const int step=key==Qt::Key_Up||key==Qt::Key_Down?1:qMax(1,results->viewport()->height()/34);
                const int delta=key==Qt::Key_Up||key==Qt::Key_PageUp?-step:step;
                if (filter->rowCount()>0) {
                    const int next=qBound(0,results->currentIndex().row()+delta,filter->rowCount()-1);
                    results->setCurrentIndex(filter->index(next,0));
                }
                return true;
            }
        }
        return QComboBox::eventFilter(object,event);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(underMouse()?theme.m_clrShade:theme.m_clrPanel);
        const bool selected=hasFocus()||(popup&&popup->isVisible());
        p.setPen(QPen(selected?theme.m_clrAccent:theme.m_clrShade,1));
        p.drawRoundedRect(rect().adjusted(1,1,-1,-1),7,7);
        const auto box=rect().adjusted(11,0,-29,0);
        p.setPen(theme.m_clrInk);
        auto label=currentText();
        if (p.fontMetrics().horizontalAdvance(label)>box.width()&&label.startsWith("默认 · ")) {
            label=label.mid(5);
        }
        p.drawText(box,Qt::AlignVCenter,p.fontMetrics().elidedText(label,Qt::ElideRight,box.width()));
        p.setRenderHint(QPainter::Antialiasing,false);
        const int x=width()-17;
        const int y=height()/2-3;
        for (int i=0;i<3;++i) {
            p.fillRect(x-5+2*i,y+2*i,10-4*i,2,theme.m_clrAccent);
        }
    }
    void wheelEvent(QWheelEvent *event) override {
        event->ignore();
    }
};
