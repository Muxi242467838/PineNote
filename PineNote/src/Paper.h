// Copyright (c) 2026 zaxen
// 编辑输入与混合内容绘制。
#ifndef _PINENOTE_PAPER_H_
#define _PINENOTE_PAPER_H_
#include "TableEditing.h"
#include "PictureFocus.h"
#include "SourceLayout.h"
#include <QtGui/private/qtextdocumentlayout_p.h>
#include <QScopedValueRollback>

class Paper : public QTextEdit
{
public:
    Markdown *m_pSyntax=nullptr;
    std::function<void(int)> m_fnTyped;
    std::function<void()> afterComposition;
    bool event(QEvent *event) override {
        if (event->type()==QEvent::ShortcutOverride&&m_bComposing) {
            event->accept();
            return true;
        }
        return QTextEdit::event(event);
    }

    // Windows 截图提供位图，资源管理器复制单张图片时通常只提供本地文件地址。
    static QString clipboardImageFile(const QMimeData *mime) {
        const auto urls=mime->urls();
        if (urls.size()!=1||!urls.first().isLocalFile()) {
            return {};
        }
        const auto path=QDir::fromNativeSeparators(urls.first().toLocalFile());
        const auto suffix=QFileInfo(path).suffix().toLower().toLatin1();
        static const QList<QByteArray> extra={"webp","tif","tiff","heic","heif","avif","jfif"};
        if (path.startsWith("//")||(!extra.contains(suffix)&&!QImageReader::supportedImageFormats().contains(suffix))) {
            return {};
        }
        return path;
    }

    bool canInsertFromMimeData(const QMimeData *mime) const override {
        return mime&&!isReadOnly()&&(mime->hasImage()||!clipboardImageFile(mime).isEmpty()||
            QTextEdit::canInsertFromMimeData(mime));
    }

    void insertFromMimeData(const QMimeData *mime) override {
        if (!mime||isReadOnly()) {
            return;
        }
        const auto path=clipboardImageFile(mime);
        if (path.isEmpty()&&!mime->hasImage()) {
            QTextEdit::insertFromMimeData(mime);
            return;
        }
        QImage image;
        // 复制图片文件时优先解码源文件，剪贴板中的位图可能只是缩略图。
        if (!path.isEmpty()) {
            image=NoteImage::read(path);
        }
        if (image.isNull()&&mime->hasImage()) {
            const auto value=mime->imageData();
            image=qvariant_cast<QImage>(value);
            if (image.isNull()) {
                image=qvariant_cast<QPixmap>(value).toImage();
            }
        }
        if (image.isNull()||qint64(image.width())*image.height()>40000000) {
            QMessageBox::warning(this,"粘贴图片","无法读取图片，或图片超过 4000 万像素。");
            return;
        }

        // 已保存的笔记使用相对路径。未命名笔记先落在应用数据目录，首次保存后绝对路径仍有效。
        const auto root=m_pSyntax->m_strRoot;
        const QDir folder(root.isEmpty()?DataRoot():root);
        const auto relative="assets/"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".png";
        const auto target=folder.absoluteFilePath(relative);
        QSaveFile file(target);
        if (!folder.mkpath("assets")||!file.open(QIODevice::WriteOnly)||!image.save(&file,"PNG")||!file.commit()) {
            QMessageBox::warning(this,"粘贴图片失败","无法保存图片，请检查目录权限和磁盘空间。\n"+target);
            return;
        }

        // 图片预览只识别独立段落。分行、替换选区和插入链接一起撤销。
        const auto link=QString::fromLatin1(QUrl::toPercentEncoding(root.isEmpty()?target:relative,"/:"));
        auto cursor=textCursor();
        cursor.beginEditBlock();
        cursor.removeSelectedText();
        if (!cursor.atBlockStart()) {
            cursor.insertBlock();
        }
        cursor.insertText("![图片]("+link+")");
        // 行尾原有换行时直接移到下一段，避免在图片下方再插一个空段。
        if (cursor.atBlockEnd()&&cursor.block().next().isValid()) {
            cursor.movePosition(QTextCursor::NextBlock);
        } else {
            cursor.insertBlock();
        }
        cursor.endEditBlock();
        setTextCursor(cursor);
        ensureCursorVisible();
    }

    bool updatingFormats=false;
    bool m_bComposing=false;
    QPointer<QLineEdit> m_pLanguage;
    QTextCursor m_objLabel;

    // 先解除输入框引用，避免隐藏控件触发失焦时重复提交语言。
    void FinishLanguage(bool _bSave)
    {
        if (m_pLanguage.isNull())
        {
            return;
        }
        auto *pInput=m_pLanguage.data();
        m_pLanguage.clear();
        QString strValue=pInput->text().simplified().section(' ',0,0);
        pInput->hide();
        pInput->deleteLater();
        if (_bSave&&!m_objLabel.isNull()&&strValue!=m_objLabel.selectedText())
        {
            m_objLabel.insertText(strValue);
        }
        m_objLabel=QTextCursor();
    }

