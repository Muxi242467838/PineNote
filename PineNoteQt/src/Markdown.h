/**
 * Copyright (c) 2026 zaxen
 * @file Markdown.h
 * @brief 按段落解析标题、清单、媒体、行内标记和代码着色
 * @author zaxen
 * @date 2026-12-26
 * @version 开发中
 * @note 按段落解析标题、清单、媒体、行内标记和代码着色
 */
#ifndef _PINENOTE_MARKDOWN_H_ // 防止重复包含
#define _PINENOTE_MARKDOWN_H_ ///< 头文件保护
#include "DisplaySpacing.h"
#include "EditorFonts.h"
#include "CodeFence.h"
#include "InlineMarkup.h" // 引入"Base.h"接口

class Markdown : public QSyntaxHighlighter ///< 高亮独立于原始文本及撤销栈
{ // 开始处理
public: ///< 由编辑器管理状态
    QList<int> sizes{25,21,18,16,15,14,13,14,115};
    EditorFonts faces;
    EmptyCodeLines emptyCodeLines;
    mutable QHash<QRgb,QTextCharFormat> codeFormats;
    mutable int codeSize=0;
    mutable QColor codeShade;
    mutable EditorFonts codeFaces;
    Theme &m_objTheme; ///< 共享主题
    int m_nCaret=-1; ///< 当前展开行
    int m_nOffset=0; ///< 当前段落内偏移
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
    bool m_bPlain=false; ///< 轻量源码
    bool m_bLiteral=false; ///< 完整标记
    QString m_strRoot; ///< 图片解析目录
    QCache<QString,QImage> m_objImages{32768}; ///< 缩略图缓存上限为三十二兆
    /**
     * @brief 绑定编辑器文档
     * @param [IN] _pDoc 文档
     * @param [IN,OUT] _objTheme 当前主题
     * @return 无
     * @note 绑定编辑器文档
     */
    Markdown(QTextDocument *_pDoc,Theme &_objTheme):QSyntaxHighlighter(_pDoc),m_objTheme(_objTheme) ///< 文档拥有高亮器
    { // 开始处理
    } // 结束当前作用域

    // 仅在特殊行保存绘制信息。滚动和光标闪烁时不用重新取出整段并匹配语法。
    struct Decoration final : QTextBlockUserData {
        enum Kind { Task,Done,Quote,Picture };
        Kind kind;
        int checkPosition;
        int bullet=0;
        QString imagePath;
        explicit Decoration(Kind type,int position=-1,QString path={}):
            kind(type),checkPosition(position),imagePath(std::move(path)) {}
    };

    class TableRow : public QTextBlockUserData ///< 段落负责释放表格元数据
    { // 开始处理
    public: ///< 绘制层按单元格读取
        QList<Qt::Alignment> m_lstAlign; ///< 从分隔行继承对齐方式
        bool m_bHeader=false; ///< 首行
        bool m_bSeparator=false; ///< 原文分隔行
    }; // 结束当前作用域

    /**
     * @brief 检查管线表格的分隔行
     * @param [IN] _strLine 当前行
     * @return 是否有效
     * @note 检查管线表格的分隔行
     */
    static bool IsSeparator(const QString &_strLine)
    { // 开始处理
        static const QRegularExpression s_reSep(R"(^\s*\|(\s*:?-{3,}:?\s*\|)+\s*$)"); ///< 每个单元至少三条横线
        return s_reSep.match(_strLine).hasMatch(); ///< 保留左右冒号
    } // 结束当前作用域

