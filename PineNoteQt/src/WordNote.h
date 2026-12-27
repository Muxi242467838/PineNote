#pragma once
#include "Paper.h"
#include <QtCore/private/qzipwriter_p.h>

// Word 使用可编辑段落和原生表格。只解析笔记中实际存在的本地图片。
class WordNote {
    Markdown &syntax;
    const Theme &theme;
    QZipWriter &archive;
    QString body,resources;
    int imageCount=0;

    static QString escape(QString text) {
        static const QRegularExpression invalid(R"([\x00-\x08\x0B\x0C\x0E-\x1F\x{FFFE}\x{FFFF}])");
        text.remove(invalid);
        return text.toHtmlEscaped();
    }
    static QString rgb(const QColor &color) {
        return color.name().mid(1);
    }
    QString run(const QString &text,int size,bool bold=false,bool italic=false,bool code=false,bool strike=false,bool title=false) const {
        // 没选字体时保持旧文档的兼容字体。等宽西文字体缺少的中文交给正文字体。
        const auto &faces=syntax.faces;
        const auto normal=title&&!faces.title.isEmpty()?faces.title:faces.body;
        const auto selected=code?faces.code:normal;
        const auto family=escape(selected.isEmpty()?(code?QString("Consolas"):QString("Calibri")):selected);
        const auto east=escape(normal.isEmpty()?QString("Microsoft YaHei"):normal);
        QString xml="<w:r><w:rPr><w:rFonts w:ascii=\""+family+"\" w:hAnsi=\""+family+"\" w:eastAsia=\""+east+"\"/>";
        if (bold) {
            xml+="<w:b/>";
        }
        if (italic) {
            xml+="<w:i/>";
        }
        if (strike) {
            xml+="<w:strike/>";
        }
        if (code) {
            xml+="<w:shd w:fill=\"EDF1F5\"/><w:color w:val=\"32465C\"/>";
        }
        xml+="<w:sz w:val=\""+QString::number(2*size)+"\"/></w:rPr><w:t xml:space=\"preserve\">";
        xml+=escape(text).replace("\t","</w:t><w:tab/><w:t xml:space=\"preserve\">");
        return xml+"</w:t></w:r>";
    }
    QString inlineRuns(const QString &text,int size,bool strong=false,bool title=false) const {
        auto matches=inlineSyntax().globalMatch(text);
        int offset=0;
        QString xml;
        while (matches.hasNext()) {
            const auto hit=matches.next();
            xml+=run(text.mid(offset,hit.capturedStart()-offset),size,strong,false,false,false,title);
            const auto marker=hit.captured(1);
            if (marker.isEmpty()) {
                xml+=run(hit.captured(3)+" ("+hit.captured(4)+")",size,strong,false,false,false,title);
            } else {
                const bool bold=strong||isStrong(marker);
                xml+=run(hit.captured(2),size,bold,isEmphasis(marker),marker.startsWith(QChar(96)),marker=="~~",title);
            }
            offset=hit.capturedEnd();
        }
        return xml+run(text.mid(offset),size,strong,false,false,false,title);
    }
    bool embed(const QString &path) {
        auto image=syntax.Preview(path);
        if (!image||image->isNull()) {
            return false;
        }
        QBuffer png;
        if (!png.open(QIODevice::WriteOnly)||!image->save(&png,"PNG")) {
            return false;
        }
        const auto id=QString::number(++imageCount);
        const auto target="media/figure"+id+".png";
        archive.addFile("word/"+target,png.data());
        resources+="<Relationship Id=\"img"+id+"\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\""+target+"\"/>";
        const QSize size=image->size().boundedTo(QSize(590,790));
        const auto fitted=image->size().scaled(size,Qt::KeepAspectRatio);
        body+=QString(R"xml(<w:p><w:r><w:drawing><wp:inline><wp:extent cx="%1" cy="%2"/><wp:docPr id="%3" name="Figure %3"/>
<a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture"><pic:pic>
<pic:nvPicPr><pic:cNvPr id="%3" name="Figure %3"/><pic:cNvPicPr/></pic:nvPicPr>
<pic:blipFill><a:blip r:embed="img%3"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>
<pic:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="%1" cy="%2"/></a:xfrm>
<a:prstGeom prst="rect"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>
</wp:inline></w:drawing></w:r></w:p>)xml").arg(fitted.width()*9525).arg(fitted.height()*9525).arg(id);
        return true;
    }
    void tableRow(const QString &text,const Markdown::TableRow &row,bool first) {
        if (row.m_bSeparator) {
            return;
        }
        const auto cells=text.mid(1,text.size()-2).split('|');
        const int width=9000/qMax(1,int(cells.size()));
        if (first) {
            body+="<w:tbl><w:tblPr><w:tblW w:w=\"9000\" w:type=\"dxa\"/><w:tblBorders>";
            for (const auto side:{"top","left","bottom","right","insideH","insideV"}) {
                body+="<w:"+QString(side)+" w:val=\"single\" w:sz=\"4\" w:color=\"D4DFE8\"/>";
            }
            body+="</w:tblBorders></w:tblPr><w:tblGrid>";
            body+=QString("<w:gridCol w:w=\"%1\"/>").arg(width).repeated(cells.size());
            body+="</w:tblGrid>";
        }
        body+="<w:tr>";
        for (int i=0;i<cells.size();++i) {
            const auto align=row.m_lstAlign.value(i);
            const QString side=align&Qt::AlignRight?"right":align&Qt::AlignHCenter?"center":"left";
            body+=QString("<w:tc><w:tcPr><w:tcW w:w=\"%1\" w:type=\"dxa\"/>").arg(width);
            if (row.m_bHeader) {
                body+="<w:shd w:fill=\"EDF1F5\"/>";
            }
            body+="</w:tcPr><w:p><w:pPr><w:jc w:val=\""+side+"\"/></w:pPr>";
            body+=inlineRuns(cells[i].trimmed(),syntax.sizes[7],row.m_bHeader);
            body+="</w:p></w:tc>";
        }
        body+="</w:tr>";
    }
    void paragraphs() {
        static const QRegularExpression heading(R"(^ {0,3}(#{1,6})\s+(.*)$)");
        static const QRegularExpression picture(R"(^!\[[^\]]*\]\((.+)\)$)");
        static const QRegularExpression task(R"(^\s*[-+*]\s+\[([xX ])\]\s*)");
        bool table=false;
        for (auto block=syntax.document()->firstBlock();block.isValid();block=block.next()) {
            QString line=block.text();
            const auto *row=dynamic_cast<Markdown::TableRow*>(block.userData());
            if (row) {
                tableRow(line.trimmed(),*row,!table);
                table=true;
                continue;
            }
            if (table) {
                body+="</w:tbl>";
                table=false;
            }
            const bool code=block.previous().userState()>0;
            if (code!=(block.userState()>0)) {
                continue;
            }
            const auto pic=picture.match(line.trimmed());
            if (!code&&pic.hasMatch()&&embed(pic.captured(1))) {
                continue;
            }
            const auto title=heading.match(line);
            const bool isTitle=!code&&title.hasMatch();
            int size=syntax.sizes[code?6:7];
            body+="<w:p><w:pPr>";
            if (isTitle) {
                int depth=title.capturedLength(1);
                size=syntax.sizes[depth-1];
                line=title.captured(2);
                body+=QString("<w:pStyle w:val=\"Heading%1\"/><w:keepNext/>").arg(depth);
            }
            if (code) {
                body+="<w:shd w:fill=\"EDF1F5\"/>";
            }
            body+=QString("<w:spacing w:after=\"%1\" w:line=\"%2\" w:lineRule=\"auto\"/>").arg(code?0:55).arg(qRound(syntax.sizes[8]*2.4));
            if (!code&&line.startsWith("> ")) {
                body+="<w:ind w:left=\"480\"/>";
                line.remove(0,2);
            }
            body+="</w:pPr>";
            const auto check=task.match(line);
            if (!code&&check.hasMatch()) {
                line=(check.captured(1)==" "?"☐  ":"☑  ")+line.mid(check.capturedLength());
            }
            body+=code?run(line,size,false,false,true):inlineRuns(line,size,isTitle,isTitle);
            body+="</w:p>";
        }
        if (table) {
            body+="</w:tbl><w:p/>";
        }
    }
public:
    WordNote(Markdown &markdown,QZipWriter &zip):syntax(markdown),theme(markdown.m_objTheme),archive(zip) {}
    bool write() {
        paragraphs();
        auto part=[&](const QString &name,const QString &xml) {
            archive.addFile(name,("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"+xml).toUtf8());
        };
        part("[Content_Types].xml",R"xml(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
<Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/>
<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/></Types>)xml");
        const QString rels="<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
        part("_rels/.rels",rels+R"xml(<Relationship Id="doc" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)xml");
        part("word/_rels/document.xml.rels",rels+resources+R"xml(<Relationship Id="styles" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>)xml");
        QString styles=R"xml(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)xml";
        for (int i=0;i<6;++i) {
            styles+=QString(R"xml(<w:style w:type="paragraph" w:styleId="Heading%1"><w:name w:val="heading %1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:outlineLvl w:val="%2"/></w:pPr><w:rPr><w:b/><w:color w:val="%3"/></w:rPr></w:style>)xml").arg(i+1).arg(i).arg(theme.m_clrPaper.lightness()<128?"3B5365":rgb(theme.m_clrAccent));
        }
        part("word/styles.xml",styles+"</w:styles>");
        part("word/document.xml",QString(R"xml(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"
xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"
xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"
xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"
xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture"><w:body>)xml")+body+
            R"xml(<w:sectPr><w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1200" w:right="1440" w:bottom="1200" w:left="1440"/></w:sectPr></w:body></w:document>)xml");
        archive.close();
        return archive.status()==QZipWriter::NoError;
    }
};