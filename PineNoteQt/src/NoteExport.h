#pragma once
#include "WordNote.h"
#include <QPdfWriter>
#include <QPageSize>

// 排版副本不共享主窗口的光标、选区或撤销栈。长图和 PDF 复用相同的绘制路径。
class NoteExport {
    static constexpr int width=880, pad=40, maxHeight=16000;
    static constexpr int inner=width-2*pad;
    Theme &colors;
    Paper copy;
    int height=0;

    void renderSlice(QPainter &p,int start,int length) {
        auto scroll=copy.verticalScrollBar();
        scroll->setValue(start);
        const int offset=start-scroll->value();
        p.save();
        p.setClipRect(QRect(pad,pad,inner,length));
        copy.viewport()->render(&p,QPoint(pad,pad),QRegion(0,offset,inner,length));
        p.restore();
    }
    int pageEnd(int start,int limit) const {
        if (start+limit>=height) {
            return height;
        }
        auto layout=copy.document()->documentLayout();
        auto pos=layout->hitTest(QPointF(16,start+limit),Qt::FuzzyHit);
        auto block=copy.document()->findBlock(pos);
        if (block.isValid()) {
            // 第一行能跟语言标签一起放到下一页时，不把标签单独留在页尾。
            const auto previous=block.previous();
            if (previous.isValid()&&previous.userState()>0&&previous.previous().userState()<=0) {
                const int header=qFloor(layout->blockBoundingRect(previous).top());
                if (header>start&&header<=start+limit&&layout->blockBoundingRect(block).bottom()-header<=limit) {
                    return header;
                }
            }
            const auto top=layout->blockBoundingRect(block).top();
            const auto lines=block.layout();
            for (int i=lines->lineCount()-1;i>=0;--i) {
                int split=qFloor(top+lines->lineAt(i).y());
                if (split<=start+limit&&split>start) {
                    return split;
                }
            }
        }
        return start+limit;
    }
    bool pdf(QIODevice &device) {
        QPdfWriter writer(&device);
        writer.setCreator("PineNote");
        writer.setResolution(144);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(0,0,0,0));
        QPainter painter(&writer);
        if (!painter.isActive()) {
            return false;
        }
        const int pageHeight=qRound(double(width)*writer.height()/writer.width());
        for (int offset=0;offset<height;) {
            if (offset>0&&!writer.newPage()) {
                return false;
            }
            int end=pageEnd(offset,pageHeight-2*pad);
            painter.save();
            painter.scale(double(writer.width())/width,double(writer.height())/pageHeight);
            painter.fillRect(QRect(0,0,width,pageHeight),colors.m_clrPaper);
            renderSlice(painter,offset,end-offset);
            painter.restore();
            offset=end;
        }
        return painter.end();
    }
public:
    NoteExport(Theme &theme,const Paper &source):colors(theme),copy(theme,nullptr) {
        copy.setAttribute(Qt::WA_DontShowOnScreen);
        copy.setReadOnly(true);
        copy.setFocusPolicy(Qt::NoFocus);
        copy.setCursorWidth(0);
        copy.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        copy.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        copy.setFixedSize(inner,1400);
        copy.m_pSyntax->sizes=source.m_pSyntax->sizes;
        copy.m_pSyntax->faces=source.m_pSyntax->faces;
        copy.m_pSyntax->m_strRoot=source.m_pSyntax->m_strRoot;
        copy.show();
        copy.loadNote(source.document()->toRawText().replace(QChar::ParagraphSeparator,'\n'),false,false);
        height=qCeil(copy.document()->documentLayout()->documentSize().height());
    }
    int imageHeight() const {
        return height+2*pad;
    }
    QImage picture(QString &error) {
        if (imageHeight()>maxHeight) {
            error=QString("排版后高度为 %1 像素，超过长图上限 16,000 像素。可以分段导出或选择 PDF。").arg(imageHeight());
            return {};
        }
        QImage output(width,imageHeight(),QImage::Format_RGB32);
        if (output.isNull()) {
            error="没有足够内存生成长图。";
            return {};
        }
        output.fill(colors.m_clrPaper);
        QPainter p(&output);
        for (int offset=0;offset<height;offset+=1200) {
            p.save();
            p.translate(0,offset);
            renderSlice(p,offset,qMin(1200,height-offset));
            p.restore();
        }
        p.end();
        return output;
    }
    bool write(const QString &file,QString &error) {
        QSaveFile out(file);
        if (!out.open(QIODevice::WriteOnly)) {
            error=out.errorString();
            return false;
        }
        bool ok=false;
        const auto ext=QFileInfo(file).suffix().toLower();
        if (ext=="pdf") {
            ok=pdf(out);
        } else if (ext=="docx") {
            QBuffer data;
            if (data.open(QIODevice::ReadWrite)) {
                QZipWriter zip(&data);
                WordNote doc(*copy.m_pSyntax,zip);
                ok=doc.write()&&out.write(data.data())==data.size();
            }
        } else if (ext=="png"||ext=="jpg"||ext=="jpeg") {
            auto img=picture(error);
            ok=!img.isNull()&&img.save(&out,ext=="png"?"PNG":"JPEG",ext=="png"?-1:94);
        }
        if (!ok||!out.commit()) {
            if (error.isEmpty()) {
                error=out.error()==QFileDevice::NoError?"无法生成所选格式。":out.errorString();
            }
            return false;
        }
        return true;
    }
};