    /**
     * @brief 根据相邻行识别表格，避免逐行回溯
     * @param [IN] _strLine 当前行
     * @return 表格信息或空
     * @note 根据相邻行识别表格，避免逐行回溯
     */
    TableRow *ParseTable(const QString &_strLine)
    { // 开始处理
        if (!_strLine.startsWith('|')||!_strLine.endsWith('|')||_strLine.size()<3) ///< 普通文本
        { // 开始处理
            return nullptr; ///< 跳过表格
        } // 结束当前作用域
        const int c_nColumns=_strLine.count('|')-1; ///< 保留空单元格
        const auto c_strNext=currentBlock().next().text().trimmed(); ///< 预读一行
        const auto *pPrev=dynamic_cast<TableRow*>(currentBlock().previous().userData()); ///< 上一行状态
        auto objRow=std::make_unique<TableRow>(); ///< 失败分支自动释放
        if (IsSeparator(c_strNext)&&c_strNext.count('|')==c_nColumns+1) ///< 表头紧邻分隔行
        { // 开始处理
            objRow->m_bHeader=true; ///< 记录表头
            const auto c_lstCells=c_strNext.mid(1,c_strNext.size()-2).split('|'); ///< 对齐定义
            for (const auto &strCell:c_lstCells) ///< 每列独立配置
            { // 开始处理
                auto strAlign=strCell.trimmed(); ///< 去空白
                objRow->m_lstAlign.append(!strAlign.endsWith(':')?Qt::AlignLeft:(strAlign.startsWith(':')?Qt::AlignHCenter:Qt::AlignRight)); ///< 左中右
            } // 结束当前作用域
        } // 结束当前作用域
        else if (pPrev!=nullptr&&pPrev->m_lstAlign.size()==c_nColumns) ///< 连续等宽行
        { // 开始处理
            objRow->m_lstAlign=pPrev->m_lstAlign; ///< 隐式共享同一份列信息
            objRow->m_bSeparator=pPrev->m_bHeader&&IsSeparator(_strLine); ///< 分隔行折叠
        } // 结束当前作用域
        else ///< 单独的竖线文本
        { // 开始处理
            return nullptr; ///< 保留原始内容
        } // 结束当前作用域
        return objRow.release(); ///< 移交给段落
    } // 结束当前作用域

    /**
     * @brief 读取本地图片缩略图
     * @param [IN] _strLink 图片相对地址
     * @return 缓存指针或空
     * @note 读取本地图片缩略图
     */
    QImage *Preview(const QString &_strLink)
    { // 开始处理
        QString strPath=QUrl::fromPercentEncoding(_strLink.toUtf8()); ///< 解码文件名
        if (strPath.startsWith("//")||strPath.startsWith("\\")||strPath.contains("://")) ///< 禁止远程内容
        { // 开始处理
            return nullptr; ///< 只支持本地图片
        } // 结束当前作用域
        strPath=QDir(m_strRoot).absoluteFilePath(strPath); ///< 拼接笔记目录
        if (m_objImages.contains(strPath)) ///< 复用已有缓存
        { // 开始处理
            return m_objImages.object(strPath); ///< 不转移所有权
        } // 结束当前作用域
        QImageReader objReader(strPath); ///< 按文件头检测格式
        const auto c_szImage=objReader.size(); ///< 先核对尺寸
        if (!c_szImage.isValid()||qint64(c_szImage.width())*c_szImage.height()>40000000) ///< 避免超大位图
        { // 开始处理
            return nullptr; ///< 显示替代文本
        } // 结束当前作用域
        if (c_szImage.height()>380||c_szImage.width()>1200) ///< 缩小预览
        { // 开始处理
            objReader.setScaledSize(c_szImage.scaled(1200,380,Qt::KeepAspectRatio)); ///< 保持纵横比
        } // 结束当前作用域
        QImage objImage=objReader.read(); ///< 解码本地内容
        if (objImage.isNull()) ///< 文件格式不支持
        { // 开始处理
            return nullptr; ///< 保留原文
        } // 结束当前作用域
        m_objImages.insert(strPath,new QImage(objImage),int(objImage.sizeInBytes()/1024)+1); ///< 缓存拥有图像
        return m_objImages.object(strPath); ///< 返回当前缓存
    } // 结束当前作用域

    /**
     * @brief 设置定长代码字体
     * @param [IN] _clrColor 文字颜色
     * @return 字符格式
     * @note 设置定长代码字体
     */
    QTextCharFormat Code(const QColor &_clrColor) const
    { // 开始处理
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
    } // 结束当前作用域

