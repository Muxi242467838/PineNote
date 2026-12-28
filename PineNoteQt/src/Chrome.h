#pragma once
#include "Base.h"
#include <type_traits>

// 用整数物理像素画点阵，避免 Windows 125% / 150% 时对小图二次插值。
class PixelIcon final : public QIconEngine {
    QString pattern;
    QColor ink, accent;
public:
    PixelIcon(QString rows, QColor fg, QColor secondary)
        : pattern(std::move(rows)), ink(fg), accent(secondary) {}

    QIconEngine *clone() const override {
        return new PixelIcon(pattern, ink, accent);
    }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal ratio) override {
        const QSize physically = size * ratio;
        if (physically.isEmpty() || pattern.isEmpty()) {
            return {};
        }
        const int cells = qMax(pattern.section('/',0,0).size(), pattern.count('/')+1);
        const qreal step=qMin(2.*ratio,qreal(qMin(physically.width(),physically.height()))/cells);
        const auto rows=pattern.split('/');
        const int x0=qRound((physically.width()-rows.first().size()*step)/2);
        const int y0=qRound((physically.height()-rows.size()*step)/2);
        QPixmap image(physically);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        if (mode==QIcon::Disabled) {
            painter.setOpacity(0.43);
        }
        for (int y=0;y<rows.size();++y) {
            for (int x=0;x<rows[y].size();++x) {
                if (rows[y][x]=='.') {
                    continue;
                }
                const auto color=rows[y][x]=='#'&&state!=QIcon::On?ink:accent;
                painter.fillRect(x0+qRound(x*step),y0+qRound(y*step),qRound((x+1)*step)-qRound(x*step),qRound((y+1)*step)-qRound(y*step),color);
            }
        }
        painter.end();
        image.setDevicePixelRatio(ratio);
        return image;
    }
    QPixmap pixmap(const QSize &size,QIcon::Mode mode,QIcon::State state) override {
        return scaledPixmap(size,mode,state,1.);
    }
    void paint(QPainter *p,const QRect &rect,QIcon::Mode mode,QIcon::State state) override {
        p->drawPixmap(rect.topLeft(),scaledPixmap(rect.size(),mode,state,p->device()->devicePixelRatioF()));
    }
};

// 大纲和文件树共用像素箭头，分支区域整块铺底，避免系统选中色从圆角外露出。
template<class Tree>
class PixelTree final : public Tree
{
    const Theme &m_objTheme;
public:
    PixelTree(const Theme &_objTheme,QWidget *_pParent):Tree(_pParent),m_objTheme(_objTheme)
    {
        this->setRootIsDecorated(true);
        this->setIndentation(22);
    }

    // 保留树控件的折叠操作，只替换分支箭头的绘制。
    void drawBranches(QPainter *_pPainter,const QRect &_rcArea,const QModelIndex &_objIndex) const override
    {
        if (!_pPainter||!_objIndex.isValid()||_rcArea.isEmpty())
        {
            return;
        }
        _pPainter->fillRect(_rcArea,m_objTheme.m_clrPanel);
        const bool c_bParent=this->model()->hasChildren(_objIndex);
        const bool c_bRight=c_bParent&&!this->isExpanded(_objIndex);
        QColor clrInk=this->currentIndex()==_objIndex?m_objTheme.m_clrAccent:m_objTheme.m_clrMuted;
        const int c_nX=_rcArea.right()-this->indentation()/2;
        const int c_nY=_rcArea.center().y();
        if (!c_bParent) {
            if constexpr (std::is_same_v<Tree,QTreeWidget>) {
                _pPainter->fillRect(c_nX-2,c_nY-2,4,4,clrInk);
            }
            return;
        }
        for (int n=0;n<4;++n)
        {
            const int c_nSpan=(7-2*n)*2;
            const int c_nOffset=(n-2)*2;
            if (c_bRight)
            {
                _pPainter->fillRect(c_nX+c_nOffset,c_nY-c_nSpan/2,2,c_nSpan,clrInk);
            }
            else
            {
                _pPainter->fillRect(c_nX-c_nSpan/2,c_nY+c_nOffset,c_nSpan,2,clrInk);
            }
        }
    }
};

