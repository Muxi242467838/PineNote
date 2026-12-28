#pragma once
#include "Nearby.h"
#include "Panels.h"
#include "Paper.h"
#include "Preferences.h"

namespace SharedNoteUi {
inline QString sizeText(int bytes) {
    return QLocale().formattedDataSize(bytes);
}

inline bool choose(QWidget *parent,const Theme &theme,LocalUsers &store,Nearby &lan,const QString &name,const QByteArray &data,const QString &root) {
    PineDialog dialog(parent,theme,"发送给好友");
    dialog.setObjectName("shareDialog");
    dialog.resize(468,560);
    auto box=dialog.body;
    auto title=new QLabel(&dialog);
    title->setTextFormat(Qt::PlainText);
    title->setObjectName("heading");
    title->setWordWrap(true);
    title->setToolTip(name);
    title->setText("将 "+title->fontMetrics().elidedText(name,Qt::ElideMiddle,300)+" 发送给");
    box->addWidget(title);
    auto search=new QLineEdit(&dialog);
    search->setPlaceholderText("搜索好友昵称或身份编号");
    search->setClearButtonEnabled(true);
    box->addWidget(search);
    auto list=new QListWidget(&dialog);
    list->setObjectName("shareFriends");
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setCursor(Qt::PointingHandCursor);
    box->addWidget(list,1);
    const auto owner=store.m_iUser;
    auto friends=store.Run("SELECT u.id,u.nick,u.login FROM users u JOIN links l ON "
        "((l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id)) WHERE l.accepted=1 ORDER BY u.nick,u.id",{owner,owner});
    while (friends.next()) {
        const auto id=friends.value(0).toLongLong();
        const auto login=friends.value(2).toString();
        const bool remote=login.startsWith("@lan/");
        const auto status=remote?(lan.online(login)?"局域网在线 · ":"局域网离线 · ")+login.mid(5,10):
            "本机 · "+QString::number(100000+id);
        auto item=new QListWidgetItem(friends.value(1).toString()+"    "+status,list);
        item->setData(Qt::UserRole,id);
        item->setData(Qt::UserRole+1,remote);
        item->setToolTip(item->text());
    }
    friends.finish();
    auto method=new QLabel("发送方式",&dialog);
    method->setObjectName("heading");
    box->addWidget(method);
    auto modes=new QHBoxLayout;
    auto read=new QRadioButton("只读",&dialog);
    read->setChecked(true);
    auto edit=new QRadioButton("可编辑",&dialog);
    edit->setEnabled(false);
    edit->setToolTip("暂未开放 · 好友可编辑并保存本地副本");
    auto sync=new QRadioButton("同步协作",&dialog);
    sync->setEnabled(false);
    sync->setToolTip("暂未开放 · 双方实时同步编辑");
    modes->addWidget(read);
    modes->addWidget(edit);
    modes->addWidget(sync);
    modes->addStretch();
    box->addLayout(modes);
    const auto pictures=NoteBundle::collect(data,root);
    auto include=new QCheckBox(QString("附带图片（%1 张）").arg(pictures.files.size()),&dialog);
    include->setObjectName("includePictures");
    include->setVisible(!pictures.files.isEmpty());
    box->addWidget(include);
    auto strip=new QListWidget(&dialog);
    strip->setObjectName("shareThumbnails");
    strip->setViewMode(QListView::IconMode);
    strip->setFlow(QListView::LeftToRight);
    strip->setWrapping(false);
    strip->setMovement(QListView::Static);
    strip->setIconSize(QSize(76,52));
    strip->setFixedHeight(90);
    strip->hide();
    box->addWidget(strip);
    auto reviewed=new QCheckBox("我已核对并同意发送笔记目录外的图片",&dialog);
    reviewed->hide();
    box->addWidget(reviewed);
    QFutureWatcher<NoteBundle::Package> worker;
    NoteBundle::Package package;
    bool preparing=false;
    auto hint=new QLabel(&dialog);
    hint->setObjectName("helper");
    hint->setWordWrap(true);
    box->addWidget(hint);
    auto row=new QHBoxLayout;
    row->addStretch();
    auto cancel=new QPushButton("取消",&dialog);
    auto confirm=new QPushButton("发送",&dialog);
    confirm->setObjectName("primary");
    cancel->setAutoDefault(false);
    confirm->setAutoDefault(false);
    row->addWidget(cancel);
    row->addWidget(confirm);
    box->addLayout(row);
    const bool queryFailed=friends.lastError().isValid();
    auto update=[&]() {
        const auto item=list->currentItem();
        const bool remote=item&&item->data(Qt::UserRole+1).toBool();
        const bool disabled=remote&&!lan.active();
        const bool withImages=include->isChecked();
        const bool outside=withImages&&std::any_of(package.paths.cbegin(),package.paths.cend(),
            [&](const QString &path){return pictures.outside.contains(path);});
        reviewed->setVisible(outside);
        confirm->setEnabled((!outside||reviewed->isChecked())&&item&&!item->isHidden()&&!disabled&&(!withImages||!package.bytes.isEmpty()));
        if (withImages&&(preparing||!package.error.isEmpty())) {
            hint->setText(preparing?"正在准备图片预览…":package.error);
            return;
        }
        if (queryFailed) {
            hint->setText("无法读取好友列表，请稍后重试。");
        } else if (!list->count()) {
            hint->setText("还没有好友，请先在好友列表中添加好友。");
        } else if (disabled) {
            hint->setText("请在设置中开启局域网发现后再发送。");
        } else {
            const auto size=withImages?package.bytes.size():data.size();
            QString detail=withImages?"请核对上方图片，好友仅可在预览窗口查看。":"仅发送当前正文，含未保存的修改，不含图片。";
            if (pictures.skipped) {
                detail+=QString("跳过 %1 张网络图片或找不到的本地图片。").arg(pictures.skipped);
            }
            if (pictures.limited) {
                detail+=QString("跳过 %1 张超过 24 张上限或链接过长的图片。").arg(pictures.limited);
            }
            if (withImages&&pictures.files.size()>package.paths.size()) {
                detail+=QString("已附带 %1 张，跳过 %2 张无法解码或超出像素预算的图片。")
                    .arg(package.paths.size()).arg(pictures.files.size()-package.paths.size());
            }
            hint->setText(sizeText(int(size))+" · "+detail+(remote?QString("查看时双方需在线。"):QString()));
        }
    };
    QObject::connect(&worker,&QFutureWatcherBase::finished,&dialog,[&] {
        package=worker.result();
        preparing=false;
        for (const auto &thumb:package.thumbnails) {
            auto item=new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)),QString(),strip);
            item->setToolTip(package.paths.at(strip->count()-1).toHtmlEscaped());
        }
        strip->setVisible(include->isChecked()&&!package.thumbnails.isEmpty());
        update();
    });
    QObject::connect(reviewed,&QCheckBox::toggled,&dialog,update);
    QObject::connect(include,&QCheckBox::toggled,&dialog,[&](bool on) {
        if (on&&!preparing&&package.bytes.isEmpty()) {
            preparing=true;
            worker.setFuture(QtConcurrent::run(NoteBundle::pack,data,pictures));
        }
        strip->setVisible(on&&!package.thumbnails.isEmpty());
        update();
    });
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,update);
    QObject::connect(search,&QLineEdit::textChanged,&dialog,[&](const QString &text) {
        list->setCurrentRow(-1);
        for (int i=0;i<list->count();++i) {
            list->item(i)->setHidden(!list->item(i)->text().contains(text.trimmed(),Qt::CaseInsensitive));
        }
        update();
    });
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(confirm,&QPushButton::clicked,&dialog,[&]() {
        auto item=list->currentItem();
        if (!item||item->isHidden()||!read->isChecked()) {
            return;
        }
        if (store.m_iUser!=owner||!lan.shareNote(item->data(Qt::UserRole).toLongLong(),name,include->isChecked()?package.bytes:data)) {
            hint->setText("未能发送，请检查好友关系和局域网设置。");
            return;
        }
        dialog.accept();
    });
    update();
    search->setFocus();
    dialog.showUntilClosed();
    return dialog.result()==QDialog::Accepted;
}

