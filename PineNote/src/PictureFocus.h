#pragma once
#include "Base.h"

// 原图在编辑区内查看，不移动文档光标，也不改变排版。
class PictureFocus final : public QWidget {
    QImage image;
    QColor background;
    QPointF origin;
    QPointF press;
    QPointF last;
    qreal zoom=1;
    bool moved=true;

    void constrain() {
        const auto scale=zoom/devicePixelRatioF();
        auto bound=[](qreal pos,qreal space) {
            return space>=0?space/2:qBound(space,pos,0.0);
        };
        origin.setX(bound(origin.x(),width()-image.width()*scale));
        origin.setY(bound(origin.y(),height()-image.height()*scale));
        update();
    }

    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(),background);
        const auto ratio=devicePixelRatioF();
        const QPointF snapped=QPointF((origin*ratio).toPoint())/ratio;
        painter.setRenderHint(QPainter::SmoothPixmapTransform,zoom!=1);
        painter.drawImage(QRectF(snapped,QSizeF(image.size())*(zoom/ratio)),image);
    }
    void resizeEvent(QResizeEvent *) override {
        constrain();
    }
    void mousePressEvent(QMouseEvent *event) override {
        press=event->position();
        last=press;
        moved=false;
        setCursor(Qt::ClosedHandCursor);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        if (!(event->buttons()&Qt::LeftButton)) {
            return;
        }
        if (!moved&&(event->position()-press).manhattanLength()<QApplication::startDragDistance()) {
            return;
        }
        moved=true;
        origin+=event->position()-last;
        last=event->position();
        constrain();
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        setCursor(Qt::OpenHandCursor);
        if (!moved) {
            close();
        }
    }
    void wheelEvent(QWheelEvent *event) override {
        const auto delta=event->angleDelta().y();
        if (delta) {
            const auto next=qBound(0.1,zoom*qPow(1.2,delta/120.0),6.0);
            origin=event->position()+(origin-event->position())*(next/zoom);
            zoom=next;
            constrain();
        }
        event->accept();
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key()==Qt::Key_Escape) {
            close();
        } else {
            QWidget::keyPressEvent(event);
        }
    }
public:
    PictureFocus(QWidget *parent,const QImage &source,QColor color,QPointF focus):
        QWidget(parent),image(source),background(color) {
        setObjectName("pictureFocus");
        setAttribute(Qt::WA_DeleteOnClose);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::OpenHandCursor);
        setGeometry(parent->rect());
        origin=QPointF(rect().center())-focus/devicePixelRatioF();
        auto hint=new QLabel("滚轮缩放  ·  拖动查看  ·  单击或 Esc 返回",this);
        hint->setObjectName("zoomHint");
        hint->setAttribute(Qt::WA_TransparentForMouseEvents);
        hint->adjustSize();
        hint->move(12,12);
        show();
        setFocus();
    }
};