class TitleStrip final : public QWidget {
    QMainWindow *host;
    QToolButton *maximize;
    QLabel *documentName;
    QString title;
    void toggleSize() {
        host->isMaximized() ? host->showNormal() : host->showMaximized();
    }
    void updateCaption() {
        documentName->setText(documentName->fontMetrics().elidedText(title,Qt::ElideMiddle,qMax(60,width()-345)));
    }
protected:
    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button()==Qt::LeftButton) {
            toggleSize();
        }
    }
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button()==Qt::LeftButton && host->windowHandle()) {
            host->windowHandle()->startSystemMove();
        }
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        updateCaption();
    }
    bool eventFilter(QObject *target,QEvent *event) override {
        if (target==host && event->type()==QEvent::WindowStateChange) {
            maximize->setText(host->isMaximized()?"❐":"□");
            maximize->setToolTip(host->isMaximized()?"还原":"最大化");
        }
        return false;
    }
public:
    explicit TitleStrip(QMainWindow *parent): QWidget(parent),host(parent) {
        setObjectName("titleStrip");
        setAttribute(Qt::WA_StyledBackground);
        setFixedHeight(40);
        auto row=new QHBoxLayout(this);
        row->setContentsMargins(16,0,4,0);
        row->setSpacing(4);
        auto logo=new QLabel(this);
        logo->setPixmap(host->windowIcon().pixmap(QSize(20,20),devicePixelRatioF()));
        row->addWidget(logo);
        auto brand=new QLabel(" PineNote",this);
        brand->setObjectName("brand");
        row->addWidget(brand);
        row->addStretch();
        documentName=new QLabel(this);
        documentName->setTextFormat(Qt::PlainText);
        documentName->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(documentName);
        row->addStretch();
        auto control=[&](const QString &glyph,const QString &name) {
            auto button=new QToolButton(this);
            button->setFixedSize(40,32);
            button->setFocusPolicy(Qt::NoFocus);
            button->setText(glyph);
            button->setToolTip(name);
            button->setAccessibleName(name);
            row->addWidget(button);
            return button;
        };
        auto minimize=control("−","最小化");
        maximize=control("□","最大化");
        auto close=control("×","关闭");
        close->setObjectName("closeWindow");
        connect(minimize,&QToolButton::clicked,host,&QWidget::showMinimized);
        connect(maximize,&QToolButton::clicked,this,&TitleStrip::toggleSize);
        connect(close,&QToolButton::clicked,host,&QWidget::close);
        connect(host,&QWidget::windowTitleChanged,this,[this](const QString &text){
            title=text.section("  —  ",0,0);
            updateCaption();
        });
        host->installEventFilter(this);
    }
};

// 无框窗口只在边缘接管鼠标，正文、滚动条和标题按钮仍由各自控件处理。
class ResizeEdge final : public QWidget {
    Qt::Edges edges;
public:
    ResizeEdge(QWidget *parent,Qt::Edges direction):QWidget(parent),edges(direction) {
        setAttribute(Qt::WA_NoSystemBackground);
        setCursor(direction==Qt::LeftEdge||direction==Qt::RightEdge?Qt::SizeHorCursor:
            direction==Qt::TopEdge||direction==Qt::BottomEdge?Qt::SizeVerCursor:
            direction==(Qt::LeftEdge|Qt::TopEdge)||direction==(Qt::RightEdge|Qt::BottomEdge)?Qt::SizeFDiagCursor:Qt::SizeBDiagCursor);
        parent->installEventFilter(this);
    }
    bool eventFilter(QObject *parent,QEvent *event) override {
        if (event->type()==QEvent::Resize || event->type()==QEvent::Show || event->type()==QEvent::WindowStateChange) {
            auto host=static_cast<QWidget*>(parent);
            const bool corner=(edges&(Qt::LeftEdge|Qt::RightEdge)) && (edges&(Qt::TopEdge|Qt::BottomEdge));
            const int grip=corner?7:3;
            const int w=host->width(), h=host->height();
            setGeometry(edges&Qt::LeftEdge?0:edges&Qt::RightEdge?w-grip:7,
                        edges&Qt::TopEdge?0:edges&Qt::BottomEdge?h-grip:7,
                        edges&(Qt::LeftEdge|Qt::RightEdge)?grip:w-14,
                        edges&(Qt::TopEdge|Qt::BottomEdge)?grip:h-14);
            setVisible(!host->isMaximized()&&!host->isFullScreen());
            raise();
        }
        return false;
    }
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button()==Qt::LeftButton && window()->windowHandle()) {
            window()->windowHandle()->startSystemResize(edges);
        }
    }
    static void install(QWidget *window) {
        for (const auto direction:QList<Qt::Edges>{Qt::LeftEdge,Qt::RightEdge,Qt::TopEdge,Qt::BottomEdge,
            Qt::LeftEdge|Qt::TopEdge,Qt::LeftEdge|Qt::BottomEdge,Qt::RightEdge|Qt::TopEdge,Qt::RightEdge|Qt::BottomEdge}) {
            new ResizeEdge(window,direction);
        }
    }
};