    /**
     * @brief 缩小非活动语法标记
     * @param [IN] _nStart 起点
     * @param [IN] _nCount 长度
     * @param [IN] _nFirst 行内内容起点
     * @param [IN] _nLast 行内内容终点
     * @return 无
     * @note 缩小非活动语法标记
     */
    void Hide(int _nStart,int _nCount,int _nFirst=-1,int _nLast=-1)
    { // 开始处理
        const bool c_bActive=currentBlock().blockNumber()==m_nCaret&&(_nFirst<0||(m_nOffset>=_nFirst&&m_nOffset<=_nLast)); ///< 只展开光标所在片段
        if (m_bLiteral||c_bActive||_nCount<=0) ///< 编辑行保留语法
        { // 开始处理
            return; ///< 不更改源文档
        } // 结束当前作用域
        QTextCharFormat objHide; ///< 仅在排版层隐藏
        objHide.setForeground(Qt::transparent); ///< 原样保留字符
        if (_nStart==0&&_nCount==currentBlock().text().size()&&(currentBlockState()>0||previousBlockState()>0)) ///< 围栏保留真实行高
        { // 开始处理
            // 折叠的围栏只需容纳语言徽标，代码字号变大时不应把徽标一起拉高。
            objHide.setFontPointSize(currentBlockState()>0?qBound(12,sizes[6],16):qBound(9,sizes[6]-3,13)); ///< 用首字符撑开语言标签和底边
            setFormat(0,1,objHide); ///< 透明占位不改原文
            ++_nStart; ///< 跳过首字符
            --_nCount; ///< 其余标记压缩
        } // 结束当前作用域
        objHide.setFontPointSize(0.1); ///< 压缩占位
        setFormat(_nStart,_nCount,objHide); ///< 应用于当前行
    } // 结束当前作用域

    /**
     * @brief 为围栏内容按词着色
     * @param [IN] _strLine 当前源行
     * @return 无
     * @note 为围栏内容按词着色
     */
    void HighlightCode(const QString &_strLine)
    { // 开始处理
        setFormat(0,_strLine.size(),Code(m_objTheme.m_clrCode)); ///< 基础样式
        if (_strLine.size()>8192) ///< 极长行限制词法扫描
        { // 开始处理
            return; ///< 保持原文
        } // 结束当前作用域
        static const QRegularExpression s_reTokens(R"rx((//.*|/\*.*?\*/|#\s.*$)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(\b(?:if|else|return|for|while|class|new|const|public|private|def|import|from|function|let|var|true|false|null|async|await|using|namespace|switch|case|break|static)\b)|(\b(?:int|long|bool|float|char|double|string|void|auto|QString|[A-Z]\w+)\b)|(\b(?:0x[\da-fA-F]+|\d+(?:\.\d+)?)\b)|(\b\w+(?=\s*\())|(#\w+))rx"); ///< 先匹配注释和字符串
        static const char *s_arrColor[][2]={{"#738778","#90ad9e"},{"#a24542","#f5ad99"},{"#8446a1","#d6a3ff"},{"#006866","#6de1d3"},{"#985400","#ffcf80"},{"#2158a0","#8fcaff"},{"#9a436e","#ff94cb"}}; ///< 明暗双套配色
        auto itMatch=s_reTokens.globalMatch(_strLine); ///< 只扫描一次
        while (itMatch.hasNext()) ///< 按匹配依次处理
        { // 开始处理
            const auto c_objMatch=itMatch.next(); ///< 取得词法区间
            const int c_nIndex=c_objMatch.lastCapturedIndex()-1; ///< 分组对应颜色
            setFormat(c_objMatch.capturedStart(),c_objMatch.capturedLength(),Code(QColor(s_arrColor[c_nIndex][m_objTheme.m_clrPaper.lightness()<128]))); ///< 主题着色
        } // 结束当前作用域
    } // 结束当前作用域

