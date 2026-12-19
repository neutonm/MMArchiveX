#include "MainWindow.h"
#include "SmackerPlayer.h"
#include "SeekSlider.h"
#include "SpreadsheetEditor.h"
#include <QMediaMetaData>
#include <QShortcut>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <QStorageInfo>
#include <QFormLayout>
#include <QActionGroup>
#include <QTabWidget>
#include "ArchiveView.h"
#include "models/ArchiveModel.h"
#include "core/MMArchBackend.h"
#include "core/LodReader.h"
#include "core/SndReader.h"
#include "core/Animation.h"
#include <QRegularExpression>
#include <QSpinBox>
#include <QCheckBox>
#include <QProgressDialog>
#include <QEventLoop>
#include <QClipboard>
#include <QPointer>
#include <QScrollBar>
#include <QMediaPlayer>
#include <QPainter>
#include <QMouseEvent>
#include <QVideoWidget>
#include <QAudioOutput>
#include <QSlider>
#include <QResizeEvent>
#include <limits>
#include <functional>
#include <QBrush>
#include <QToolButton>
#include <QSizePolicy>
#include <QTableWidget>
#include <QColorDialog>
#include <QListWidget>
#include <QHBoxLayout>
#include <QAction>
#include <QTabBar>
#include <QSplitter>
#include <QStackedWidget>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QScrollArea>
#include <QImageReader>
#include <QPixmap>
#include <QFile>
#include <QTemporaryDir>
#include <QDesktopServices>
#include <QUrl>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSaveFile>
#include <QPushButton>
#include <QSet>
#include <QProcess>
#include <QMimeData>
#include <QCryptographicHash>
#include <QSignalBlocker>
#include <QFontDatabase>
#include <algorithm>
#include <utility>
#include <QVector>
#include <QApplication>
#include <QSysInfo>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStylePainter>
#include <QTimer>
#include <QToolBar>
#include <QStyle>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include "PreviewWidgets.h"
#include "PreferencesDialog.h"
#include "ArchiveLaunch.h"
#include "FileAssociations.h"
#ifdef MMQT_ENABLE_3D
#include "MapPreviewWidget.h"
#endif
using mmqt::Operation;
using mmqt::Request;

namespace {
class ArchivePathLabel final : public QLabel {
public:
    using QLabel::QLabel;

protected:
    void paintEvent(QPaintEvent *) override {
        QStylePainter painter(this);
        const auto area = contentsRect();
        const auto path = fontMetrics().elidedText(text(), Qt::ElideMiddle, area.width());
        painter.drawItemText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                             palette(), isEnabled(), path, foregroundRole());
    }
};
}