inline void view(QWidget *parent,Theme &theme,const Preferences &prefs,Nearby &lan,qint64 peer,qint64 seq) {
    auto row=lan.shares.lookup(seq,peer);
    if (!row.next()) {
        return;
    }
    const auto name=row.value(0).toString();
    const int size=row.value(1).toInt();
    auto bytes=row.value(2).toByteArray();
    row.finish();
    PineDialog dialog(parent,theme,"只读笔记");
    dialog.resize(480,245);
    dialog.setMinimumWidth(390);
    ResizeEdge::install(&dialog);
    dialog.setObjectName("noteViewer");
    auto label=new QLabel(&dialog);
    label->setTextFormat(Qt::PlainText);
    label->setToolTip(name);
    label->setText(label->fontMetrics().elidedText(name,Qt::ElideMiddle,300)+"   ·   "+sizeText(size));
    label->setObjectName("heading");
    label->setWordWrap(true);
    dialog.body->addWidget(label);
    auto hint=new QLabel("仅在此窗口查看，关闭后不保留预览副本。",&dialog);
    hint->setWordWrap(true);
    dialog.body->addWidget(hint);
    auto open=new QPushButton("打开只读预览",&dialog);
    open->setObjectName("primary");
    open->setAutoDefault(false);
    dialog.body->addWidget(open);
    auto later=new QPushButton("暂不查看",&dialog);
    dialog.body->addWidget(later);
    QObject::connect(later,&QPushButton::clicked,&dialog,&QDialog::reject);
    QTimer timer;
    auto display=[&] {
        QString text;
        QHash<QString,QImage> images;
        if (!NoteBundle::unpack(bytes,text,images)) {
            hint->setText("预览内容不完整或图片格式不受支持。");
            open->hide();
            later->setText("关闭");
            return;
        }
        open->hide();
        later->hide();
        hint->hide();
        const auto available=dialog.screen()->availableGeometry();
        dialog.resize(QSize(780,680).boundedTo(available.size()-QSize(40,50)));
        dialog.move(available.center()-dialog.rect().center());
        auto reader=new Paper(theme,&dialog);
        reader->setObjectName("sharedReader");
        reader->setReadOnly(true);
        reader->setTextInteractionFlags(Qt::NoTextInteraction);
        reader->setContextMenuPolicy(Qt::NoContextMenu);
        reader->setAcceptDrops(false);
        reader->m_pSyntax->allowLocalImages=false;
        reader->applySizes(prefs.sizes);
        reader->m_pSyntax->faces=prefs.faces;
        dialog.body->addWidget(reader,1);
        // 首次高亮前确定实际可用宽度，避免图片按隐藏控件的默认尺寸排版。
        reader->show();
        dialog.layout()->activate();
        dialog.body->activate();
        reader->m_pSyntax->sharedImages=std::move(images);
        reader->loadNote(text,reader->m_pSyntax->sharedImages.isEmpty()&&(text.size()>=largeNoteCharacters||text.count('\n')>=largeNoteLines),false);
        bytes.clear();
        reader->setFocus();
    };
    QObject::connect(open,&QPushButton::clicked,&dialog,[&] {
        if (!bytes.isEmpty()) {
            display();
        } else if (lan.receiveNote(seq,peer)) {
            open->setEnabled(false);
            hint->setText("正在载入预览…");
            later->setText("取消预览");
            timer.start(100);
        } else {
            hint->setText("暂时无法预览，请检查局域网连接和好友关系。");
        }
    });
    QObject::connect(&timer,&QTimer::timeout,&dialog,[&] {
        if (lan.shares.retry()) {
            hint->setText(QString("正在载入预览   %1%").arg(lan.shares.progress()));
            return;
        }
        timer.stop();
        bytes=lan.shares.takePreview(seq,peer);
        lan.shares.cancel();
        if (!bytes.isEmpty()) {
            display();
        } else {
            hint->setText("预览未完成，请确认好友在线后重试。");
            open->setEnabled(true);
            later->setText("暂不查看");
        }
    });
    dialog.showUntilClosed();
    if (timer.isActive()) {
        lan.shares.cancel();
    }
}
}