    /**
     * @brief 按行更新 Markdown 样式并传播代码围栏状态
     * @param [IN] _strLine 当前行
     * @return 无
     * @note 按行更新 Markdown 样式并传播代码围栏状态
     */
    void highlightBlock(const QString &_strLine) override
    { // 开始处理
        setCurrentBlockUserData(nullptr); ///< 清除原有表格或装饰信息
        if (!m_bPlain&&_strLine.isEmpty()&&previousBlockState()>0) {
            const auto code=Code(m_objTheme.m_clrCode);
            emptyCodeLines.update(document(),currentBlock(),&code);
        } else {
            emptyCodeLines.update(document(),currentBlock());
        }
        if (m_bPlain) ///< 轻量模式跳过解析
        { // 开始处理
            setBlockSpacing(document(),currentBlock());
            setCurrentBlockState(-1);
            return; ///< 使用编辑器默认样式
        } // 结束当前作用域
        const auto &objTheme=m_objTheme; ///< 共享当前颜色
        int nFence=qMax(0,previousBlockState()); ///< 正数编码围栏种类和长度
        const QString c_strTrim=_strLine.trimmed(); ///< 识别缩进后的围栏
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
        setBlockSpacing(document(),currentBlock(),!m_bLiteral&&opening>0,hanging);
        if (nFence>0) ///< 代码正文
        { // 开始处理
            if (CodeFence::closing(c_strTrim,nFence)) ///< 闭合围栏
            { // 开始处理
                setCurrentBlockState(0); ///< 恢复正文
                setFormat(0,_strLine.size(),Code(objTheme.m_clrMuted)); ///< 围栏弱化
                Hide(0,_strLine.size()); ///< 非活动行折叠
                return; ///< 结束处理
            } // 结束当前作用域
            setCurrentBlockState(nFence); ///< 保留状态
            HighlightCode(_strLine); ///< 执行词法扫描
            return; ///< 不解析代码中的标题
        } // 结束当前作用域
        if (opening>0) ///< 打开代码块
        { // 开始处理
            setCurrentBlockState(opening); ///< 记录围栏
            setFormat(0,_strLine.size(),Code(objTheme.m_clrMuted)); ///< 保留源码颜色
            Hide(0,_strLine.size()); ///< 语言由覆盖层显示
            return; ///< 跳过行内解析
        } // 结束当前作用域
        setCurrentBlockState(0); ///< 普通行
        if (_strLine.size()>4096) ///< 防止长行正则阻塞
        { // 开始处理
            return; ///< 原样展示
        } // 结束当前作用域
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
        auto *pRow=ParseTable(c_strTrim); ///< 一次解析得到列属性
        if (pRow!=nullptr) ///< 当前行为有效表格
        { // 开始处理
            setCurrentBlockUserData(pRow); ///< 文档接管元数据
            setCurrentBlockState(-2-int(pRow->m_lstAlign.size())); ///< 负数标记列数，不与代码围栏冲突
        } // 结束当前作用域
        static const QRegularExpression s_reHeading("^ {0,3}(#{1,6})(?:\\s+|$)"); ///< 标题前缀
        const auto c_objHead=s_reHeading.match(_strLine); ///< 解析层级
        if (c_objHead.hasMatch()) ///< 标题
        { // 开始处理

            QTextCharFormat objTitle; ///< 标题样式
            objTitle.setFontPointSize(sizes[c_objHead.capturedLength(1)-1]); ///< 按级别放大
            if (!faces.title.isEmpty()) {
                objTitle.setFontFamilies(faces.families(false,true));
            }
            objTitle.setFontWeight(QFont::Bold); ///< 强调标题
            objTitle.setForeground(objTheme.m_clrAccent); ///< 主题强调色
            setFormat(0,_strLine.size(),objTitle); ///< 全行着色
            Hide(0,c_objHead.capturedLength()); ///< 折叠前缀
        } // 结束当前作用域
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
        if (_strLine.startsWith("> ")) ///< 引用前缀
        { // 开始处理
            setCurrentBlockUserData(new Decoration(Decoration::Quote));
            setFormat(0,_strLine.size(),objTheme.m_clrCode); ///< 引用文字
            Hide(0,2); ///< 以色条代替前缀
        } // 结束当前作用域
        if (!m_bLiteral&&m_nCaret!=currentBlock().blockNumber()) ///< 非编辑媒体块
        { // 开始处理
            static const QRegularExpression s_rePic(R"(^!\[[^\]]*\]\((.+)\)$)"); ///< 独立图片
            auto objPic=s_rePic.match(c_strTrim); ///< 提取路径
            if (objPic.hasMatch()) ///< 尝试加载图片
            { // 开始处理
                auto *pImage=Preview(objPic.captured(1)); ///< 取缓存
                if (pImage!=nullptr) ///< 文件可读
                { // 开始处理
                    Hide(0,_strLine.size()); ///< 隐藏源语法
                    setCurrentBlockUserData(new Decoration(Decoration::Picture,-1,objPic.captured(1)));
                    QTextCharFormat objHeight; ///< 以首字符保留图片高度
                    objHeight.setFontPointSize((pImage->height()+16)*0.75); ///< 预留上下边距
                    objHeight.setForeground(Qt::transparent); ///< 不显示占位符
                    setFormat(0,1,objHeight); ///< 使用文档自身排版
                    return; ///< 图片独占
                } // 结束当前作用域
            } // 结束当前作用域
            if (pRow!=nullptr) ///< 标准表格
            { // 开始处理
                Hide(0,_strLine.size()); ///< 绘制层处理单元格
                QTextCharFormat objCell; ///< 预留表行
                objCell.setForeground(Qt::transparent); ///< 隐藏竖线
                objCell.setFontPointSize(pRow->m_bSeparator?1:sizes[7]*1.5); ///< 随正文调整表格高度
                setFormat(0,1,objCell); ///< 保留首字符
                return; ///< 结束解析
            } // 结束当前作用域
        } // 结束当前作用域
        if (!inlineMarkup) {
            return;
        }
        auto itMatch=inlineSyntax().globalMatch(_strLine);
        while (itMatch.hasNext()) ///< 逐个处理
        { // 开始处理
            auto objMatch=itMatch.next(); ///< 当前标记
            auto strMark=objMatch.captured(1); ///< 起止符
            int nStart=objMatch.capturedStart();
            if (track) {
                trackSpan(nStart,int(objMatch.capturedEnd()));
                if (!strMark.isEmpty()) {
                    trackedSpans.append({nStart,int(objMatch.capturedEnd()),strMark});
                }
            }
            if (strMark.isEmpty()) ///< 超链接
            { // 开始处理
                setFormat(nStart,objMatch.capturedLength(),objTheme.m_clrAccent); ///< 链接颜色
                Hide(nStart,1,nStart,objMatch.capturedEnd()); ///< 隐藏左括号
                Hide(objMatch.capturedEnd(3),objMatch.capturedEnd()-objMatch.capturedEnd(3),nStart,objMatch.capturedEnd()); ///< 折叠地址
                continue; ///< 下一标记
            } // 结束当前作用域
            QTextCharFormat objStyle=format(nStart); ///< 保留标题和任务原有格式
            if (strMark.startsWith(QChar(96))) ///< 行内代码
            { // 开始处理
                objStyle=Code(objTheme.m_clrCode);
                objStyle.setFontPointSize(sizes[7]); ///< 等宽字体
            } // 结束当前作用域
            else if (strMark=="~~") ///< 删除线
            { // 开始处理
                objStyle.setFontStrikeOut(true); ///< 标记删除
            } // 结束当前作用域
            else {
                if (isStrong(strMark)) {
                    objStyle.setFontWeight(QFont::Bold);
                }
                if (isEmphasis(strMark)) {
                    objStyle.setFontItalic(true);
                }
            }
            setFormat(nStart,objMatch.capturedLength(),objStyle); ///< 定位样式
            Hide(nStart,strMark.size(),nStart,objMatch.capturedEnd()); ///< 开头
            Hide(objMatch.capturedEnd()-strMark.size(),strMark.size(),nStart,objMatch.capturedEnd()); ///< 结尾
        } // 结束当前作用域
    } // 结束当前作用域

}; // 结束当前作用域
#endif // _PINENOTE_MARKDOWN_H_
