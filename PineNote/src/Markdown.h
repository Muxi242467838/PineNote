// Copyright (c) 2026 zaxen
// 按段落解析标题、清单、媒体、行内标记和代码着色。
#ifndef _PINENOTE_MARKDOWN_H_
#define _PINENOTE_MARKDOWN_H_
#include "DisplaySpacing.h"
#include "NoteImage.h"
#include "EditorFonts.h"
#include "CodeFence.h"
#include "InlineMarkup.h"

class Markdown : public QSyntaxHighlighter
{
public:
    QList<int> sizes{25,21,18,16,15,14,13,14,115};
    EditorFonts faces;
    EmptyCodeLines emptyCodeLines;
    mutable QHash<QRgb,QTextCharFormat> codeFormats;
    mutable int codeSize=0;
    mutable QColor codeShade;
    mutable EditorFonts codeFaces;
    Theme &m_objTheme;
    int m_nCaret=-1;
    int m_nOffset=0;
    // 只缓存光标所在段的边界。编辑、撤销、切换文档都会在重新高亮时重算。
    QTextBlock trackedBlock;
    int trackedRevision=-1;
    QList<InlineSpan> trackedSpans;
    int stableFrom=0;
    int stableThrough=-1;
    bool sameInlineRegion(const QTextBlock &block,int offset) const {
        return block==trackedBlock&&offset>=stableFrom&&offset<=stableThrough;
    }
    QString markerAt(const QTextBlock &block,const QString &text,int first,int last) const {
        if (m_bPlain||m_bLiteral||trackedBlock!=block||trackedRevision!=block.revision()) {
            return inlineAt(text,first,last).captured(1);
        }
        // 同一行反复拖选时，工具栏直接复用高亮器记录的区间。
        for (const auto &span:trackedSpans) {
            if (span.begin>first) {
                break;
            }
            if (span.covers(first,last)) {
                return span.marker;
            }
        }
        return {};
    }
    void trackSpan(int first,int last) {
        if (m_nOffset<first) {
            stableThrough=qMin(stableThrough,first-1);
        } else if (m_nOffset>last) {
            stableFrom=qMax(stableFrom,last+1);
        } else {
            stableFrom=qMax(stableFrom,first);
            stableThrough=qMin(stableThrough,last);
        }
    }
    bool m_bPlain=false;
    bool m_bLiteral=false;
    bool allowLocalImages=true;
    QString m_strRoot;
    // 只读预览仅允许访问邀请携带的图片，不能回退到本地路径。
    QHash<QString,QImage> sharedImages;
    // 原图按实际占用计费，允许缓存一张四千万像素的 32 位图片。
    QCache<QString,QImage> m_objImages{163840};
    Markdown(QTextDocument *_pDoc,Theme &_objTheme):QSyntaxHighlighter(_pDoc),m_objTheme(_objTheme)
    {
    }

    // 仅在特殊行保存绘制信息。滚动和光标闪烁时不用重新取出整段并匹配语法。
    struct Decoration final : QTextBlockUserData {
        enum Kind { Task,Done,Quote,Picture };
        Kind kind;
        int checkPosition;
        int bullet=0;
        QString imagePath;
        QSize imageSize;
        explicit Decoration(Kind type,int position=-1,QString path={}):
            kind(type),checkPosition(position),imagePath(std::move(path)) {}
    };

    class TableRow : public QTextBlockUserData
    {
    public:
        QList<Qt::Alignment> m_lstAlign;
        bool m_bHeader=false;
        bool m_bSeparator=false;
    };

    static bool IsSeparator(const QString &_strLine)
    {
        static const QRegularExpression s_reSep(R"(^\s*\|(\s*:?-{3,}:?\s*\|)+\s*$)");
        return s_reSep.match(_strLine).hasMatch();
    }

    // 表头从下一行取对齐规则，后续行沿用上一行的列定义，避免反复回溯。
    TableRow *ParseTable(const QString &_strLine)
    {
        if (!_strLine.startsWith('|')||!_strLine.endsWith('|')||_strLine.size()<3)
        {
            return nullptr;
        }
        const int c_nColumns=_strLine.count('|')-1;
        const auto c_strNext=currentBlock().next().text().trimmed();
        const auto *pPrev=dynamic_cast<TableRow*>(currentBlock().previous().userData());
        auto objRow=std::make_unique<TableRow>();
        if (IsSeparator(c_strNext)&&c_strNext.count('|')==c_nColumns+1)
        {
            objRow->m_bHeader=true;
            const auto c_lstCells=c_strNext.mid(1,c_strNext.size()-2).split('|');
            for (const auto &strCell:c_lstCells)
            {
                auto strAlign=strCell.trimmed();
                objRow->m_lstAlign.append(!strAlign.endsWith(':')?Qt::AlignLeft:(strAlign.startsWith(':')?Qt::AlignHCenter:Qt::AlignRight));
            }
        }
        else if (pPrev!=nullptr&&pPrev->m_lstAlign.size()==c_nColumns)
        {
            objRow->m_lstAlign=pPrev->m_lstAlign;
            objRow->m_bSeparator=pPrev->m_bHeader&&IsSeparator(_strLine);
        }
        else
        {
            return nullptr;
        }
        return objRow.release();
    }