void MainWindow::buildUi() {
    setAcceptDrops(true); setWindowTitle("MMArchiveX"); resize(850, 560);
    auto *file = menuBar()->addMenu("&File");
    auto *edit = menuBar()->addMenu("&Archive");
    auto *settings = menuBar()->addMenu("&Settings");
    auto *help = menuBar()->addMenu("&Help");
    auto *toolbar = addToolBar("Archive"); toolbar->setObjectName("archiveToolbar"); toolbar->setMovable(false);toolbar->setIconSize(QSize(22,22)); toolbar->toggleViewAction()->setText("Show main archive toolbar");
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto action = [this](const QString &name, const QString &icon, const QKeySequence &key = {}) {
        auto image=QIcon::fromTheme(icon);
        if(image.isNull()&&!icon.isEmpty()) {
            static const QHash<QString,QStyle::StandardPixmap> fallback{
                {"document-new",QStyle::SP_FileIcon},{"document-open",QStyle::SP_DialogOpenButton},
                {"document-save",QStyle::SP_DialogSaveButton},{"document-save-as",QStyle::SP_DialogSaveButton},
                {"document-save-all",QStyle::SP_DialogSaveButton},{"edit-delete",QStyle::SP_TrashIcon},
                {"view-refresh",QStyle::SP_BrowserReload},{"media-playback-start",QStyle::SP_MediaPlay},
                {"application-exit",QStyle::SP_DialogCloseButton},{"tab-close",QStyle::SP_DialogCloseButton}};
            if(fallback.contains(icon))image=style()->standardIcon(fallback.value(icon));
        }
        auto *a = new QAction(image, name, this); a->setShortcut(key); return a;
    };
    new_ = action("&New archive…", "document-new", QKeySequence::New);
    duplicate_ = action("Save archive as / Duplicate…", "document-save-as", QKeySequence::SaveAs);
    closeTab_ = action("Close archive tab", "tab-close", QKeySequence(QStringLiteral("Ctrl+W")));
    previewAction_ = action("Show Preview Panel", "view-preview"); previewAction_->setCheckable(true); previewAction_->setChecked(QSettings().value("preview/enabled", true).toBool());
    external_ = action("Open in external editor", "document-edit", QKeySequence(QStringLiteral("Ctrl+Return")));
    reimport_ = action("Reimport edited resource…", "document-save", QKeySequence(QStringLiteral("Ctrl+Shift+I")));
    editor_ = action("Choose external editor…", "configure");
    builtin_ = action("Edit text in MMArchiveX…", "document-edit", QKeySequence(QStringLiteral("Ctrl+Shift+E")));
    tableEdit_ = action("Edit spreadsheet…", "x-office-spreadsheet", QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    replace_ = action("Replace resource…", "document-import");
    properties_ = action("Resource properties…", "document-properties", QKeySequence(QStringLiteral("Alt+Return")));
    copyImage_ = action("Copy image", "edit-copy"); copyImage_->setEnabled(false);
    compare_ = action("Compare archives…", "document-properties");
    merge_ = action("Merge another archive into this one…", "document-import");
    repairOrder_ = action("Repair Directory Order…", "document-edit");
    optimize_ = action("Compress / Optimize archive…", "document-save");
    copyResources_ = action("Copy resources", "edit-copy", QKeySequence::Copy);
    cutResources_ = action("Cut resources", "edit-cut", QKeySequence::Cut);
    pasteResources_ = action("Paste resources", "edit-paste", QKeySequence::Paste);
    for(auto *a:{copyResources_,cutResources_,pasteResources_})a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    paletteImport_ = action("Import BMP with palette ID…", "document-import");
    paletteManager_ = action("Palette manager…", "applications-graphics");
    statistics_ = action("Archive statistics…", "document-properties");
    batchRename_ = action("Batch rename…", "edit-rename");
    animation_=action("Sprite animation…", "media-playback-start");
    dependencies_=action("Palette dependencies…", "document-properties");
    auto settingToggle=[&](const QString &title,const QString &key, bool defaultValue=true) {
        auto *a=action(title,QString()); a->setCheckable(true); a->setChecked(QSettings().value(key,defaultValue).toBool());
        connect(a,&QAction::toggled,this,[key](bool enabled){QSettings().setValue(key,enabled);}); return a;
    };
    autoAudio_=settingToggle("Autoplay sound previews","preview/autoplayAudio");
    autoVideo_=settingToggle("Autoplay video previews","preview/autoplayVideo");
    loopVideo_=settingToggle("Loop video previews","preview/loopVideo");
    loopAudio_=settingToggle("Loop sound previews","preview/loopAudio",false);
    hex_ = action("View as hex (extracted)…", "document-properties", QKeySequence(QStringLiteral("Ctrl+H")));
    rawHex_ = action("View stored bytes (LOD hex)…", "document-properties", QKeySequence(QStringLiteral("Ctrl+Shift+H")));
    prepare_ = action("Prepare drag-out", "document-export");
    open_ = action("&Open…", "document-open", QKeySequence::Open);
    refresh_ = action("&Refresh", "view-refresh", QKeySequence(Qt::Key_F5));
    add_ = action("&Add files…", "list-add", QKeySequence(QStringLiteral("Ctrl+I")));
    extract_ = action("&Extract selected…", "document-save", QKeySequence(QStringLiteral("Ctrl+E")));
    extractAll_ = action("Extract &all…", "document-save-all");
    rename_ = action("Re&name…", "edit-rename", QKeySequence(Qt::Key_F2));
    remove_ = action("&Delete", "edit-delete", QKeySequence(Qt::Key_Delete));
    configure_ = action("Choose mmarch executable…", "configure");
    backup_ = action("Create backup before changes", "document-save"); backup_->setCheckable(true);
    file->addActions({new_,open_}); recentMenu_=file->addMenu("Open recent");
    file->addSeparator(); file->addActions({duplicate_,closeTab_}); file->addSeparator();
    auto *quit = action("&Quit", "application-exit", QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close); file->addAction(quit);
    edit->addActions({refresh_,statistics_,optimize_,repairOrder_});
    edit->addSeparator(); edit->addActions({add_,replace_,extract_,extractAll_});
    edit->addSeparator(); edit->addActions({copyResources_,cutResources_,pasteResources_,rename_,batchRename_,remove_});
    edit->addSeparator();
    auto *editors=edit->addMenu("Edit resource"); editors->addActions({builtin_,tableEdit_,external_,reimport_});
    auto *inspect=edit->addMenu("Inspect resource"); inspect->addActions({properties_,hex_,rawHex_,animation_,copyImage_,prepare_});
    auto *palettes=edit->addMenu("Palettes"); palettes->addActions({paletteImport_,paletteManager_,dependencies_});
    auto *maintenance=edit->addMenu("Archive tools"); maintenance->addActions({compare_,merge_});
    settings->addAction(previewAction_); settings->addSeparator();
    settings->addActions({autoAudio_,autoVideo_,loopAudio_,loopVideo_}); settings->addSeparator();
    help->addAction("About MMArchiveX", this, [this]{ QMessageBox::about(this, "About MMArchiveX", QString("MMArchiveX %1\nMight and Magic archive manager\nPowered by mmarch. ").arg(QCoreApplication::applicationVersion())); });
    help->addAction("Diagnostics…", this, [this] {
        QString report = QString("MMArchiveX %1\nQt %2\n%3 (%4)\nPlatform: %5\nmmarch: %6\nBackend version: %7\nFFmpeg: %8")
            .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()),
                 QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(),
                 QApplication::platformName(), executable_.isEmpty() ? QString("Not configured") : executable_,
                 version_, QStandardPaths::findExecutable("ffmpeg"));
#ifdef MMQT_ENABLE_3D
        report += "\n3D preview: enabled";
#else
        report += "\n3D preview: disabled";
#endif
        QDialog dialog(this);
        dialog.setWindowTitle("Diagnostics");
        auto *layout = new QVBoxLayout(&dialog);
        auto *details = new QPlainTextEdit(report, &dialog);
        details->setReadOnly(true);
        layout->addWidget(details);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
        auto *copy = buttons->addButton("Copy report", QDialogButtonBox::ActionRole);
        connect(copy, &QPushButton::clicked, &dialog, [report] { QApplication::clipboard()->setText(report); });
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);
        dialog.resize(520, 300);
        dialog.exec();
    });
    toolbar->addActions({new_, open_, refresh_}); toolbar->addSeparator(); toolbar->addActions({add_, extract_, extractAll_, rename_, remove_, optimize_});
    auto *central = new QWidget(this); auto *layout = new QVBoxLayout(central);
    tabs_ = new QTabBar(central); tabs_->setTabsClosable(true); tabs_->setExpanding(false); tabs_->setMovable(true);
    layout->addWidget(tabs_);
    search_ = new QLineEdit(central); search_->setPlaceholderText("Filter archive resources…"); search_->setClearButtonEnabled(true);
    auto *searchRow=new QHBoxLayout; searchRow->addWidget(search_,1);
    filterMode_=new QComboBox(central); filterMode_->addItems({"Contains","Wildcard","Extension","Regex","Missing palette IDs"}); searchRow->addWidget(filterMode_);
    auto *gridToggle=new QToolButton(central); gridToggle->setText("Grid"); gridToggle->setIcon(QIcon::fromTheme("view-grid")); gridToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); gridToggle->setToolTip("Switch between resource table and thumbnail grid"); gridToggle->setCheckable(true); searchRow->addWidget(gridToggle);
    auto *compact=settingToggle("Compact browser rows","browser/compact",false);
    compact->setIcon(QIcon::fromTheme("view-list-details"));
    auto *compactButton=new QToolButton(central); compactButton->setDefaultAction(compact); compactButton->setText("Compact"); connect(compact,&QAction::changed,compactButton,[this,compactButton]{compactButton->setText("Compact");compactButton->setEnabled(!browser_||browser_->currentIndex()==0);}); compactButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); compactButton->setToolTip("Compact rows (table view only)"); searchRow->addWidget(compactButton);
    auto *thumbSize=new QComboBox(central); thumbSize->addItems({"64","96","128","160"}); thumbSize->setCurrentText(QSettings().value("browser/thumbSize","96").toString()); thumbSize->setToolTip("Thumbnail size"); searchRow->addWidget(thumbSize); layout->addLayout(searchRow);
    model_ = new ArchiveModel(this); proxy_ = new ResourceProxy(this);
    proxy_->setSourceModel(model_); proxy_->setSortRole(Qt::UserRole+1); proxy_->setFilterKeyColumn(0); proxy_->setFilterCaseSensitivity(Qt::CaseInsensitive); proxy_->setSortCaseSensitivity(Qt::CaseInsensitive);
    view_ = new ArchiveView(central); view_->setModel(proxy_); view_->sortByColumn(0, Qt::AscendingOrder);
    view_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    view_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    for(int col=2;col<5;++col) view_->horizontalHeader()->setSectionResizeMode(col,QHeaderView::Interactive);
    view_->setColumnWidth(2,90); view_->setColumnWidth(3,100); view_->setColumnWidth(4,75);
    auto *sizeColumns=settingToggle("Show size and compression columns","archive/sizeColumns");
    auto updateColumns=[this](bool show){for(int col=2;col<5;++col) view_->setColumnHidden(col,!show);};
    updateColumns(sizeColumns->isChecked()); connect(sizeColumns,&QAction::toggled,this,updateColumns);
    auto *unitsGroup=new QActionGroup(this);unitsGroup->setExclusive(true);
    auto *unitMiB=new QAction("KiB below 1 MiB / MiB",unitsGroup),*unitAuto=new QAction("Adaptive B / KiB / MiB",unitsGroup),*unitBytes=new QAction("Bytes (exact)",unitsGroup);
    const QList<QAction*> unitActions{unitMiB,unitAuto,unitBytes};const int sizeMode=qBound(0,QSettings().value("browser/sizeMode",0).toInt(),2);
    auto setUnit=[this](int mode){model_->setMiBSizes(mode==0);model_->setReadableSizes(mode==1);QSettings().setValue("browser/sizeMode",mode);};
    for(int i=0;i<unitActions.size();++i){auto *a=unitActions.at(i);a->setCheckable(true);unitsGroup->addAction(a);connect(a,&QAction::triggered,this,[setUnit,i]{setUnit(i);});}unitActions.at(sizeMode)->setChecked(true);setUnit(sizeMode);
    view_->horizontalHeader()->restoreState(QSettings().value("browser/header").toByteArray());updateColumns(sizeColumns->isChecked());
    auto *headerSave=new QTimer(this);headerSave->setSingleShot(true);headerSave->setInterval(300);
    connect(view_->horizontalHeader(),&QHeaderView::sectionResized,headerSave,[headerSave]{headerSave->start();});
    connect(headerSave,&QTimer::timeout,this,[this]{QSettings().setValue("browser/header",view_->horizontalHeader()->saveState());});
    view_->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *splitter = new QSplitter(Qt::Horizontal, central);
    browser_=new QStackedWidget(splitter); browser_->addWidget(view_);
    grid_=new ArchiveGrid(browser_); grid_->setModel(proxy_); auto *unusedSelection=grid_->selectionModel(); grid_->setSelectionModel(view_->selectionModel()); if(unusedSelection && unusedSelection!=view_->selectionModel() && unusedSelection->parent()==grid_)unusedSelection->deleteLater(); browser_->addWidget(grid_); splitter->addWidget(browser_);
    thumbSize->setEnabled(false);
    auto setSize=[this,thumbSize]{const int n=thumbSize->currentText().toInt(); grid_->setIconSize(QSize(n,n)); grid_->setGridSize(QSize(n+28,n+qMax(32,grid_->fontMetrics().height()+18)));}; setSize();
    connect(thumbSize,&QComboBox::currentTextChanged,this,[setSize,thumbSize]{setSize();QSettings().setValue("browser/thumbSize",thumbSize->currentText());});
    grid_->viewport()->installEventFilter(this);thumbSize->setObjectName("thumbnailSize");
    connect(grid_->verticalScrollBar(),&QScrollBar::valueChanged,this,[this](int value){if(thumbCancel_&&qAbs(value-lastThumbScroll_)>qMax(1,grid_->verticalScrollBar()->pageStep()/2))thumbCancel_->store(true);lastThumbScroll_=value;if(thumbTimer_ && thumbTimer_->interval()!=35)thumbTimer_->setInterval(35);});
    auto *thumbnailDisk=settingToggle("Persistent thumbnail cache (128 MiB)","browser/persistentThumbnails");
    auto *prefetch=settingToggle("Preload nearby thumbnails","browser/prefetch");thumbnailPrefetch_=prefetch->isChecked();connect(prefetch,&QAction::toggled,this,[this](bool on){thumbnailPrefetch_=on;});
    connect(gridToggle,&QToolButton::toggled,this,[this,thumbSize,compactButton](bool enabled){browser_->setCurrentIndex(enabled?1:0); thumbSize->setEnabled(enabled); compactButton->setEnabled(!enabled); if(!enabled && thumbCancel_) thumbCancel_->store(true);if(thumbTimer_){if(enabled){thumbTimer_->setInterval(35);thumbTimer_->start();}else thumbTimer_->stop();}});
    thumbTimer_=new QTimer(this); thumbTimer_->setInterval(35); connect(thumbTimer_,&QTimer::timeout,this,&MainWindow::thumbnailTick);
    connect(&thumbWatcher_,&QFutureWatcher<QList<mmqt::PreviewData>>::finished,this,[this]{
        const auto batch=thumbWatcher_.result(); thumbCancel_.reset();
        if(archive_==thumbArchive_ && thumbEpoch_==previewEpoch_ && thumbKey_==mmqt::previewKey(executable_,archive_,QString())) {
            for(const auto &data:batch) {
                if(data.cancelled) continue;
                const auto icon=!data.image.isNull()?QIcon(QPixmap::fromImage(data.image)):QIcon::fromTheme(data.error.contains("palette",Qt::CaseInsensitive)?"dialog-warning":"image-missing");
                model_->setThumbnail(data.name,icon);
            }
        }
        QTimer::singleShot(0,this,&MainWindow::thumbnailTick);
    });
    auto *pane = new QWidget(splitter); auto *previewLayout = new QVBoxLayout(pane);
    auto *heading = new QLabel("Resource preview", pane); previewLayout->addWidget(heading);
    auto *quick=new QToolBar(pane);quick->setMovable(false);quick->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);quick->setIconSize(QSize(16,16));
    auto quickButton=[quick](QAction *a,const QString &label){auto *b=new QToolButton(quick);b->setDefaultAction(a);b->setText(label);b->setToolTip(a->text());b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);QObject::connect(a,&QAction::changed,b,[b,label,a]{b->setText(label);b->setToolTip(a->text());});quick->addWidget(b);};
    quickButton(builtin_,"Text");quickButton(tableEdit_,"Table");quickButton(copyImage_,"Copy");quickButton(animation_,"Animate");
    auto *encodingButton=new QToolButton(quick);encodingButton->setText("Encoding");encodingButton->setPopupMode(QToolButton::InstantPopup);auto *encodingMenu=new QMenu(encodingButton);encodingButton->setMenu(encodingMenu);quick->addWidget(encodingButton);
    auto *fullAction=quick->addAction(QIcon::fromTheme("view-fullscreen"),"Fullscreen");fullAction->setEnabled(false);fullPreview_=fullAction;connect(fullAction,&QAction::triggered,this,[this]{
#ifdef MMQT_ENABLE_3D
        if(mapPreview_&&displayedPreview_.map&&preview_->currentWidget()==mapPreview_){mapPreview_->toggleFullscreen();return;}
#endif
        if(smackerPlayer_&&smackerPlayer_->active()){smackerPlayer_->toggleFullscreen();return;}
        if(displayedPreview_.video && player_->hasVideo()){videoWidget_->setFullScreen(!videoWidget_->isFullScreen());videoWidget_->setFocus();return;}
        if(displayedPreview_.image.isNull()||displayedResource_!=selection().value(0))return;
        auto *window=new FullscreenImage(displayedPreview_.image,this);window->setWindowTitle(displayedPreview_.name);window->showFullScreen();window->setFocus();
    });previewLayout->addWidget(quick);
    encoding_ = new QComboBox(pane);
    encoding_->addItems({"Auto", "UTF-8", "Windows-1252", "Windows-1250", "Windows-1251", "ISO-8859-1"});
    // Upgrade the old default once, preserving subsequent manual overrides.
    const auto previous = QSettings().value("preview/encoding", "Windows-1252").toString();
    encoding_->setCurrentText(QSettings().value("preview/textEncoding", previous == "Windows-1252" ? QString("Auto") : previous).toString());
    encoding_->hide();auto *encodingGroup=new QActionGroup(encodingMenu);encodingGroup->setExclusive(true);
    for(int i=0;i<encoding_->count();++i){auto *a=encodingMenu->addAction(encoding_->itemText(i));a->setCheckable(true);encodingGroup->addAction(a);a->setChecked(i==encoding_->currentIndex());connect(a,&QAction::triggered,encoding_,[this,i]{if(!busy_)encoding_->setCurrentIndex(i);});connect(encoding_,&QComboBox::currentIndexChanged,a,[a,i](int index){a->setChecked(index==i);});}
    connect(encoding_,&QComboBox::currentTextChanged,encodingButton,[encodingButton](const QString &v){encodingButton->setToolTip("Text encoding: "+v);});encodingButton->setToolTip("Text encoding: "+encoding_->currentText());
    auto *controls = new QHBoxLayout; controls->addStretch(1);
    zoom_ = new QComboBox(pane); zoom_->addItems({"100%", "200%", "300%", "400%", "50%"}); zoom_->setCurrentText(QSettings().value("preview/zoom","100%").toString()); zoom_->setToolTip("Image zoom"); controls->addWidget(zoom_);
    stretch_=new QToolButton(pane); stretch_->setText("⛶"); stretch_->setIcon(QIcon::fromTheme("view-fullscreen")); stretch_->setCheckable(true); stretch_->setToolTip("Fit image to preview panel (preserve aspect ratio)"); stretch_->setChecked(QSettings().value("preview/stretch",false).toBool()); controls->addWidget(stretch_);
    previewLayout->addLayout(controls); zoom_->setEnabled(!stretch_->isChecked());
    preview_ = new QStackedWidget(pane);
    previewText_ = new QPlainTextEdit(preview_); previewText_->setReadOnly(true); previewText_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *scroll = new QScrollArea(preview_); scroll->setWidgetResizable(true);
    previewLabel_ = new FitImageLabel(scroll); previewLabel_->setTextFormat(Qt::PlainText); previewLabel_->setAlignment(Qt::AlignCenter); previewLabel_->setWordWrap(true); previewLabel_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored); scroll->setWidget(previewLabel_);
    preview_->addWidget(scroll); preview_->addWidget(previewText_);
    audioPage_=new QWidget(preview_); auto *audioLayout=new QVBoxLayout(audioPage_);
    audioTitle_=new QLabel(audioPage_); audioTitle_->setWordWrap(true); audioTitle_->setTextFormat(Qt::PlainText); audioLayout->addWidget(audioTitle_);
    videoWidget_=new QVideoWidget(audioPage_); videoWidget_->setAspectRatioMode(Qt::KeepAspectRatio); videoWidget_->setMinimumSize(0,120);videoWidget_->setFocusPolicy(Qt::StrongFocus);videoWidget_->installEventFilter(this); videoWidget_->hide(); audioLayout->addWidget(videoWidget_,1);
    waveform_=new WaveformWidget(audioPage_); waveform_->setMinimumHeight(90); waveform_->hide(); audioLayout->addWidget(waveform_,1);
    audioSeek_=new SeekSlider(audioPage_); audioSeek_->setTracking(false); audioSeek_->setRange(0,0); audioLayout->addWidget(audioSeek_);
    audioTime_=new QLabel("0:00 / 0:00",audioPage_); audioLayout->addWidget(audioTime_);
    auto *audioControls=new QHBoxLayout; audioPlay_=new QPushButton(QIcon::fromTheme("media-playback-start"),"Play",audioPage_); audioStop_=new QPushButton(QIcon::fromTheme("media-playback-stop"),"Stop",audioPage_);
    audioControls->addWidget(audioPlay_); audioControls->addWidget(audioStop_);
    auto *stepBack=new QPushButton("◀ Frame",audioPage_),*stepNext=new QPushButton("Frame ▶",audioPage_);audioControls->addWidget(stepBack);audioControls->addWidget(stepNext);audioLayout->addLayout(audioControls);
    auto step=[this](int direction){if(!displayedPreview_.video||!player_->isSeekable())return;const double fps=player_->metaData().value(QMediaMetaData::VideoFrameRate).toDouble();if(fps<=0)return;cancelMediaSeek();player_->pause();seekMedia(std::clamp(player_->position()+direction*qRound64(1000.0/fps),qint64(0),player_->duration()));};
    connect(stepBack,&QPushButton::clicked,this,[step]{step(-1);});connect(stepNext,&QPushButton::clicked,this,[step]{step(1);});
    auto *escapeVideo=new QShortcut(QKeySequence(Qt::Key_Escape),videoWidget_);connect(escapeVideo,&QShortcut::activated,this,[this]{videoWidget_->setFullScreen(false);});
    auto updateVideoButtons=[this,stepBack,stepNext]{const bool video=displayedPreview_.video&&player_->hasVideo();const bool seek=video&&player_->isSeekable()&&player_->metaData().value(QMediaMetaData::VideoFrameRate).toDouble()>0;stepBack->setVisible(video);stepNext->setVisible(video);fullPreview_->setEnabled(video||!displayedPreview_.image.isNull()||(smackerPlayer_&&smackerPlayer_->active())
#ifdef MMQT_ENABLE_3D
        ||bool(displayedPreview_.map)
#endif
        );stepBack->setEnabled(seek);stepNext->setEnabled(seek);};

    auto *volume=new QSlider(Qt::Horizontal,audioPage_); volume->setRange(0,100); volume->setValue(QSettings().value("preview/volume",75).toInt());
    auto *volumeRow=new QHBoxLayout; volumeRow->addWidget(new QLabel("Volume",audioPage_)); volumeRow->addWidget(volume); audioLayout->addLayout(volumeRow);
    player_=new QMediaPlayer(this); audioOutput_=new QAudioOutput(this); player_->setAudioOutput(audioOutput_); audioOutput_->setVolume(volume->value()/100.0f);
    connect(player_,&QMediaPlayer::hasVideoChanged,this,updateVideoButtons);connect(player_,&QMediaPlayer::seekableChanged,this,updateVideoButtons);connect(player_,&QMediaPlayer::metaDataChanged,this,updateVideoButtons);updateVideoButtons();
    auto updateLoops=[this]{player_->setLoops((displayedPreview_.video?loopVideo_->isChecked():loopAudio_->isChecked())?QMediaPlayer::Infinite:QMediaPlayer::Once);};
    connect(loopVideo_,&QAction::toggled,this,updateLoops);connect(loopAudio_,&QAction::toggled,this,updateLoops);
    auto *quickLoop=settingToggle("Low-latency video loop (may trim final frames)","preview/quickLoop");
    compatVideo_=inspect->addAction("Prepare MP4 compatibility preview",this,[this]{fallbackVideo();});compatVideo_->setEnabled(false);
    compatVideo_->setToolTip("Try a cached, seek-friendly MP4 if direct SMK playback loops slowly. The first conversion takes time.");
    auto *loopTimer=new QTimer(this);loopTimer->setTimerType(Qt::PreciseTimer);loopTimer->setInterval(10);
    connect(player_,&QMediaPlayer::positionChanged,this,[this](qint64 pos){
        loopPositionAnchor_=pos;loopPositionClock_.start();
        if(loopSeekPending_ && pos<=100) {loopSeekPending_=false;loopRequestClock_.invalidate();}
    });
    connect(loopTimer,&QTimer::timeout,this,[this,quickLoop]{
        if(!quickLoop->isChecked()||!loopVideo_->isChecked()||!displayedPreview_.video||displayedPreview_.bink||!player_->isSeekable()||audioSeek_->isSliderDown()||player_->playbackState()!=QMediaPlayer::PlayingState||player_->duration()<500)return;
        if(player_->mediaStatus()==QMediaPlayer::StalledMedia || player_->mediaStatus()==QMediaPlayer::LoadingMedia)return;
        if(loopSeekPending_) {
            // A slow seek must not cause multiple simultaneous seeks. Qt's normal
            // looping remains the fallback if the requested seek never completes.
            if(loopRequestClock_.isValid() && loopRequestClock_.elapsed()>1500 && player_->position()>100 && player_->position()<player_->duration()-150) {loopSeekPending_=false;loopRequestClock_.invalidate();}
            return;
        }
        const auto position=player_->position();
        // positionChanged may only be emitted every 50–100 ms. Estimate between
        // recent samples, not across a stalled decoder or an entire clip.
        const auto age=loopPositionClock_.isValid() && loopPositionAnchor_==position?loopPositionClock_.elapsed():qint64(-1);
        const auto mediaDuration=player_->duration();
        const auto videoEnd=displayedPreview_.videoDurationMs>0?qMin(mediaDuration,displayedPreview_.videoDurationMs):mediaDuration;
        // Some SMKs carry a longer audio timeline than their picture stream.
        // Don't wait for a second of frozen picture to finish playing audio.
        const bool audioTail=mediaDuration>videoEnd+40 && position>=videoEnd;
        if(audioTail || mmqt::nearVideoLoopEnd(videoEnd,position,age,player_->playbackRate())) {
            loopSeekPending_=true;loopRequestClock_.start();loopPositionClock_.invalidate();player_->setPosition(0);
        }
    });
    connect(player_,&QMediaPlayer::playbackStateChanged,loopTimer,[this,loopTimer](QMediaPlayer::PlaybackState state){
        loopPositionClock_.invalidate();loopPositionAnchor_=-1;loopSeekPending_=false;loopRequestClock_.invalidate();
        if(state==QMediaPlayer::PlayingState&&displayedPreview_.video)loopTimer->start();else loopTimer->stop();
    });
    waveform_->seek=[this](double fraction){if(player_->isSeekable())seekMedia(qRound64(fraction*player_->duration()));};
    connect(player_,&QMediaPlayer::metaDataChanged,this,&MainWindow::updateMediaInfo);
    connect(volume,&QSlider::valueChanged,this,[this](int value){audioOutput_->setVolume(value/100.0f); QSettings().setValue("preview/volume",value);});
    connect(audioPlay_,&QPushButton::clicked,this,[this]{if(mediaSeekTimer_&&mediaSeekTimer_->isActive()){mediaSeekResume_=!mediaSeekResume_;return;}if(player_->playbackState()==QMediaPlayer::PlayingState) player_->pause(); else player_->play();});
    connect(audioStop_,&QPushButton::clicked,this,[this]{cancelMediaSeek();player_->stop();});
    mediaSeekTimer_=new QTimer(this);mediaSeekTimer_->setSingleShot(true);mediaSeekTimer_->setInterval(160);
    connect(mediaSeekTimer_,&QTimer::timeout,this,[this]{const bool resume=mediaSeekResume_;audioOutput_->setMuted(mediaSeekMuted_);cancelMediaSeek();if(resume&&audioDir_&&displayedPreview_.bink)player_->play();});
    connect(audioSeek_,&QSlider::sliderReleased,this,[this]{seekMedia(audioSeek_->sliderPosition());});
    // Keyboard steps are committed without intercepting programmatic position updates.
    connect(audioSeek_,&QSlider::actionTriggered,this,[this](int){if(!audioSeek_->isSliderDown()&&!static_cast<SeekSlider*>(audioSeek_)->processingPointerEvent())seekMedia(audioSeek_->sliderPosition());});
    connect(player_,&QMediaPlayer::playbackStateChanged,this,[this](QMediaPlayer::PlaybackState state){ const bool playing=state==QMediaPlayer::PlayingState; audioPlay_->setText(playing?"Pause":"Play"); audioPlay_->setIcon(QIcon::fromTheme(playing?"media-playback-pause":"media-playback-start")); });
    const auto updateTime=[this]{
        const auto time=[](qint64 ms){ const auto sec=ms/1000; return QString("%1:%2").arg(sec/60).arg(sec%60,2,10,QChar('0')); };
        const auto cap=[](qint64 ms){return int(std::clamp(ms,qint64(0),qint64(std::numeric_limits<int>::max())));};
        audioSeek_->setMaximum(cap(player_->duration())); if(!audioSeek_->isSliderDown()&&!(mediaSeekTimer_&&mediaSeekTimer_->isActive())) audioSeek_->setValue(cap(player_->position()));
        audioTime_->setText(time(player_->position())+" / "+time(player_->duration()));
        waveform_->setProgress(player_->duration()>0?double(player_->position())/player_->duration():0.0);
    };
    connect(player_,&QMediaPlayer::durationChanged,this,[this,updateTime](qint64){updateTime();updateMediaInfo();});
    connect(player_,&QMediaPlayer::positionChanged,this,[updateTime](qint64){updateTime();});
    connect(player_,&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error,const QString &message){
        if(directPlayback_) {const auto key=previewWanted_;QTimer::singleShot(0,this,[this,key]{if(key==previewWanted_)fallbackVideo();});}
        else if(audioDir_) audioTitle_->setText(displayedPreview_.name+"\nPlayback error: "+message+"\nCheck Qt Multimedia backend and ffmpeg installation.");
    });
    connect(player_,&QMediaPlayer::mediaStatusChanged,this,[this](QMediaPlayer::MediaStatus state){
        if(directPlayback_ && (state==QMediaPlayer::InvalidMedia || (state==QMediaPlayer::LoadedMedia && (!player_->hasVideo() || (displayedPreview_.expectsAudio&&!player_->hasAudio()))))) {
            const auto key=previewWanted_; QTimer::singleShot(0,this,[this,key]{if(key==previewWanted_ && (!player_->hasVideo() || (displayedPreview_.expectsAudio&&!player_->hasAudio()) || player_->mediaStatus()==QMediaPlayer::InvalidMedia))fallbackVideo();});
        }
    });
    preview_->addWidget(audioPage_);
    smackerPlayer_=new SmackerPlayer(preview_);preview_->addWidget(smackerPlayer_);
    auto *nativeVolume=smackerPlayer_->volumeControl(); nativeVolume->setValue(volume->value());
    connect(volume,&QSlider::valueChanged,nativeVolume,&QSlider::setValue);
    connect(nativeVolume,&QSlider::valueChanged,volume,&QSlider::setValue);
    connect(loopVideo_,&QAction::toggled,smackerPlayer_,[this](bool loop){smackerPlayer_->setLoop(loop);});
    auto *nativeSmacker=settingToggle("Native Smacker playback (short videos)","preview/nativeSmacker");
    connect(nativeSmacker,&QAction::toggled,this,[this]{invalidatePreviews();if(!busy_)previewTimer_->start();});
    previewLayout->addWidget(preview_, 1);
    imageInfo_=new QLabel(pane); imageInfo_->setTextFormat(Qt::PlainText); imageInfo_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed); imageInfo_->setMinimumHeight(imageInfo_->fontMetrics().height()*2+4); imageInfo_->setWordWrap(true); imageInfo_->setText("Image: —   |   Palette: —"); previewLayout->addWidget(imageInfo_);
    splitter->addWidget(pane); splitter->setStretchFactor(0, 3); splitter->setStretchFactor(1, 2); splitter->setSizes({550, 330});splitter->restoreState(QSettings().value("window/previewSplitter").toByteArray());connect(splitter,&QSplitter::splitterMoved,this,[splitter]{QSettings().setValue("window/previewSplitter",splitter->saveState());});
    pane->setVisible(previewAction_->isChecked()); layout->addWidget(splitter, 1);
    editStatus_ = new QLabel(central); editStatus_->setTextFormat(Qt::PlainText); editStatus_->setWordWrap(true); editStatus_->hide(); layout->addWidget(editStatus_);
    previewTimer_ = new QTimer(this); previewTimer_->setSingleShot(true); previewTimer_->setInterval(45);
    editTimer_ = new QTimer(this); editTimer_->setInterval(1500); editTimer_->start();
    connect(editTimer_, &QTimer::timeout, this, &MainWindow::showEditState);
    connect(previewTimer_, &QTimer::timeout, this, &MainWindow::requestPreview);
    connect(encoding_, &QComboBox::currentTextChanged, this, [this](const QString &value){ QSettings().setValue("preview/textEncoding", value); if (!busy_ && displayedPreview_.text) renderPreview(displayedPreview_); });
    const auto redrawImage=[this]{if(displayedPreview_.image.isNull()||preview_->currentIndex()!=0)return;
        const int percent=zoom_->currentText().chopped(1).toInt();
        auto target=(displayedPreview_.originalSize.isValid()?displayedPreview_.originalSize:displayedPreview_.image.size())*(percent/100.0);
        target=target.scaled(target.boundedTo(QSize(3200,3200)),Qt::KeepAspectRatio);
        previewLabel_->setPreviewImage(displayedPreview_.image,target,stretch_->isChecked());};
    connect(zoom_, &QComboBox::currentTextChanged, this, [redrawImage](const QString &zoom){QSettings().setValue("preview/zoom",zoom);redrawImage();});
    connect(stretch_, &QToolButton::toggled, this, [this,redrawImage](bool checked){ QSettings().setValue("preview/stretch",checked); zoom_->setEnabled(!checked); redrawImage(); });
    connect(previewAction_, &QAction::toggled, this, [this,pane](bool enabled){ pane->setVisible(enabled); QSettings().setValue("preview/enabled", enabled); if (enabled) requestPreview(); else { previewTimer_->stop(); clearPreview(); } });
    clearPreview();
    browser_->setAccessibleDescription("Drop archives to open tabs; drop other files to add or replace resources.");
    setCentralWidget(central);
    status_ = new QLabel(this); backendStatus_ = new QLabel(this); progress_ = new QProgressBar(this);
    archivePathStatus_ = new ArchivePathLabel(this);
    archivePathStatus_->setTextFormat(Qt::PlainText);
    archivePathStatus_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    statusBar()->addWidget(status_);
    statusBar()->addWidget(archivePathStatus_, 1);
    progress_->setRange(0, 0); progress_->setFixedWidth(100); progress_->setTextVisible(false); progress_->hide();
    statusBar()->addPermanentWidget(progress_);cancelOperation_=new QPushButton("Cancel",this);cancelOperation_->hide();statusBar()->addPermanentWidget(cancelOperation_);statusBar()->addPermanentWidget(backendStatus_);
    connect(cancelOperation_,&QPushButton::clicked,this,[this]{if(operationCancel_){operationCancel_->store(true);cancelOperation_->setEnabled(false);status_->setText("Cancelling at next safe point…");}});
    operationTimer_=new QTimer(this); auto *elapsed=operationTimer_;elapsed->setInterval(500);connect(elapsed,&QTimer::timeout,this,[this]{if(!busy_||!operationClock_.isValid())return;static const QStringList names{"Detect backend","List archive","Import resources","Extract resources","Delete resources","Rename resource","Batch rename","Create archive","Compare archives","Merge archives","Restore backup","Optimize archive","Transfer resources","Duplicate archive","Repair directory order"};status_->setText(QString("%1 — %2 s%3").arg(names.value(int(pending_.operation))).arg(operationClock_.elapsed()/1000).arg(operationCancel_&&operationCancel_->load()?QString(" (cancelling)"):QString()));});
    maintenance->addSeparator();
    auto *restoreAction=maintenance->addAction("Browse / restore backups…",this,&MainWindow::restoreBackup);
    restoreBackups_=restoreAction;

    connect(new_, &QAction::triggered, this, &MainWindow::createArchive);
    connect(duplicate_, &QAction::triggered, this, &MainWindow::duplicateArchive);
    connect(closeTab_, &QAction::triggered, this, [this]{ closeTab(tabs_->currentIndex()); });
    connect(tabs_, &QTabBar::currentChanged, this, &MainWindow::switchTab);
    connect(tabs_, &QTabBar::tabCloseRequested, this, &MainWindow::closeTab);
    connect(editor_, &QAction::triggered, this, &MainWindow::chooseEditor);
    connect(builtin_, &QAction::triggered, this, [this]{editBuiltin(false);});
    connect(tableEdit_, &QAction::triggered, this, [this]{editBuiltin(true);});
    connect(replace_, &QAction::triggered, this, &MainWindow::replaceResource);
    connect(properties_, &QAction::triggered, this, &MainWindow::resourceProperties);
    connect(copyImage_, &QAction::triggered, this, [this]{if(!displayedPreview_.image.isNull()&&selection().size()==1&&displayedResource_==selection().first())QApplication::clipboard()->setImage(displayedPreview_.image);});
    connect(compare_, &QAction::triggered, this, &MainWindow::compareArchives);
    connect(merge_, &QAction::triggered, this, &MainWindow::mergeArchives);
    connect(repairOrder_, &QAction::triggered, this, &MainWindow::repairDirectoryOrder);
    connect(optimize_,&QAction::triggered,this,&MainWindow::optimizeArchive);
    connect(copyResources_,&QAction::triggered,this,[this]{copyResources(false);});
    connect(cutResources_,&QAction::triggered,this,[this]{copyResources(true);});
    connect(pasteResources_,&QAction::triggered,this,&MainWindow::pasteResources);
    for(auto *a:{copyResources_,cutResources_,pasteResources_}){view_->addAction(a);grid_->addAction(a);}
    tabs_->addAction(pasteResources_);
    connect(paletteImport_, &QAction::triggered, this, &MainWindow::importWithPalette);
    connect(paletteManager_, &QAction::triggered, this, &MainWindow::managePalettes);
    connect(statistics_, &QAction::triggered, this, &MainWindow::archiveStatistics);
    connect(animation_,&QAction::triggered,this,&MainWindow::animationPlayer);
    connect(dependencies_,&QAction::triggered,this,&MainWindow::paletteDependencies);
    tabs_->setContextMenuPolicy(Qt::CustomContextMenu); connect(tabs_,&QWidget::customContextMenuRequested,this,&MainWindow::showTabMenu);
    tabs_->installEventFilter(this);
    auto *diskCache=settingToggle("Keep converted videos on disk (256 MiB limit)","preview/persistentVideoCache");
    auto *clearCache=new QAction("Clear preview caches…",this); connect(clearCache,&QAction::triggered,this,[this]{
        if(busy_) return;
        if(previewInFlight_ || thumbCancel_) {QMessageBox::information(this,"Preview caches","Finish the current preview before clearing the caches."); return;}
        invalidatePreviews();
        bool ok = mmqt::clearVideoCache();
        const auto root = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (!root.isEmpty()) {
            QDir thumbs(QDir(root).filePath("thumbnails-v1"));
            for (const auto &file : thumbs.entryInfoList({"*.png"}, QDir::Files | QDir::NoSymLinks))
                if (!QFile::remove(file.absoluteFilePath())) ok = false;
        }
        if (!ok) QMessageBox::warning(this,"Preview caches","Could not clear all cached previews; retry later.");
        else statusBar()->showMessage("Preview caches cleared.",5000);
    });
    auto *autoReload=settingToggle("Reload externally changed archives","archive/autoReload");
    reloadTimer_=new QTimer(this); reloadTimer_->setInterval(2000); reloadTimer_->start();
    connect(reloadTimer_,&QTimer::timeout,this,[this,autoReload]{
        if(busy_ || archive_.isEmpty() || !autoReload->isChecked() || QApplication::activeModalWidget()) return;
        const auto previewStamp=mmqt::previewKey(executable_,archive_,QString());if(!thumbnailStamp_.isEmpty()&&previewStamp!=thumbnailStamp_){if(thumbCancel_)thumbCancel_->store(true);model_->clearThumbnails();invalidatePreviews();if(selection().size()==1&&previewAction_->isChecked())previewTimer_->start();}thumbnailStamp_=previewStamp;
        const QFileInfo f(archive_); const auto stamp=QString::number(f.size())+":"+QString::number(f.lastModified().toMSecsSinceEpoch());
        if(f.isFile() && archiveStamps_.contains(archive_) && archiveStamps_.value(archive_)!=stamp) {archiveStamps_[archive_]=stamp; start({Operation::List,archive_});}
    });
    auto compactRows=[this](bool on){auto *h=view_->verticalHeader();h->setSectionResizeMode(QHeaderView::Fixed);h->setMinimumSectionSize(1);view_->setIconSize(QSize(on?12:20,on?12:20));const int height=view_->fontMetrics().height()+(on?4:14);h->setDefaultSectionSize(height);view_->viewport()->update();};compactRows(compact->isChecked());connect(compact,&QAction::toggled,this,compactRows);
    auto *confirmImport=settingToggle("Confirm resource imports","archive/confirmImport");auto *confirmDelete=settingToggle("Confirm resource deletion","archive/confirmDelete");settings->addActions({confirmImport,confirmDelete});
    auto *inheritType=settingToggle("Preselect active archive type when creating archives","archive/inheritType");
    auto *backupTransfer=settingToggle("Back up archives before resource transfers","archive/backupTransfer");
    auto *autoSortDirectory = settingToggle("Sort LOD directories after edits", "archive/autoSortDirectory", true);
    auto *backupOptimize=settingToggle("Back up archives before optimization","archive/backupOptimize");
    tablePreviewAction_=settingToggle("Detect tab-delimited data tables in previews","preview/dataTables");
    connect(tablePreviewAction_, &QAction::toggled, this, [this] {
        if (!busy_ && displayedPreview_.text) renderPreview(displayedPreview_);
    });
    auto *fontPreview=settingToggle("Preview Might and Magic FNT bitmap fonts","preview/fonts");
    connect(fontPreview,&QAction::toggled,this,[this]{if(thumbCancel_)thumbCancel_->store(true);model_->clearThumbnails();invalidatePreviews();if(!busy_)previewTimer_->start();});
    auto *binkBuffered=settingToggle("Buffered Bink playback (smooth seeking, short videos)","preview/binkBuffered");
    connect(binkBuffered,&QAction::toggled,this,[this]{invalidatePreviews();if(!busy_)previewTimer_->start();});
    auto *binkCompat=settingToggle("Prefer MP4 compatibility playback for Bink (more reliable seeking)","preview/binkCompat",false);
    connect(binkCompat,&QAction::toggled,this,[this]{invalidatePreviews();if(!busy_)previewTimer_->start();});