    bool eventFilter(QObject *_pObject,QEvent *_pEvent) override
    {
        if (_pObject==m_pLanguage.data()&&_pEvent->type()==QEvent::KeyPress)
        {
            auto *pKey=static_cast<QKeyEvent*>(_pEvent);
            if (pKey->key()==Qt::Key_Escape||pKey->key()==Qt::Key_Return||pKey->key()==Qt::Key_Enter)
            {
                FinishLanguage(pKey->key()!=Qt::Key_Escape);
                setFocus();
                return true;
            }
        }
        return QTextEdit::eventFilter(_pObject,_pEvent);
    }

    Paper(Theme &_objTheme,QWidget *_pParent):QTextEdit(_pParent)
    {
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        setAcceptRichText(false);
        setAttribute(Qt::WA_InputMethodEnabled,true);
        setFrameStyle(QFrame::NoFrame);
        setTabStopDistance(48);
        document()->setDocumentMargin(12);
        m_pSyntax=new Markdown(document(),_objTheme);
        viewport()->setMouseTracking(true);
        connect(document(),&QTextDocument::contentsChange,this,[this](int position,int removed,int added) {
            if (updatingFormats||!document()->isLayoutEnabled()||(!removed&&!added)) {
                return;
            }
            // 撤销或重做可能恢复旧段落格式，只校正受影响的范围。
            if (added>0) {
                setDisplaySpacing(document(),m_pSyntax->sizes[8],position,added);
            }
            if (!m_pSyntax->m_bPlain) {
                refreshTableHeader(position);
            }
        });
        // 滚动时结束语言编辑，避免浮动输入框停在别的代码块上。
        connect(verticalScrollBar(),&QScrollBar::valueChanged,this,[this]()
        {
            FinishLanguage(true);
            if (viewport()->underMouse()) {
                updateTaskCursor(viewport()->mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
            }
        });
        connect(this,&QTextEdit::cursorPositionChanged,this,&Paper::TrackCaret);
    }

    // 高亮默认只向后传播。分隔行决定上一行是否为表头，原地修改和撤销都要回查一行。
    void refreshTableHeader(int position) {
        const auto line=document()->findBlock(position);
        const auto above=line.isValid()?line.previous():QTextBlock();
        if (!above.isValid()||above.length()<4||above.length()>4097||above.userState()>0) {
            return;
        }
        const auto prior=TableEditing::row(above);
        if (!prior||!prior->m_bHeader) {
            if (line.length()<6||line.length()>4097) {
                return;
            }
            const auto start=document()->characterAt(line.position());
            if ((start!='|'&&!start.isSpace())||!Markdown::IsSeparator(line.text())||!TableEditing::rawColumns(above)) {
                return;
            }
        }
        const int oldState=above.userState();
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        m_pSyntax->rehighlightBlock(above);
        if (above.userState()!=oldState) {
            viewport()->update();
        }
    }

    void commitPendingInput() {
        if (m_bComposing||m_pLanguage) {
            QGuiApplication::inputMethod()->commit();
        }
        FinishLanguage(true);
    }

    QSize imageArea() const {
        const int usable=viewport()->width()-2*qCeil(document()->documentMargin());
        // 长截图随正文滚动，避免压缩到一屏后无法读字。导出仍按分页高度适配。
        return {qMax(1,usable),isReadOnly()&&m_pSyntax->allowLocalImages?qMax(1,viewport()->height()*9/10):16000};
    }

    QPointer<PictureFocus> pictureFocus;
    QCache<qint64,QImage> scaledPictures{32768};

    QRect pictureRect(const Markdown::Decoration &mark,int top) const {
        const auto size=m_pSyntax->pictureSize(mark.imageSize);
        return QRect(QPoint((viewport()->width()-size.width())/2,top+Markdown::imageGap),size);
    }

    const Markdown::Decoration *pictureAt(const QTextBlock &block,QPoint point,QRect &rect) const {
        if (!block.isValid()||m_pSyntax->m_bPlain||m_pSyntax->m_bLiteral||block.blockNumber()==m_pSyntax->m_nCaret) {
            return nullptr;
        }
        const auto mark=dynamic_cast<const Markdown::Decoration*>(block.userData());
        if (!mark||mark->kind!=Markdown::Decoration::Picture) {
            return nullptr;
        }
        const auto bounds=document()->documentLayout()->blockBoundingRect(block);
        rect=pictureRect(*mark,qFloor(bounds.top())-verticalScrollBar()->value());
        return rect.contains(point)?mark:nullptr;
    }

    // 直接按目标设备的物理像素缩放，滚动和光标重绘复用同一张预览。
    void drawPicture(QPainter &p,const QRect &target,const QImage &source) {
        const auto transform=p.deviceTransform();
        const auto pixels=transform.mapRect(QRectF(target)).toRect();
        if (pixels.isEmpty()) {
            return;
        }
        const auto dest=transform.inverted().mapRect(QRectF(pixels));
        if (pixels.width()>=source.width()||pixels.height()>=source.height()||
            qint64(pixels.width())*pixels.height()>8000000) {
            p.setRenderHint(QPainter::SmoothPixmapTransform,pixels.size()!=source.size());
            p.drawImage(dest,source);
            return;
        }
        auto scaled=scaledPictures.object(source.cacheKey());
        if (!scaled||scaled->size()!=pixels.size()) {
            auto fit=source.scaled(pixels.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            if (fit.isNull()||!scaledPictures.insert(source.cacheKey(),new QImage(fit),int(fit.sizeInBytes()/1024)+1)) {
                p.drawImage(dest,source);
                return;
            }
            scaled=scaledPictures.object(source.cacheKey());
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform,false);
        p.drawImage(dest,*scaled);
    }

    QList<int> originalSizes;
    int wheelRemainder=0;
    QLabel *zoomHint=nullptr;
    QTimer hideZoom;

    const QList<int> &unscaledSizes() const {
        return m_pSyntax->zoomPercent==100?m_pSyntax->sizes:originalSizes;
    }

    // 以设置中的字号为基准，避免反复缩放产生舍入误差。最后一项是行距比例。
    void applySizes(const QList<int> &sizes) {
        originalSizes=sizes;
        m_pSyntax->sizes=sizes;
        for (int i=0;i<8;++i) {
            m_pSyntax->sizes[i]=qMax(1,qRound(originalSizes[i]*m_pSyntax->zoomPercent/100.0));
        }
    }

    void positionZoomHint() {
        zoomHint->move(16,qMax(0,height()-zoomHint->height()-16));
    }

    void wheelEvent(QWheelEvent *event) override {
        if (!(event->modifiers()&Qt::ControlModifier)||isReadOnly()) {
            wheelRemainder=0;
            QTextEdit::wheelEvent(event);
            return;
        }
        event->accept();
        if (m_bComposing) {
            return;
        }
        const int delta=event->angleDelta().y()?event->angleDelta().y():event->pixelDelta().y();
        if (!delta) {
            return;
        }
        wheelRemainder+=delta;
        const int steps=wheelRemainder/120;
        wheelRemainder%=120;
        const int next=qBound(50,m_pSyntax->zoomPercent+steps*10,200);
        if (next!=m_pSyntax->zoomPercent) {
            const auto base=unscaledSizes();
            m_pSyntax->zoomPercent=next;
            applySizes(base);
            Mode(m_pSyntax->m_bPlain,m_pSyntax->m_bLiteral);
        }
        if (!zoomHint) {
            zoomHint=new QLabel(this);
            zoomHint->setObjectName("zoomHint");
            zoomHint->setAttribute(Qt::WA_TransparentForMouseEvents);
            hideZoom.setSingleShot(true);
            connect(&hideZoom,&QTimer::timeout,zoomHint,&QWidget::hide);
        }
        zoomHint->setText(QString::number(next)+"%");
        zoomHint->adjustSize();
        positionZoomHint();
        zoomHint->show();
        zoomHint->raise();
        hideZoom.start(850);
    }

    void resizeEvent(QResizeEvent *event) override {
        if (pictureFocus) {
            pictureFocus->setGeometry(this->rect());
        }
        if (zoomHint) {
            positionZoomHint();
        }
        QTextEdit::resizeEvent(event);
        if (!m_pSyntax||imageArea()==m_pSyntax->previewArea) {
            return;
        }
        m_pSyntax->previewArea=imageArea();
        if (!m_pSyntax->hasPictures||m_pSyntax->m_bPlain||!document()->isLayoutEnabled()) {
            return;
        }
        // 窗口和侧栏改变可用宽度时只调整已有图片，不重新读取文件或高亮全文。
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        int first=-1,last=0;
        for (auto block=document()->begin();block.isValid();block=block.next()) {
            const auto mark=dynamic_cast<Markdown::Decoration*>(block.userData());
            if (mark&&mark->kind==Markdown::Decoration::Picture) {
                m_pSyntax->reservePicture(block,mark->imageSize);
                if (first<0) {
                    first=block.position();
                }
                last=block.position()+block.length();
            }
        }
        if (first>=0) {
            document()->markContentsDirty(first,last-first);
        }
    }

    void setPageInset(int pixels) {
        if (viewportMargins().left()!=pixels) {
            setViewportMargins(pixels,0,pixels,0);
        }
    }

    void selectLayout(bool source) {
        auto doc=document();
        const bool large=source&&doc->blockCount()>=largeNoteLines&&!isReadOnly();
        if (large==(dynamic_cast<SourceLayout*>(doc->documentLayout())!=nullptr)) {
            return;
        }
        // 更换布局会通知整篇内容变化，文档、选择及撤销记录仍然沿用原来的对象。
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        const int caret=cursorWidth();
        if (large) {
            doc->setDocumentLayout(new SourceLayout(doc));
        } else {
            doc->setDocumentLayout(new QTextDocumentLayout(doc));
        }
        setCursorWidth(caret);
    }

    void loadNote(const QString &text,bool source,bool literal) {
        if (pictureFocus) {
            pictureFocus->close();
        }
        scaledPictures.clear();
        // 先设首段格式，随后插入的段落继承行距。避免载入长文后再遍历格式化一次。
        auto doc=document();
        doc->setLayoutEnabled(false);
        doc->setUndoRedoEnabled(false);
        m_pSyntax->m_bPlain=source;
        m_pSyntax->m_bLiteral=literal;
        // 只读样文与导出稿没有编辑行，首段从第一次高亮起就应折叠。
        m_pSyntax->m_nCaret=isReadOnly()?-1:0;
        m_pSyntax->m_nOffset=0;
        doc->clear();
        m_pSyntax->emptyCodeLines.clear();
        m_pSyntax->hasPictures=false;
        m_pSyntax->previewArea=imageArea();
        QTextCursor cursor(doc);
        QTextBlockFormat spacing;
        spacing.setLineHeight(m_pSyntax->sizes[8],QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(spacing);
        cursor.insertText(text);
        cursor.movePosition(QTextCursor::Start);
        setTextCursor(cursor);
        setEditorFont(source);
        selectLayout(source);
        doc->setUndoRedoEnabled(true);
        doc->setLayoutEnabled(true);
        doc->setModified(false);
        verticalScrollBar()->setValue(0);
        viewport()->update();
    }

    void changeEvent(QEvent *event) override {
        if (m_pSyntax&&(event->type()==QEvent::FontChange||event->type()==QEvent::ApplicationFontChange)) {
            // QTextEdit 默认会把工具栏等控件的界面字体写入文档，首次显示和换肤时都要保留正文排版。
            QAbstractScrollArea::changeEvent(event);
            return;
        }
        QTextEdit::changeEvent(event);
    }

    void setEditorFont(bool source) {
        const auto font=m_pSyntax->faces.font(m_pSyntax->sizes[source?6:7],source);
        if (font!=document()->defaultFont()) {
            relayout([this,&font] {
                document()->setDefaultFont(font);
            });
        }
    }

    struct ReadingPosition {
        QTextCursor first;
        int top;
        bool atStart;
        bool atEnd;
    };
    ReadingPosition readingPosition() const {
        const auto bar=verticalScrollBar();
        const auto visible=cursorForPosition(QPoint(1,1));
        return {visible,cursorRect(visible).top(),bar->value()==0,bar->value()==bar->maximum()};
    }
    void restoreReadingPosition(const ReadingPosition &ref) {
        auto bar=verticalScrollBar();
        if (ref.atStart) {
            bar->setValue(0);
        } else if (ref.atEnd) {
            document()->documentLayout()->documentSize();
            bar->setValue(bar->maximum());
        } else if (!ref.first.isNull()&&ref.first.document()==document()) {
            // 行距或字体变化后，按原先可见的字符定位，滚动条的旧像素值已经不再对应原文。
            const int target=bar->value()+cursorRect(ref.first).top()-ref.top;
            if (target>bar->maximum()) {
                document()->documentLayout()->documentSize();
            }
            bar->setValue(target);
        }
    }

    void relayout(const std::function<void()> &apply) {
        auto doc=document();
        if (!doc->isLayoutEnabled()) {
            apply();
            return;
        }
        const auto location=readingPosition();
        const bool painting=updatesEnabled();
        if (painting) {
            setUpdatesEnabled(false);
        }
        // 批量更新字号、行距和高亮。逐段修改时不必反复排版下方的整篇文档。
        doc->setLayoutEnabled(false);
        apply();
        doc->setLayoutEnabled(true);
        restoreReadingPosition(location);
        if (painting) {
            setUpdatesEnabled(true);
        }
    }

    void applyLeading() {
        const auto scroll=verticalScrollBar()->value();
        setDisplaySpacing(document(),m_pSyntax->sizes[8],0,document()->characterCount());
        verticalScrollBar()->setValue(scroll);
    }

    void Mode(bool _bPlain,bool _bLiteral)
    {
        // 源码只用代码字体和行距。其他排版值保留到切回高亮时再应用。
        if (_bPlain&&m_pSyntax->m_bPlain) {
            m_pSyntax->m_bLiteral=_bLiteral;
            setEditorFont(true);
            return;
        }
        relayout([this,_bPlain,_bLiteral] {
            m_pSyntax->m_bPlain=_bPlain;
            m_pSyntax->m_bLiteral=_bLiteral;
            setEditorFont(_bPlain);
            m_pSyntax->m_nOffset=textCursor().positionInBlock();
            m_pSyntax->m_nCaret=isReadOnly()?-1:textCursor().blockNumber();
            selectLayout(_bPlain);
            const QScopedValueRollback<bool> formatting(updatingFormats,true);
            m_pSyntax->rehighlight();
        });
    }

    // 输入法组词期间保持标记位置不变，提交后再跟随光标折叠。
    void TrackCaret()
    {
        if (m_bComposing||m_pSyntax->m_bPlain||isReadOnly())
        {
            return;
        }
        const auto cursor=textCursor();
        const auto current=cursor.block();
        const int line=current.blockNumber();
        const int previous=m_pSyntax->m_nCaret;
        const int offset=cursor.positionInBlock();
        const int oldOffset=m_pSyntax->m_nOffset;
        m_pSyntax->m_nOffset=offset;
        m_pSyntax->m_nCaret=line;
        if (m_pSyntax->m_bLiteral) {
            return;
        }
        // 只切换 Markdown 标记的显示状态，不能把光标移动当成一次用户编辑。
        const QScopedValueRollback<bool> formatting(updatingFormats,true);
        if (line==previous) {
            if (offset!=oldOffset&&current.userState()==0&&current.length()<=4097&&
                !m_pSyntax->sameInlineRegion(current,offset)&&mayHaveInlineMarkup(current.text())) {
                m_pSyntax->rehighlightBlock(current);
            }
            return;
        }
        auto refresh=[this](const QTextBlock &block) {
            if (!block.isValid()) {
                return;
            }
            if (block.userState()>0&&!IsHeader(block)) {
                return;
            }
            if (!block.userState()&&block.previous().userState()<=0) {
                if (block.length()>4097) {
                    return;
                }
                const auto text=block.text();
                if (!mayHaveInlineMarkup(text)&&!text.startsWith("> ")&&!QStringView(text).trimmed().startsWith('#')) {
                    return;
                }
            }
            m_pSyntax->rehighlightBlock(block);
        };
        refresh(document()->findBlockByNumber(previous));
        refresh(current);
    }

    // 按 Unicode 码点统计可打印的非空白字符，避免把代理对计成两次。
    void Credit(const QString &_strText)
    {
        int nCount=0;
        const auto c_lstCodes=_strText.toUcs4();
        for (auto uCode:c_lstCodes)
        {
            if (QChar::isPrint(uCode)&&!QChar::isSpace(uCode))
            {
                ++nCount;
            }
        }
        if (nCount>0&&m_fnTyped)
        {
            m_fnTyped(nCount);
        }
    }

    bool plainPreedit(const QInputMethodEvent &event) const {
        if (isReadOnly()||m_pLanguage||(!m_bComposing&&event.preeditString().isEmpty())||
            !event.commitString().isEmpty()||event.replacementStart()||event.replacementLength()) {
            return false;
        }
        const auto cursor=textCursor();
        if (cursor.hasSelection()||!cursor.block().isValid()) {
            return false;
        }
        for (const auto &attribute:event.attributes()) {
            if (attribute.type!=QInputMethodEvent::Cursor&&attribute.type!=QInputMethodEvent::TextFormat) {
                return false;
            }
        }
        // 原生预编辑会替换当前行的附加格式。已有高亮、图表或清单时仍交给完整高亮流程。
        const auto block=cursor.block();
        if (block.userData()||block.userState()>0||block.previous().userState()>0) {
            return false;
        }
        const auto layout=block.layout();
        const int start=layout->preeditAreaPosition();
        const int end=start+int(layout->preeditAreaText().size());
        const auto ranges=layout->formats();
        for (const auto &span:ranges) {
            if (start<0||span.start<start||span.start+span.length>end) {
                return false;
            }
        }
        return true;
    }

    // 预编辑可能反复更新，只把输入法最终提交的内容计入经验。
    void inputMethodEvent(QInputMethodEvent *_pEvent) override
    {
        const bool preeditOnly=plainPreedit(*_pEvent);
        m_bComposing=true;
        const auto c_strCommit=_pEvent->commitString();
        if (preeditOnly) {
            // 文本没有改变。仅略过文档内容通知，不屏蔽布局和输入法自身的换行、滚动或候选框更新。
            const QSignalBlocker blocker(document());
            QTextEdit::inputMethodEvent(_pEvent);
        } else {
            QTextEdit::inputMethodEvent(_pEvent);
        }
        m_bComposing=!_pEvent->preeditString().isEmpty();
        if (!isReadOnly())
        {
            Credit(c_strCommit);
        }
        if (!m_bComposing)
        {
            TrackCaret();
            if (afterComposition) {
                afterComposition();
            }
        }
    }

    // 排除粘贴和快捷键，正文确实变化后才统计按键输入。
    void keyPressEvent(QKeyEvent *_pEvent) override
    {
        if (!m_bComposing&&!isReadOnly()&&TableEditing::navigate(*this,_pEvent)) {
            _pEvent->accept();
            return;
        }
        const bool c_bTyping=!m_bComposing&&!isReadOnly()&&!_pEvent->matches(QKeySequence::Paste)&&!(_pEvent->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier));
        if (c_bTyping&&!_pEvent->text().isEmpty()) {
            m_pSyntax->emptyCodeLines.prepareTyping(*this);
        }
        const int c_nRevision=document()->revision();
        QTextEdit::keyPressEvent(_pEvent);
        if (c_bTyping&&document()->revision()!=c_nRevision)
        {
            Credit(_pEvent->text());
        }
    }

    // 手形和点击共用同一片热区，折行清单只认首行的勾选框。
    const Markdown::Decoration *taskAt(const QTextBlock &block,QPoint point,Qt::KeyboardModifiers modifiers) const {
        if (!block.isValid()||modifiers!=Qt::NoModifier||m_bComposing||isReadOnly()||
            m_pSyntax->m_bPlain||m_pSyntax->m_bLiteral||block.blockNumber()==m_pSyntax->m_nCaret) {
            return nullptr;
        }
        const auto task=dynamic_cast<const Markdown::Decoration*>(block.userData());
        if (!task||task->checkPosition<0) {
            return nullptr;
        }
        const auto line=document()->documentLayout()->blockBoundingRect(block)
                            .translated(0,-verticalScrollBar()->value()).toAlignedRect();
        const auto box=checkRect(block,line);
        return box.isValid()&&box.adjusted(-4,-4,4,4).contains(point)?task:nullptr;
    }

    void updateTaskCursor(QPoint point,Qt::KeyboardModifiers modifiers) {
        QRect rect;
        const auto block=cursorForPosition(point).block();
        const bool hand=taskAt(block,point,modifiers)||(modifiers==Qt::NoModifier&&pictureAt(block,point,rect));
        if (hand) {
            viewport()->setCursor(Qt::PointingHandCursor);
        } else if (viewport()->cursor().shape()==Qt::PointingHandCursor) {
            viewport()->setCursor(Qt::IBeamCursor);
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        QTextEdit::mouseMoveEvent(event);
        if (event->buttons()==Qt::NoButton) {
            updateTaskCursor(event->position().toPoint(),event->modifiers());
        }
    }

    // 预览区优先处理表格、任务框和语言标签，其他位置沿用文本选择。
    void mousePressEvent(QMouseEvent *_pEvent) override
    {
        const QPoint c_ptMouse=_pEvent->position().toPoint();
        auto objCursor=cursorForPosition(c_ptMouse);
        const auto c_objBlock=objCursor.block();
        if (_pEvent->button()==Qt::LeftButton&&!m_bComposing&&_pEvent->modifiers()==Qt::NoModifier) {
            QRect rect;
            if (auto mark=pictureAt(c_objBlock,c_ptMouse,rect)) {
                if (auto image=m_pSyntax->Preview(mark->imagePath)) {
                    const auto relative=c_ptMouse-rect.topLeft();
                    const QPointF focus(relative.x()*double(image->width())/rect.width(),relative.y()*double(image->height())/rect.height());
                    pictureFocus=new PictureFocus(this,*image,m_pSyntax->m_objTheme.m_clrPaper,focus);
                    return;
                }
            }
        }
        if (_pEvent->button()==Qt::LeftButton&&!m_bComposing&&!m_pSyntax->m_bPlain&&!isReadOnly())
        {
            auto table=TableEditing::row(c_objBlock);
            if (table&&!table->m_bSeparator&&!m_pSyntax->m_bLiteral&&
                m_pSyntax->m_nCaret!=c_objBlock.blockNumber()&&_pEvent->modifiers()==Qt::NoModifier) {
                const auto rect=document()->documentLayout()->blockBoundingRect(c_objBlock).toAlignedRect();
                const int columns=table->m_lstAlign.size();
                const int x=c_ptMouse.x()-rect.left();
                if (columns&&x>=0&&x<rect.width()&&
                    TableEditing::selectCell(*this,c_objBlock,((x+1)*columns-1)/rect.width())) {
                    return;
                }
            }
            if (const auto task=taskAt(c_objBlock,c_ptMouse,_pEvent->modifiers())) {
                objCursor.setPosition(c_objBlock.position()+task->checkPosition);
                objCursor.movePosition(QTextCursor::Right,QTextCursor::KeepAnchor);
                objCursor.insertText(task->kind==Markdown::Decoration::Task?"x":" ");
                return;
            }
            // 用文档光标跟踪语言名称的范围，提交时保留围栏和后面的参数。
            if (IsHeader(c_objBlock)&&!m_pSyntax->m_bLiteral&&badgeRect(c_objBlock).contains(c_ptMouse))
            {
                static const QRegularExpression s_reMark("^(\\s*(?:~{3,}|\\x60{3,})\\s*)(\\S*)");
                const auto c_strLine=c_objBlock.text();
                auto objMark=s_reMark.match(c_strLine);
                if (objMark.hasMatch())
                {
                    FinishLanguage(true);
                    m_objLabel=objCursor;
                    m_objLabel.setPosition(c_objBlock.position()+objMark.capturedStart(2));
                    m_objLabel.setPosition(c_objBlock.position()+objMark.capturedEnd(2),QTextCursor::KeepAnchor);
                    m_pLanguage=new QLineEdit(objMark.captured(2),viewport());
                    m_pLanguage->setObjectName("codeLanguage");
                    m_pLanguage->setMaxLength(64);
                    m_pLanguage->setPlaceholderText("语言");
                    const auto label=badgeRect(c_objBlock);
                    const int width=qMin(viewport()->width()-label.x()-4,qMax(158,label.width()+24));
                    const int top=qMax(0,label.center().y()-13);
                    m_pLanguage->setGeometry(label.x(),top,width,27);
                    m_pLanguage->installEventFilter(this);
                    connect(m_pLanguage.data(),&QLineEdit::editingFinished,this,[this]()
                    {
                        FinishLanguage(true);
                    });
                    m_pLanguage->show();
                    m_pLanguage->setFocus();
                    m_pLanguage->selectAll();
                }
                return;
            }
        }
        QTextEdit::mousePressEvent(_pEvent);
    }

    static bool IsHeader(const QTextBlock &_objBlock)
    {
        return _objBlock.userState()>0&&_objBlock.previous().userState()<=0;
    }

    static QString languageName(const QTextBlock &block) {
        auto name=block.text().trimmed().mid(block.userState()/2).simplified().section(' ',0,0);
        return name.isEmpty()?QStringLiteral("代码"):name;
    }
    QFont badgeFont() const {
        QFont font(DesktopPlatform::defaults().textFont,10,QFont::Bold);
        return smoothFont(font);
    }
    // 鼠标和勾选框共用第一行的位置，清单折行时仍与首行对齐。
    static QRect checkRect(const QTextBlock &block,const QRect &bounds) {
        auto mark=dynamic_cast<const Markdown::Decoration*>(block.userData());
        if (!mark||mark->checkPosition<0||!block.layout()->lineCount()) {
            return {};
        }
        const auto first=block.layout()->lineAt(0);
        const auto size=qBound(12,qRound(first.height()*0.56),24);
        const int left=bounds.left()+qRound(first.cursorToX(mark->bullet))+3;
        const int top=bounds.top()+qRound(first.y()+(first.height()-size)/2);
        return {left,top,size,size};
    }
    // 标签横跨底色上沿，绘制、点击和编辑框共用同一个矩形。
    QRect badgeRect(const QTextBlock &block) const {
        const auto bounds=document()->documentLayout()->blockBoundingRect(block).translated(0,-verticalScrollBar()->value());
        return badgeRect(bounds,languageName(block));
    }
    QRect badgeRect(const QRectF &line,const QString &name) const {
        const QFontMetrics metrics(badgeFont());
        const int width=qMin(viewport()->width()-28,qBound(50,metrics.horizontalAdvance(name)+20,180));
        const int height=qMin(qFloor(line.height()),metrics.height()+4);
        return QRect(14,qRound(line.center().y()-height/2.0),width,height);
    }

    bool foldedFence(const QTextBlock &block) const {
        const auto selection=textCursor();
        const bool selected=selection.hasSelection()&&selection.selectionStart()<block.position()+block.length()&&
                            selection.selectionEnd()>block.position();
        return !selected&&!m_pSyntax->m_bLiteral&&block.blockNumber()!=m_pSyntax->m_nCaret;
    }

    // 先铺代码底色，再由 Qt 绘制文本、光标和选区，避免缩放后出现横缝。
    struct Overlay {
        QTextBlock block;
        QRectF bounds;
    };
    QList<Overlay> paintCodeBackground(QPaintEvent *event,const QTextBlock &first,int offset) {
        QList<Overlay> overlays;
        QPainter painter;
        auto layout=document()->documentLayout();
        int start=0;
        bool painting=false;
        const int bottom=event->rect().bottom()+1;
        // 普通笔记只缓存进入绘制范围的段落。长文和只读预览交由 Qt 在绘制后回收字形数据。
        const bool cacheGlyphs=!isReadOnly()&&document()->blockCount()<largeNoteLines&&
            document()->characterCount()-1<=largeNoteCharacters;
        auto finish=[&](int end) {
            if (end>start) {
                if (!painter.isActive()) {
                    painter.begin(viewport());
                    painter.setClipRegion(event->region());
                    painter.setRenderHint(QPainter::Antialiasing);
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(m_pSyntax->m_objTheme.m_clrShade);
                }
                painter.drawRoundedRect(QRect(0,start,viewport()->width(),end-start),9,9);
            }
            painting=false;
        };
        for (auto block=first;block.isValid();block=block.next()) {
            auto bounds=layout->blockBoundingRect(block).translated(0,-offset);
            if (const auto mark=dynamic_cast<Markdown::Decoration*>(block.userData());mark&&mark->kind==Markdown::Decoration::Picture) {
                bounds.setHeight(m_pSyntax->pictureSize(mark->imageSize).height()+2*Markdown::imageGap);
            }
            if (bounds.top()>=bottom) {
                break;
            }
            block.layout()->setCacheEnabled(cacheGlyphs);
            if (block.userState()<=0&&block.previous().userState()<=0) {
                if (block.userData()&&!m_pSyntax->m_bLiteral&&block.blockNumber()!=m_pSyntax->m_nCaret) {
                    overlays.append({block,bounds});
                }
                continue;
            }
            if (!painting) {
                const bool header=IsHeader(block);
                const bool badge=header&&foldedFence(block);
                start=header?qFloor(badge?bounds.center().y():bounds.top()):qFloor(bounds.top())-10;
                if (badge) {
                    overlays.append({block,bounds});
                }
                painting=true;
            }
            if (block.userState()<=0||!block.next().isValid()) {
                finish(qCeil(bounds.bottom()));
            }
        }
        if (painting) {
            finish(bottom+10);
        }
        return overlays;
    }

    // 按预览列宽对齐单元格，分隔行与表头共用边界。
    void paintTableRow(QPainter &painter,const QRect &rect,const QString &text,
                       const Markdown::TableRow &row,bool beforeDivider) const {
        const int columns=row.m_lstAlign.size();
        if (columns<=0||rect.isEmpty()) {
            return;
        }
        const auto &theme=m_pSyntax->m_objTheme;
        const bool head=row.m_bHeader||row.m_bSeparator;
        const auto cells=text.mid(1,text.size()-2).split('|');
        auto stroke=theme.m_clrMuted;
        stroke.setAlpha(135);
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing,false);
        painter.fillRect(rect,head?theme.m_clrShade:theme.m_clrPaper);
        auto cellFont=m_pSyntax->faces.font(qMax(8,m_pSyntax->sizes[7]-1));
        cellFont.setWeight(head?QFont::Bold:QFont::Normal);
        painter.setFont(cellFont);
        const auto metrics=painter.fontMetrics();
        for (int col=0;col<columns;++col) {
            const int left=rect.left()+rect.width()*col/columns;
            const int right=rect.left()+rect.width()*(col+1)/columns;
            painter.setPen(stroke);
            painter.drawLine(left,rect.top(),left,rect.bottom());
            const int pad=qMin(10,(right-left)/5);
            if (!row.m_bSeparator&&right>left+2*pad) {
                QRect box(left+pad,rect.top(),right-left-2*pad,rect.height());
                painter.setPen(head?theme.m_clrAccent:theme.m_clrInk);
                painter.drawText(box,Qt::AlignVCenter|row.m_lstAlign[col],
                                 metrics.elidedText(cells.value(col).trimmed(),Qt::ElideRight,box.width()));
            }
        }
        painter.setPen(stroke);
        if (row.m_bHeader) {
            painter.drawLine(rect.topLeft(),rect.topRight());
        }
        painter.drawLine(rect.topRight(),rect.bottomRight());
        if (!beforeDivider) {
            painter.drawLine(rect.bottomLeft(),rect.bottomRight());
        }
        painter.restore();
    }

    void paintEvent(QPaintEvent *_pEvent) override
    {
        if (m_pSyntax->m_bPlain) {
            QTextEdit::paintEvent(_pEvent);
            return;
        }
        const int c_nTop=verticalScrollBar()->value();
        auto first=cursorForPosition(QPoint(1,_pEvent->rect().top())).block();
        if (first.previous().isValid()) {
            first=first.previous();
        }
        const auto overlays=paintCodeBackground(_pEvent,first,c_nTop);
        QTextEdit::paintEvent(_pEvent);
        if (overlays.isEmpty()) {
            return;
        }
        // 只在原生文字层上补画已标记的元素，复用铺底时的矩形。
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipRegion(_pEvent->region());
        const auto &theme=m_pSyntax->m_objTheme;
        for (const auto &item:overlays) {
            const auto &block=item.block;
            auto line=item.bounds.toAlignedRect();
            if (auto row=TableEditing::row(block)) {
                const auto next=block.next();
                const auto neighbor=TableEditing::row(next);
                bool beforeDivider=false;
                if (neighbor&&!neighbor->m_bHeader&&next.blockNumber()!=m_pSyntax->m_nCaret) {
                    const auto bounds=document()->documentLayout()->blockBoundingRect(next);
                    line.setBottom(qFloor(bounds.top())-c_nTop-1);
                    beforeDivider=neighbor->m_bSeparator;
                }
                if (line.intersects(_pEvent->rect())) {
                    paintTableRow(painter,line,block.text().trimmed(),*row,beforeDivider);
                }
                continue;
            }
            if (!line.intersects(_pEvent->rect())) {
                continue;
            }
            if (IsHeader(block)) {
                const auto name=languageName(block);
                const auto tab=badgeRect(item.bounds,name);
                painter.save();
                painter.setFont(badgeFont());
                painter.setPen(theme.m_clrMuted);
                painter.setBrush(theme.m_clrPanel);
                painter.drawRoundedRect(tab.adjusted(1,1,-1,-1),6,6);
                painter.setPen(theme.m_clrAccent);
                painter.drawText(tab,Qt::AlignCenter,painter.fontMetrics().elidedText(name,Qt::ElideRight,tab.width()-10));
                painter.restore();
                continue;
            }
            using Mark=Markdown::Decoration;
            const auto mark=dynamic_cast<const Mark*>(block.userData());
            if (!mark) {
                continue;
            }
            if (mark->kind==Mark::Quote) {
                painter.fillRect(6,line.y(),3,line.height(),theme.m_clrAccent);
            } else if (mark->kind==Mark::Picture) {
                // 按正文区居中，缓存淘汰后仍可按路径重新加载。
                if (auto image=m_pSyntax->Preview(mark->imagePath)) {
                    drawPicture(painter,pictureRect(*mark,line.top()),*image);
                }
            } else {
                const auto box=checkRect(block,line);
                painter.setPen(theme.m_clrAccent);
                painter.setBrush(mark->kind==Mark::Done?theme.m_clrAccent:theme.m_clrPaper);
                painter.drawRoundedRect(box,2,2);
                if (mark->kind==Mark::Done) {
                    const auto unit=box.width()/14.0;
                    painter.setPen(QPen(theme.m_clrPaper,qMax(1.7,2*unit)));
                    const QPointF origin=box.topLeft();
                    const auto middle=origin+QPointF(6,10)*unit;
                    painter.drawLine(origin+QPointF(3,7)*unit,middle);
                    painter.drawLine(middle,origin+QPointF(11,4)*unit);
                }
            }
        }
    }
};
#endif // _PINENOTE_PAPER_H_