    // 只预览本地图片。解码前先检查尺寸，按显示上限读取缩略图。
    QSize previewArea{600,480};
    int zoomPercent=100;
    bool hasPictures=false;
    static constexpr int imageGap=6;

    QSize pictureSize(QSize original) const {
        const auto available=previewArea.boundedTo(original*(zoomPercent/100.0)).expandedTo(QSize(1,1));
        return original.scaled(available,Qt::KeepAspectRatio).expandedTo(QSize(1,1));
    }

    void reservePicture(const QTextBlock &block,QSize original) {
        setBlockSpacing(document(),block,false,0,sizes[8],pictureSize(original).height()+2*imageGap);
    }

    QImage *Preview(const QString &_strLink)
    {
        // 好友发来的 Markdown 不能读取接收方电脑上的文件。
        if (!allowLocalImages) {
            auto image=sharedImages.find(_strLink);
            return image==sharedImages.end()?nullptr:&image.value();
        }
        const auto strPath=NoteImage::path(_strLink,m_strRoot);
        if (strPath.isEmpty()) {
            return nullptr;
        }
        if (auto cached=m_objImages.object(strPath)) {
            return cached;
        }
        auto objImage=NoteImage::read(strPath);
        if (objImage.isNull()) {
            return nullptr;
        }
        m_objImages.insert(strPath,new QImage(objImage),int(objImage.sizeInBytes()/1024)+1);
        return m_objImages.object(strPath);
    }

    QTextCharFormat Code(const QColor &_clrColor) const
    {
        // 同一主题内只有少量词法颜色，避免每个单词都重新解析字体和创建格式。
        if (codeSize!=sizes[6]||codeShade!=m_objTheme.m_clrShade||codeFaces!=faces) {
            codeFormats.clear();
            codeSize=sizes[6];
            codeShade=m_objTheme.m_clrShade;
            codeFaces=faces;
        }
        const auto key=_clrColor.rgba();
        const auto cached=codeFormats.constFind(key);
        if (cached!=codeFormats.cend()) {
            return cached.value();
        }
        QTextCharFormat format;
        format.setFontFamilies(faces.families(true));
        format.setFontPointSize(codeSize);
        format.setBackground(codeShade);
        format.setForeground(_clrColor);
        codeFormats.insert(key,format);
        return format;
    }

    // 非编辑区缩小语法标记，保留原始字符和光标位置。
    void Hide(int _nStart,int _nCount,int _nFirst=-1,int _nLast=-1)
    {
        const bool c_bActive=currentBlock().blockNumber()==m_nCaret&&(_nFirst<0||(m_nOffset>=_nFirst&&m_nOffset<=_nLast));
        if (m_bLiteral||c_bActive||_nCount<=0)
        {
            return;
        }
        QTextCharFormat objHide;
        objHide.setForeground(Qt::transparent);
        if (_nStart==0&&_nCount==currentBlock().text().size()&&(currentBlockState()>0||previousBlockState()>0))
        {
            // 折叠的围栏只需容纳语言徽标，代码字号变大时不应把徽标一起拉高。
            objHide.setFontPointSize(currentBlockState()>0?qBound(12,sizes[6],16):qBound(9,sizes[6]-3,13));
            setFormat(0,1,objHide);
            ++_nStart;
            --_nCount;
        }
        objHide.setFontPointSize(0.1);
        setFormat(_nStart,_nCount,objHide);
    }

    // 超长代码行保留统一代码字体，跳过代价较高的逐词匹配。
    void HighlightCode(const QString &_strLine)
    {
        setFormat(0,_strLine.size(),Code(m_objTheme.m_clrCode));
        if (_strLine.size()>8192)
        {
            return;
        }
        static const QRegularExpression s_reTokens(R"rx((//.*|/\*.*?\*/|#\s.*$)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(\b(?:if|else|return|for|while|class|new|const|public|private|def|import|from|function|let|var|true|false|null|async|await|using|namespace|switch|case|break|static)\b)|(\b(?:int|long|bool|float|char|double|string|void|auto|QString|[A-Z]\w+)\b)|(\b(?:0x[\da-fA-F]+|\d+(?:\.\d+)?)\b)|(\b\w+(?=\s*\())|(#\w+))rx");
        static const char *s_arrColor[][2]={{"#738778","#90ad9e"},{"#a24542","#f5ad99"},{"#8446a1","#d6a3ff"},{"#006866","#6de1d3"},{"#985400","#ffcf80"},{"#2158a0","#8fcaff"},{"#9a436e","#ff94cb"}};
        auto itMatch=s_reTokens.globalMatch(_strLine);
        while (itMatch.hasNext())
        {
            const auto c_objMatch=itMatch.next();
            const int c_nIndex=c_objMatch.lastCapturedIndex()-1;
            setFormat(c_objMatch.capturedStart(),c_objMatch.capturedLength(),Code(QColor(s_arrColor[c_nIndex][m_objTheme.m_clrPaper.lightness()<128])));
        }
    }