#ifdef MMQT_ENABLE_3D
    auto *mapEnabled=settingToggle("Enable static MM7 map previews","map/enabled");
    auto *mapTextures=settingToggle("Automatically find nearby LOD textures","map/nearbyTextures");
    for(auto *a:{mapEnabled,mapTextures})connect(a,&QAction::toggled,this,[this]{invalidatePreviews();if(!busy_)previewTimer_->start();});
#endif
    auto *associations=new QAction("Register archive file associations…",this);
    connect(associations,&QAction::triggered,this,[this]{registerFileAssociations(this);});
    settings->addSeparator();
    auto *preferencesAction=settings->addAction("&Preferences…"); preferences_=preferencesAction;
    preferencesAction->setShortcut(QKeySequence::Preferences);
    connect(preferencesAction,&QAction::triggered,this,[=]{
        if(busy_)return;
        PreferencesDialog dialog(this);
        dialog.addPage("General", "Workspace and archive behavior", {toolbar->toggleViewAction(),autoReload,inheritType});
        dialog.addPage("Browser", "Resource list and thumbnail display", {sizeColumns,compact,thumbnailDisk,prefetch});
        dialog.addChoice("Stored / expanded sizes",unitActions);
        dialog.addCombo("Thumbnail size",thumbSize);
        dialog.addPage("Preview", "Image, font and text display", {previewAction_,fontPreview,tablePreviewAction_});
        dialog.addCheck("Fit images to preview panel",stretch_);
        dialog.addCombo("Image zoom",zoom_);
        dialog.addCombo("Text encoding",encoding_);
#ifdef MMQT_ENABLE_3D
        dialog.addPage("3D Preview", "Static Might and Magic 7 levels, nearby textures and fly camera", {mapEnabled,mapTextures});
#endif
        dialog.addPage("Multimedia", "Playback, looping and compatibility", {autoAudio_,loopAudio_,autoVideo_,loopVideo_,nativeSmacker,binkBuffered,binkCompat,quickLoop,diskCache});
        dialog.addSlider("Playback volume",volume);
        dialog.addCommand(clearCache);
        dialog.addPage("Archives", "Directory order, backups and confirmations", {autoSortDirectory,backup_,backupTransfer,backupOptimize,confirmImport,confirmDelete});
        dialog.addBackupOptions();
        dialog.addPage("Tools", "External programs and archive backend", {});
        dialog.addCommand(configure_,executable_.isEmpty()?QString("mmarch not detected"):executable_);
        dialog.addCommand(editor_,editorExecutable_.isEmpty()?QString("System default editor"):editorExecutable_);
        QAction reuseFiles("Open associated files in an existing window", &dialog);
        reuseFiles.setCheckable(true);
        reuseFiles.setChecked(QSettings().value(ArchiveLaunch::reuseSetting, true).toBool());
        connect(&reuseFiles, &QAction::toggled, &dialog, [](bool enabled) {
            QSettings().setValue(ArchiveLaunch::reuseSetting, enabled);
        });
        dialog.addPage("File associations", "Choose how files open from your file manager", {&reuseFiles});
        dialog.addCommand(associations,"Registers LOD, SND, VID, PAC, LWD, HWL and saved-game extensions. Existing defaults are changed only after an explicit choice.");
        dialog.exec();
    });
    connect(batchRename_, &QAction::triggered, this, &MainWindow::batchRename);
    connect(hex_, &QAction::triggered, this, [this]{ viewHex(false); });
    connect(rawHex_, &QAction::triggered, this, [this]{ viewHex(true); });
    connect(external_, &QAction::triggered, this, &MainWindow::openExternal);
    connect(reimport_, &QAction::triggered, this, &MainWindow::reimportExternal);
    connect(prepare_, &QAction::triggered, this, [this]{ prepareDrag(false); });
    connect(view_, &ArchiveView::dragRequested, this, [this]{ prepareDrag(true); });
    connect(view_, &QTableView::doubleClicked, this, [this]{ openExternal(); });
    connect(open_, &QAction::triggered, this, &MainWindow::chooseArchive);
    connect(refresh_, &QAction::triggered, this, [this]{ if (!archive_.isEmpty()) start({Operation::List, archive_}); });
    connect(add_, &QAction::triggered, this, &MainWindow::chooseFiles);
    connect(extract_, &QAction::triggered, this, [this]{ extractFiles(false); });
    connect(extractAll_, &QAction::triggered, this, [this]{ extractFiles(true); });
    connect(remove_, &QAction::triggered, this, &MainWindow::removeFiles);
    connect(rename_, &QAction::triggered, this, &MainWindow::renameFile);
    connect(configure_, &QAction::triggered, this, &MainWindow::chooseBackend);
    connect(backup_, &QAction::toggled, this, [](bool enabled){ QSettings().setValue("archive/backup", enabled); });
    connect(search_, &QLineEdit::textChanged, this, [this]{updateFilter();});
    connect(filterMode_,&QComboBox::currentIndexChanged,this,[this]{updateFilter();});
    connect(grid_,&ArchiveGrid::filesDropped,this,&MainWindow::handleDrop);
    connect(grid_,&ArchiveGrid::dragRequested,this,[this]{prepareDrag(true);});
    connect(grid_,&QListView::doubleClicked,this,[this]{openExternal();});
    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(grid_,&QWidget::customContextMenuRequested,this,[this](const QPoint &p){ QMenu menu(this); populateResourceMenu(menu); menu.exec(grid_->viewport()->mapToGlobal(p)); });
    connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this]{ refreshActions(); if (!busy_ && !changingTab_) { if(selection().size()!=1){clearPreview();}else{const bool keepImage=!displayedPreview_.image.isNull()&&preview_->currentIndex()==0;stopAudio();if(!keepImage){previewLabel_->resetFit();previewLabel_->setMinimumSize(0,0);previewLabel_->setText("Loading selected resource…");preview_->setCurrentIndex(0);}if(previewCancel_)previewCancel_->store(true);previewWanted_.clear();copyImage_->setEnabled(false);fullPreview_->setEnabled(false);displayedResource_.clear();displayedPreview_={};imageInfo_->setText("Loading selected resource…");if(previewAction_->isChecked())previewTimer_->start();} } });
    connect(view_, &ArchiveView::filesDropped, this, &MainWindow::handleDrop);
    connect(view_, &QWidget::customContextMenuRequested, this, [this](const QPoint &p){
        QMenu menu(this); populateResourceMenu(menu); menu.exec(view_->viewport()->mapToGlobal(p));
    });
}
void MainWindow::populateResourceMenu(QMenu &menu) {
    menu.addActions({copyResources_,cutResources_,pasteResources_});
    menu.addSeparator(); menu.addActions({builtin_,tableEdit_,external_,reimport_,animation_,copyImage_});
    menu.addSeparator(); menu.addActions({add_,replace_,extract_,extractAll_,prepare_,rename_,batchRename_,remove_});
    menu.addSeparator(); menu.addActions({properties_,hex_,rawHex_});
}