    // 先处理跨段落的围栏状态，代码中的标题和表格标记不能触发正文排版。
    void highlightBlock(const QString &_strLine) override
    {
        // Qt 会在替换行数据时释放原对象，先留下影响下一行的表格信息。
        const int oldState=currentBlockState();
        const auto oldRow=oldState<-1?dynamic_cast<const TableRow*>(currentBlockUserData()):nullptr;
        const auto oldAlign=oldRow?oldRow->m_lstAlign:QList<Qt::Alignment>();
        const bool wasHeader=oldRow&&oldRow->m_bHeader;
        setCurrentBlockUserData(nullptr);
        if (!m_bPlain&&_strLine.isEmpty()&&previousBlockState()>0) {
            const auto code=Code(m_objTheme.m_clrCode);
            emptyCodeLines.update(document(),currentBlock(),&code);
        } else {
            emptyCodeLines.update(document(),currentBlock());
        }
        if (m_bPlain)
        {
            setBlockSpacing(document(),currentBlock(),false,0,sizes[8]);
            setCurrentBlockState(-1);
            return;
        }
        const auto &objTheme=m_objTheme;
        int nFence=qMax(0,previousBlockState());
        const QString c_strTrim=_strLine.trimmed();
        const int opening=nFence>0?0:CodeFence::opening(c_strTrim);
        // 清单的隐藏前缀使用固定字宽。勾选不会移动文字，折行从正文处开始。
        static const QRegularExpression taskPattern(R"(^(\s*)[-+*]\s+\[([ xX])\](?:\s|$))");
        QRegularExpressionMatch task;
        qreal hanging=0;
        if (!nFence&&!opening&&_strLine.size()<=4096&&c_strTrim.size()>=5&&
            (c_strTrim.front()=='-'||c_strTrim.front()=='+'||c_strTrim.front()=='*')) {
            task=taskPattern.match(_strLine);
            if (task.hasMatch()&&!m_bLiteral&&currentBlock().blockNumber()!=m_nCaret) {
                const int size=qBound(6,(sizes[7]+1)/2,11);
                const QFont font(DesktopPlatform::defaults().codeFont,size);
                const QFontMetricsF metrics(font);
                hanging=qMin(96.0,metrics.horizontalAdvance(task.captured(),document()->defaultTextOption()));
                QTextCharFormat prefix;
                prefix.setFont(font);
                prefix.setForeground(Qt::transparent);
                setFormat(0,task.capturedLength(),prefix);
            }
        }
        // 新行会继承上一个段落的格式，离开清单和围栏时也要清理旧缩进。
        setBlockSpacing(document(),currentBlock(),!m_bLiteral&&opening>0,hanging,sizes[8]);
        if (nFence>0)
        {
            if (CodeFence::closing(c_strTrim,nFence))
            {
                setCurrentBlockState(0);
                setFormat(0,_strLine.size(),Code(objTheme.m_clrMuted));
                Hide(0,_strLine.size());
                return;
            }
            setCurrentBlockState(nFence);
            HighlightCode(_strLine);
            return;
        }
        if (opening>0)
        {
            setCurrentBlockState(opening);
            setFormat(0,_strLine.size(),Code(objTheme.m_clrMuted));
            Hide(0,_strLine.size());
            return;
        }
        setCurrentBlockState(0);
        if (_strLine.size()>4096)
        {
            return;
        }
        const bool track=!m_bLiteral&&currentBlock().blockNumber()==m_nCaret;
        if (track) {
            trackedBlock=currentBlock();
            trackedRevision=trackedBlock.revision();
            trackedSpans.clear();
            stableFrom=0;
            stableThrough=int(_strLine.size());
        }
        const bool inlineMarkup=mayHaveInlineMarkup(_strLine);
        if (!inlineMarkup&&!c_strTrim.startsWith('#')&&!_strLine.startsWith("> ")&&!c_strTrim.startsWith('|')) {
            return;
        }
        auto *pRow=ParseTable(c_strTrim);
        if (pRow!=nullptr)
        {
            setCurrentBlockUserData(pRow);
            // 只有列定义或表头身份改变才翻转状态，让 Qt 继续刷新后续行，直到相邻的独立表格。
            const bool same=wasHeader==pRow->m_bHeader&&oldAlign==pRow->m_lstAlign;
            setCurrentBlockState(same?oldState:(oldState==-2?-3:-2));
        }
        static const QRegularExpression s_reHeading("^ {0,3}(#{1,6})(?:\\s+|$)");
        const auto c_objHead=s_reHeading.match(_strLine);
        if (c_objHead.hasMatch())
        {

            QTextCharFormat objTitle;
            objTitle.setFontPointSize(sizes[c_objHead.capturedLength(1)-1]);
            if (!faces.title.isEmpty()) {
                objTitle.setFontFamilies(faces.families(false,true));
            }
            objTitle.setFontWeight(QFont::Bold);
            objTitle.setForeground(objTheme.m_clrAccent);
            setFormat(0,_strLine.size(),objTitle);
            Hide(0,c_objHead.capturedLength());
        }
        if (task.hasMatch()) {
            const bool checked=task.captured(2)!=" ";
            auto mark=new Decoration(checked?Decoration::Done:Decoration::Task,int(task.capturedStart(2)));
            mark->bullet=int(task.capturedLength(1));
            setCurrentBlockUserData(mark);
            if (checked) {
                QTextCharFormat done;
                done.setFontStrikeOut(true);
                done.setForeground(objTheme.m_clrMuted);
                setFormat(task.capturedLength(),_strLine.size()-task.capturedLength(),done);
            }
        }
        if (_strLine.startsWith("> "))
        {
            setCurrentBlockUserData(new Decoration(Decoration::Quote));
            setFormat(0,_strLine.size(),objTheme.m_clrCode);
            Hide(0,2);
        }
        // 光标移出后才隐藏图片和表格源码，首字符负责为绘制内容预留高度。
        if (!m_bLiteral&&m_nCaret!=currentBlock().blockNumber())
        {
            static const QRegularExpression s_rePic(R"(^!\[[^\]]*\]\((.+)\)$)");
            auto objPic=s_rePic.match(c_strTrim);
            if (objPic.hasMatch())
            {
                auto *pImage=Preview(objPic.captured(1));
                if (pImage!=nullptr)
                {
                    Hide(0,_strLine.size());
                    auto mark=new Decoration(Decoration::Picture,-1,objPic.captured(1));
                    mark->imageSize=pImage->size();
                    setCurrentBlockUserData(mark);
                    hasPictures=true;
                    reservePicture(currentBlock(),mark->imageSize);
                    return;
                }
            }
            if (pRow!=nullptr)
            {
                Hide(0,_strLine.size());
                QTextCharFormat objCell;
                objCell.setForeground(Qt::transparent);
                objCell.setFontPointSize(pRow->m_bSeparator?1:sizes[7]*1.5);
                setFormat(0,1,objCell);
                return;
            }
        }
        if (!inlineMarkup) {
            return;
        }
        auto itMatch=inlineSyntax().globalMatch(_strLine);
        while (itMatch.hasNext())
        {
            auto objMatch=itMatch.next();
            auto strMark=objMatch.captured(1);
            int nStart=objMatch.capturedStart();
            if (track) {
                trackSpan(nStart,int(objMatch.capturedEnd()));
                if (!strMark.isEmpty()) {
                    trackedSpans.append({nStart,int(objMatch.capturedEnd()),strMark});
                }
            }
            if (strMark.isEmpty())
            {
                setFormat(nStart,objMatch.capturedLength(),objTheme.m_clrAccent);
                Hide(nStart,1,nStart,objMatch.capturedEnd());
                Hide(objMatch.capturedEnd(3),objMatch.capturedEnd()-objMatch.capturedEnd(3),nStart,objMatch.capturedEnd());
                continue;
            }
            QTextCharFormat objStyle=format(nStart);
            if (strMark.startsWith(QChar(96)))
            {
                objStyle=Code(objTheme.m_clrCode);
                objStyle.setFontPointSize(sizes[7]);
            }
            else if (strMark=="~~")
            {
                objStyle.setFontStrikeOut(true);
            }
            else {
                if (isStrong(strMark)) {
                    objStyle.setFontWeight(QFont::Bold);
                }
                if (isEmphasis(strMark)) {
                    objStyle.setFontItalic(true);
                }
            }
            setFormat(nStart,objMatch.capturedLength(),objStyle);
            Hide(nStart,strMark.size(),nStart,objMatch.capturedEnd());
            Hide(objMatch.capturedEnd()-strMark.size(),strMark.size(),nStart,objMatch.capturedEnd());
        }
    }

};
#endif // _PINENOTE_MARKDOWN_H_
