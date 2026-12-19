#include "MainWindow.h"
#include "PreviewWidgets.h"
#include "LineNumberEdit.h"
#ifdef MMQT_ENABLE_3D
#include "MapPreviewWidget.h"
#endif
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
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
using mmqt::Operation;
using mmqt::Request;
namespace {
QString decodePreview(const QByteArray &bytes, const QString &encoding) {
    if (encoding == "UTF-8") return QString::fromUtf8(bytes);
    if (encoding == "ISO-8859-1") return QString::fromLatin1(bytes);
    static constexpr ushort cp1252[] = {
        0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd,
        0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178,
        0x00a0, 0x00a1, 0x00a2, 0x00a3, 0x00a4, 0x00a5, 0x00a6, 0x00a7, 0x00a8, 0x00a9, 0x00aa, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x00af,
        0x00b0, 0x00b1, 0x00b2, 0x00b3, 0x00b4, 0x00b5, 0x00b6, 0x00b7, 0x00b8, 0x00b9, 0x00ba, 0x00bb, 0x00bc, 0x00bd, 0x00be, 0x00bf,
        0x00c0, 0x00c1, 0x00c2, 0x00c3, 0x00c4, 0x00c5, 0x00c6, 0x00c7, 0x00c8, 0x00c9, 0x00ca, 0x00cb, 0x00cc, 0x00cd, 0x00ce, 0x00cf,
        0x00d0, 0x00d1, 0x00d2, 0x00d3, 0x00d4, 0x00d5, 0x00d6, 0x00d7, 0x00d8, 0x00d9, 0x00da, 0x00db, 0x00dc, 0x00dd, 0x00de, 0x00df,
        0x00e0, 0x00e1, 0x00e2, 0x00e3, 0x00e4, 0x00e5, 0x00e6, 0x00e7, 0x00e8, 0x00e9, 0x00ea, 0x00eb, 0x00ec, 0x00ed, 0x00ee, 0x00ef,
        0x00f0, 0x00f1, 0x00f2, 0x00f3, 0x00f4, 0x00f5, 0x00f6, 0x00f7, 0x00f8, 0x00f9, 0x00fa, 0x00fb, 0x00fc, 0x00fd, 0x00fe, 0x00ff,
    };
    static constexpr ushort cp1250[] = {
        0x20ac, 0xfffd, 0x201a, 0xfffd, 0x201e, 0x2026, 0x2020, 0x2021, 0xfffd, 0x2030, 0x0160, 0x2039, 0x015a, 0x0164, 0x017d, 0x0179,
        0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0xfffd, 0x2122, 0x0161, 0x203a, 0x015b, 0x0165, 0x017e, 0x017a,
        0x00a0, 0x02c7, 0x02d8, 0x0141, 0x00a4, 0x0104, 0x00a6, 0x00a7, 0x00a8, 0x00a9, 0x015e, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x017b,
        0x00b0, 0x00b1, 0x02db, 0x0142, 0x00b4, 0x00b5, 0x00b6, 0x00b7, 0x00b8, 0x0105, 0x015f, 0x00bb, 0x013d, 0x02dd, 0x013e, 0x017c,
        0x0154, 0x00c1, 0x00c2, 0x0102, 0x00c4, 0x0139, 0x0106, 0x00c7, 0x010c, 0x00c9, 0x0118, 0x00cb, 0x011a, 0x00cd, 0x00ce, 0x010e,
        0x0110, 0x0143, 0x0147, 0x00d3, 0x00d4, 0x0150, 0x00d6, 0x00d7, 0x0158, 0x016e, 0x00da, 0x0170, 0x00dc, 0x00dd, 0x0162, 0x00df,
        0x0155, 0x00e1, 0x00e2, 0x0103, 0x00e4, 0x013a, 0x0107, 0x00e7, 0x010d, 0x00e9, 0x0119, 0x00eb, 0x011b, 0x00ed, 0x00ee, 0x010f,
        0x0111, 0x0144, 0x0148, 0x00f3, 0x00f4, 0x0151, 0x00f6, 0x00f7, 0x0159, 0x016f, 0x00fa, 0x0171, 0x00fc, 0x00fd, 0x0163, 0x02d9,
    };
    static constexpr ushort cp1251[] = {
        0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021, 0x20ac, 0x2030, 0x0409, 0x2039, 0x040a, 0x040c, 0x040b, 0x040f,
        0x0452, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0xfffd, 0x2122, 0x0459, 0x203a, 0x045a, 0x045c, 0x045b, 0x045f,
        0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6, 0x00a7, 0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407,
        0x00b0, 0x00b1, 0x0406, 0x0456, 0x0491, 0x00b5, 0x00b6, 0x00b7, 0x0451, 0x2116, 0x0454, 0x00bb, 0x0458, 0x0405, 0x0455, 0x0457,
        0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, 0x0418, 0x0419, 0x041a, 0x041b, 0x041c, 0x041d, 0x041e, 0x041f,
        0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429, 0x042a, 0x042b, 0x042c, 0x042d, 0x042e, 0x042f,
        0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, 0x0438, 0x0439, 0x043a, 0x043b, 0x043c, 0x043d, 0x043e, 0x043f,
        0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447, 0x0448, 0x0449, 0x044a, 0x044b, 0x044c, 0x044d, 0x044e, 0x044f,
    };
    const ushort *table = encoding == "Windows-1250" ? cp1250 : encoding == "Windows-1251" ? cp1251 : cp1252;
    QString text; text.reserve(bytes.size());
    for (unsigned char ch : bytes) text.append(QChar(ch < 128 ? ushort(ch) : table[ch-128]));
    return text;
}
auto textEncoder(const QString &encoding) {
    // Build the inverse of the existing single-byte decode tables; undefined bytes are rejected.
    QHash<QChar, char> inverse;
    if (encoding != "UTF-8") {
        for (int i = 0; i < 256; ++i) {
            const auto decoded = decodePreview(QByteArray(1, char(i)), encoding);
            if (decoded.size() == 1 && decoded[0] != QChar(0xfffd)) inverse.insert(decoded[0], char(i));
        }
    }
    return [encoding, inverse](const QString &text, QByteArray &out) {
        out.clear();
        if (encoding == "UTF-8") { out = text.toUtf8(); return QString::fromUtf8(out) == text; }
        for (QChar c : text) { if (!inverse.contains(c)) return false; out.append(inverse.value(c)); }
        return true;
    };
}
QByteArray fileHash(const QString &path) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) return {};
    return hash.result();
}
QStringList outputFiles(const QString &directory) {
    QStringList files;
    for (const auto &f : QDir(directory).entryInfoList(QDir::Files | QDir::Hidden | QDir::NoSymLinks)) files << f.absoluteFilePath();
    return files;
}
// Keep only a page of bytes in memory, including for multi-megabyte resources.
void hexDialog(QWidget *parent, const QString &path, qint64 base, qint64 size, const QString &title) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || base<0 || size<0 || base>file.size() || size>file.size()-base) {
        QMessageBox::warning(parent,"Hex viewer","Cannot read resource bytes."); return;
    }
    const QFileInfo original(path);
    const auto stamp=original.lastModified(); const auto fileSize=original.size();
    QDialog dialog(parent); dialog.setWindowTitle(title); dialog.resize(800,600);
    auto *layout=new QVBoxLayout(&dialog);
    auto *info=new QLabel(&dialog); info->setTextFormat(Qt::PlainText); layout->addWidget(info);
    auto *text=new QPlainTextEdit(&dialog); text->setReadOnly(true); text->setLineWrapMode(QPlainTextEdit::NoWrap); text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont)); layout->addWidget(text,1);
    auto *row=new QHBoxLayout; auto *prev=new QPushButton("Previous",&dialog); auto *next=new QPushButton("Next",&dialog);
    auto *go=new QLineEdit(&dialog); go->setPlaceholderText("Hex offset (e.g. 1A00)"); auto *jump=new QPushButton("Go",&dialog);
    row->addWidget(prev); row->addWidget(next); row->addWidget(go,1); row->addWidget(jump); layout->addLayout(row);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog); layout->addWidget(buttons); QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    constexpr qint64 pageSize=4096; qint64 offset=0;
    auto render=[&]{
        const QFileInfo now(path);
        if(now.size()!=fileSize || now.lastModified()!=stamp) { text->setPlainText("Source changed. Close and reopen the viewer."); prev->setEnabled(false); next->setEnabled(false); jump->setEnabled(false); go->setEnabled(false); return; }
        if(!file.seek(base+offset)) { text->setPlainText(file.errorString()); return; }
        const auto bytes=file.read(qMin(pageSize,size-offset)); QString out;
        for(qsizetype i=0;i<bytes.size();i+=16) {
            out+=QString("%1  ").arg(offset+i,8,16,QChar('0')); QString ascii;
            for(qsizetype j=i;j<i+16;++j) { if(j<bytes.size()) {const auto c=static_cast<unsigned char>(bytes[j]); out+=QString("%1 ").arg(int(c),2,16,QChar('0')); ascii+=c>=32 && c<127?QChar(ushort(c)):QChar('.');} else out+="   "; }
            out+=" |"+ascii+"|\n";
        }
        text->setPlainText(out); info->setText(QString("Offset 0x%1 • %2 of %3 bytes").arg(offset,0,16).arg(bytes.size()).arg(size));
        prev->setEnabled(offset>0); next->setEnabled(offset+pageSize<size);
    };
    QObject::connect(prev,&QPushButton::clicked,&dialog,[&]{ offset=qMax(qint64(0),qint64(offset-pageSize)); render(); });
    QObject::connect(next,&QPushButton::clicked,&dialog,[&]{ if(offset+pageSize<size) offset+=pageSize; render(); });
    auto seek=[&]{ bool ok=false; const auto value=go->text().trimmed().toLongLong(&ok,16); if(ok && value>=0 && value<size) { offset=value; render(); } else QMessageBox::information(&dialog,"Offset","Enter a hexadecimal offset within the resource."); };
    QObject::connect(jump,&QPushButton::clicked,&dialog,seek); QObject::connect(go,&QLineEdit::returnPressed,&dialog,seek);
    render(); dialog.exec();
}
QString canonical(const QString &path) {
    const QFileInfo info(path); const auto c = info.canonicalFilePath();
    return c.isEmpty() ? info.absoluteFilePath() : c;
}
QString chooseArchiveDestination(QWidget *parent, const QString &caption,
                                 const QString &suggestedPath, const QString &extension) {
    // Native dialogs can append the filter's suffix even when the filename
    // already has that extension in a different case.
    auto path = QFileDialog::getSaveFileName(parent, caption, suggestedPath, "All files (*)",
                                             nullptr, QFileDialog::DontConfirmOverwrite);
    if (!path.isEmpty() && QFileInfo(path).suffix().isEmpty()) path += "." + extension;
    return path;
}
}
MainWindow::~MainWindow() {
    if (thumbTimer_) thumbTimer_->stop();
    if (previewTimer_) previewTimer_->stop();
    if (reloadTimer_) reloadTimer_->stop();
    if (editTimer_) editTimer_->stop();
    if (thumbCancel_) thumbCancel_->store(true);
    if (previewCancel_) previewCancel_->store(true);
    if (operationCancel_) operationCancel_->store(true);
    disconnect(&thumbWatcher_,nullptr,this,nullptr);
    disconnect(&previewWatcher_,nullptr,this,nullptr);
    disconnect(&watcher_,nullptr,this,nullptr);
    stopAudio();
    thumbWatcher_.waitForFinished(); previewWatcher_.waitForFinished(); watcher_.waitForFinished();
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    buildUi();
    QSettings settings;
    executable_ = mmqt::MMArchBackend::resolveExecutable(settings.value("backend/path").toString(),
                                                        QCoreApplication::applicationDirPath());
    editorExecutable_ = settings.value("editor/executable").toString();
    backup_->setChecked(settings.value("archive/backup", true).toBool());
    restoreGeometry(settings.value("window/geometry").toByteArray());restoreState(settings.value("window/state").toByteArray());
    connect(&watcher_, &QFutureWatcher<mmqt::Result>::finished, this, &MainWindow::finished);
    connect(&previewWatcher_, &QFutureWatcher<mmqt::PreviewData>::finished, this, &MainWindow::previewFinished);
    showRecent();
    refreshActions();
    // Defer detection so a command-line archive can be opened immediately instead.
    QTimer::singleShot(0, this, [this] {
        if (busy_ || executable_.isEmpty()) return;
        start({Operation::Version});
    });
}
void MainWindow::chooseBackend() {
    previewTimer_->stop();
    if (busy_) return;
    const QString path = QFileDialog::getOpenFileName(this, "Select mmarch executable", executable_.isEmpty() ? QDir::homePath() : QFileInfo(executable_).absolutePath());
    if (path.isEmpty()) return;
    if (!QFileInfo(path).isExecutable()) { QMessageBox::warning(this, "Invalid executable", "Selected file is not executable."); return; }
    invalidateDrag(); invalidatePreviews(); executable_ = path; version_.clear(); QSettings().setValue("backend/path", path); start({Operation::Version});
}
void MainWindow::chooseArchive() {
    previewTimer_->stop();
    const QStringList paths = QFileDialog::getOpenFileNames(this, "Open archive", QSettings().value("archive/lastDirectory", QDir::homePath()).toString(), "Game archives (*.lod *.LOD *.snd *.SND *.vid *.VID *.pac *.lwd *.LWD *.hwl *.HWL *.mm6 *.mm7 *.dod);;All files (*)");
    if (!paths.isEmpty()) openArchives(paths);
}
void MainWindow::openArchive(const QString &path) { openArchives({path}); }
void MainWindow::openArchives(const QStringList &paths) {
    for (const auto &path : paths) {
        const auto absolute = QFileInfo(path).absoluteFilePath();
        if (!openQueue_.contains(absolute)) openQueue_ << absolute;
    }
    nextArchive();
}
void MainWindow::nextArchive() {
    if (busy_) return;
    while (!openQueue_.isEmpty()) {
        const auto path = openQueue_.takeFirst();
        int existing = -1;
        for (int i = 0; i < tabs_->count(); ++i) if (canonical(tabs_->tabData(i).toString()) == canonical(path)) { existing = i; break; }
        if (existing >= 0) { tabs_->setCurrentIndex(existing); continue; }
        start({Operation::List, path}); return;
    }
}
void MainWindow::handleDrop(const QStringList &files) {
    if (busy_) return;
    QStringList archives, resources;
    for (const auto &file : files) (mmqt::isArchivePath(file) ? archives : resources) << file;
    // Mixed drops import resources into the previously active tab, never into a newly opened tab.
    if (!resources.isEmpty()) {
        if (archive_.isEmpty()) QMessageBox::information(this, "No target archive", "Loose files were not imported. Open an archive first.");
        else addFiles(resources);
    }
    if (!archives.isEmpty()) openArchives(archives);
}
void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (busy_ || (event->source() == view_ || event->source() == grid_) || !event->mimeData()->hasUrls()) { event->ignore(); return; }
    for (const auto &url : event->mimeData()->urls()) if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) { event->ignore(); return; }
    event->setDropAction(Qt::CopyAction); event->accept();
}
void MainWindow::dropEvent(QDropEvent *event) {
    if (busy_ || (event->source() == view_ || event->source() == grid_)) { event->ignore(); return; }
    QStringList files;
    for (const auto &url : event->mimeData()->urls()) {
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) { event->ignore(); return; }
        files << url.toLocalFile();
    }
    if (files.isEmpty()) { event->ignore(); return; }
    event->setDropAction(Qt::CopyAction); event->accept(); handleDrop(files);
}
QStringList MainWindow::selection() const {
    QStringList names;
    for (const auto &range : view_->selectionModel()->selection()) {
        if(range.left()>0 || range.right()<0) continue;
        for(int row=range.top();row<=range.bottom();++row) names << proxy_->index(row,0).data(Qt::UserRole).toString();
    }
    return names;
}
void MainWindow::chooseFiles() {
    previewTimer_->stop();
    const auto files = QFileDialog::getOpenFileNames(this, "Add or replace resources", QSettings().value("files/importDirectory", QFileInfo(archive_).absolutePath()).toString());
    if (!files.isEmpty()) { QSettings().setValue("files/importDirectory", QFileInfo(files.first()).absolutePath()); addFiles(files); }
}
void MainWindow::addFiles(const QStringList &files) {
    previewTimer_->stop();
    if (busy_ || archive_.isEmpty() || files.isEmpty()) return;
    if (mmqt::isSpecialArchive(archive_)) { QMessageBox::information(this,"Import resources","To add resources to this archive, copy them from a compatible archive tab and paste here."); return; }
    if (QSettings().value("archive/confirmImport",true).toBool() && QMessageBox::question(this, "Add resources", QString("Import %1 file(s)? Existing resources with matching archive names will be replaced.\n\n%2").arg(files.size()).arg(backup_->isChecked() ? "A backup will be created." : "Backups are disabled."), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    start({Operation::Add, archive_, files, {}, backup_->isChecked()});
}
void MainWindow::extractFiles(bool all) {
    previewTimer_->stop();
    if (busy_ || archive_.isEmpty()) return;
    const QStringList names = all ? QStringList() : selection();
    if (!all && names.isEmpty()) return;
    const auto destination = QFileDialog::getExistingDirectory(this, "Extract resources (existing files will not be overwritten)", QSettings().value("files/extractDirectory", QFileInfo(archive_).absolutePath()).toString());
    if (destination.isEmpty()) return;
    QSettings().setValue("files/extractDirectory", destination);
    start({Operation::Extract, archive_, names, destination});
}
void MainWindow::removeFiles() {
    previewTimer_->stop();
    const auto names = selection(); if (busy_ || names.isEmpty()) return;
    if (QSettings().value("archive/confirmDelete",true).toBool() && QMessageBox::question(this, "Delete resources", QString("Permanently delete %1 selected resource(s) from the archive?\n%2").arg(names.size()).arg(backup_->isChecked() ? "A backup will be created." : "Backups are disabled."), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    start({Operation::Remove, archive_, names, {}, backup_->isChecked()});
}
void MainWindow::renameFile() {
    previewTimer_->stop();
    const auto names = selection(); if (busy_ || names.size() != 1) return;
    bool ok = false;
    const auto name = QInputDialog::getText(this, "Rename resource", "New archive filename (including extension):", QLineEdit::Normal, names.first(), &ok);
    if (!ok || name == names.first()) return;
    if (!mmqt::MMArchBackend::safeName(name)) { QMessageBox::warning(this, "Invalid name", "Enter a plain filename without paths or wildcard characters."); return; }
    start({Operation::Rename, archive_, {names.first(), name}, {}, backup_->isChecked()});
}
void MainWindow::batchRename() {
    const auto names=selection(); if(busy_ || names.size()<2 || mmqt::isSpecialArchive(archive_)) return;
    QDialog d(this); d.setWindowTitle("Batch rename"); d.resize(700,460); auto *layout=new QVBoxLayout(&d);
    auto *hint=new QLabel("Edit the proposed names or apply a literal find/replace. Existing target names are rejected. All changes are committed together with a backup.",&d); hint->setWordWrap(true); layout->addWidget(hint);
    auto *row=new QHBoxLayout; layout->addLayout(row); auto *find=new QLineEdit(&d); find->setPlaceholderText("Find (case-sensitive)"); auto *replace=new QLineEdit(&d); replace->setPlaceholderText("Replace with"); auto *apply=new QPushButton("Apply",&d); row->addWidget(find);row->addWidget(replace);row->addWidget(apply);
    auto *table=new QTableWidget(names.size(),2,&d); table->setHorizontalHeaderLabels({"Current name","Proposed name"});table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);layout->addWidget(table);
    for(int i=0;i<names.size();++i) {auto *old=new QTableWidgetItem(names[i]);old->setFlags(old->flags() & ~Qt::ItemIsEditable);table->setItem(i,0,old);table->setItem(i,1,new QTableWidgetItem(names[i]));}
    connect(apply,&QPushButton::clicked,&d,[&]{if(find->text().isEmpty())return;for(int i=0;i<names.size();++i){auto value=names[i];value.replace(find->text(),replace->text());table->item(i,1)->setText(value);}});
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&d);layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    if(d.exec()!=QDialog::Accepted)return;QStringList pairs;
    for(int i=0;i<names.size();++i){const auto next=table->item(i,1)->text();if(next==names[i])continue;if(!mmqt::MMArchBackend::safeName(next)){QMessageBox::warning(this,"Invalid name",next);return;}pairs<<names[i]<<next;}
    if(pairs.isEmpty())return;
    if(QMessageBox::question(this,"Batch rename",QString("Rename %1 resources? A backup will be created.").arg(pairs.size()/2),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    start({Operation::BatchRename,archive_,pairs,{},true});
}
void MainWindow::start(const Request &request, Purpose purpose) {
    if (busy_) return;
    previewTimer_->stop(); clearPreview(); if(thumbCancel_) thumbCancel_->store(true);
    if (request.operation != Operation::Extract && request.operation != Operation::Version && request.operation != Operation::Compare && (request.operation != Operation::List || listings_.contains(request.archive))) invalidatePreviews();
    pending_ = request;
    pending_.autoSortDirectory = QSettings().value("archive/autoSortDirectory", true).toBool();
    pending_.backupDirectory=QSettings().value("archive/backupDirectory").toString();pending_.backupLimit=QSettings().value("archive/backupLimit",0).toInt();purpose_ = purpose; busy_ = true; refreshActions(); progress_->show();status_->setText("Working…");operationClock_.start();operationCancel_=std::make_shared<std::atomic_bool>(false);cancelOperation_->setEnabled(true);cancelOperation_->show();
    const auto executable = executable_;
    const auto cancel=operationCancel_;const auto job=pending_;
    watcher_.setFuture(QtConcurrent::run([executable, request=job,cancel]{
        auto result=mmqt::MMArchBackend(executable,cancel).execute(request);
        if(result.ok && request.operation!=Operation::Extract && request.operation!=Operation::Version && request.operation!=Operation::Compare)
            { const auto path=request.operation==Operation::Duplicate?request.destination:request.archive;result.extensions=mmqt::resourceExtensions(path); result.stats=mmqt::resourceStats(path); }
        return result;
    }));
}
void MainWindow::finished() {
    const auto result = watcher_.result(); busy_ = false; progress_->hide();cancelOperation_->hide();operationCancel_.reset();
    const auto purpose = purpose_;
    if (purpose == Purpose::Drag || purpose == Purpose::Edit || purpose == Purpose::Builtin || purpose == Purpose::Table || purpose == Purpose::Hex) {
        const auto files = pendingDir_ ? outputFiles(pendingDir_->path()) : QStringList{};
        const QFileInfo source(pending_.archive);
        const bool changed = source.size() != exportSize_ || source.lastModified() != exportModified_;
        if (!result.ok || files.isEmpty() || changed) {
            const auto error = !result.ok ? result.error : changed ? QString("Archive changed during extraction; retry.") : QString("No output files");
            QMessageBox::critical(this, "Export failed", error);
        } else if (purpose == Purpose::Hex) {
            hexDialog(this,files.first(),0,QFileInfo(files.first()).size(),"Extracted bytes — "+pending_.files.first());
        } else if ((purpose == Purpose::Builtin || purpose == Purpose::Table)) {
            // Handled below by the built-in editing dialog after export.
            const auto path = files.first();
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly) || file.size() > 16 * 1024 * 1024) { QMessageBox::warning(this, "Cannot edit", "Text editing is limited to 16 MiB."); }
            else {
                const auto raw = file.readAll(); file.close();
                editTextFile(path, raw, purpose == Purpose::Table);
                if (busy_) { refreshActions(); return; }
            }
        } else if (purpose == Purpose::Drag) {
            dragNames_ = pending_.files; std::sort(dragNames_.begin(), dragNames_.end());
            dragPaths_ = files; dragArchive_ = pending_.archive;
            dragModified_ = exportModified_; dragSize_ = exportSize_;
            // Keep all prepared files until app exit, including earlier drag transfers.
            pendingDir_->setAutoRemove(false);
            statusBar()->showMessage("Files ready: drag the same selection to Dolphin again.", 15000);
        } else {
            editArchive_ = pending_.archive; editName_ = pending_.files.first(); editFile_ = files.first();
            editModified_ = exportModified_; editSize_ = exportSize_; editHash_ = fileHash(editFile_);
            pendingDir_->setAutoRemove(false); // Preserve user edits even after this app exits.
            const QFileInfo edited(editFile_); editFileModified_ = edited.lastModified(); editFileSize_ = edited.size();
            const bool launched = editorExecutable_.isEmpty() ? QDesktopServices::openUrl(QUrl::fromLocalFile(editFile_)) : QProcess::startDetached(editorExecutable_, {editFile_});
            if (!launched) QMessageBox::warning(this, "Cannot launch editor", "Open this file manually:\n" + editFile_);
            showEditState();
        }
        pendingDir_.reset(); refreshActions(); nextArchive(); if (!busy_) requestPreview(); return;
    }
    if (!result.ok) {
        if (pending_.operation == Operation::Version) version_.clear();
        QMessageBox::critical(this, "Operation failed", result.error + (purpose == Purpose::BuiltinSave && pendingDir_ ? "\nEdited file preserved at: " + pendingDir_->path() : QString()));
    } else {
        if (pending_.operation == Operation::Version) version_ = result.message;
        else if (pending_.operation == Operation::List || pending_.operation == Operation::Create || pending_.operation == Operation::Duplicate) {
            const auto path=pending_.operation==Operation::Duplicate?pending_.destination:pending_.archive;
            showArchive(path, result.entries, result.extensions, result.stats);
            QSettings().setValue("archive/lastDirectory", QFileInfo(path).absolutePath());
        } else if (pending_.operation == Operation::Compare) {
            QDialog dialog(this); dialog.setWindowTitle("Archive comparison"); dialog.resize(780, 520);
            auto *layout = new QVBoxLayout(&dialog); auto *report = new QPlainTextEdit(&dialog); report->setReadOnly(true); report->setPlainText(result.message); layout->addWidget(report);
            auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject); layout->addWidget(buttons); dialog.exec();
        } else if (pending_.operation != Operation::Extract) {
            invalidateDrag(); showArchive(pending_.archive, result.entries, result.extensions, result.stats);
            if(pending_.operation==Operation::Transfer&&pending_.cut){
                if(result.sourceRemoved){
                    const auto src=pending_.sourceArchive;
                    if(listings_.contains(src)){
                        listings_[src]=result.sourceEntries;extensions_[src]=result.sourceExtensions;stats_[src]=result.sourceStats;
                        const QFileInfo f(src);archiveStamps_[src]=QString::number(f.size())+":"+QString::number(f.lastModified().toMSecsSinceEpoch());
                        for(int i=0;i<tabs_->count();++i)if(tabs_->tabData(i).toString()==src)tabs_->setTabToolTip(i,src+"\n"+archiveTypes_.value(src)+" • "+mmqt::readableSize(f.size()));
                    }
                    clipboardNames_.clear();clipboardArchive_.clear();clipboardCut_=false;
                }else QMessageBox::warning(this,"Cut partially completed",result.message+"\nDestination contains the copied resources. Source was not removed.");
            }
            if (purpose == Purpose::Reimport) {
                const QFileInfo info(editArchive_); editSize_ = info.size(); editModified_ = info.lastModified(); editHash_ = reimportHash_;
                if (fileHash(editFile_) == editHash_) { const QFileInfo edited(editFile_); editFileModified_ = edited.lastModified(); editFileSize_ = edited.size(); }
                showEditState();
            }
        }
        if (!result.message.isEmpty() && pending_.operation != Operation::Version && pending_.operation != Operation::Compare) {
            statusBar()->showMessage(result.message, 15000);
            if (pending_.operation == Operation::Extract) QMessageBox::information(this, "Extraction complete", result.message);
        }
    }
    if (purpose == Purpose::BuiltinSave && result.ok && pendingDir_) pendingDir_->setAutoRemove(true);
    if (purpose == Purpose::Reimport || purpose == Purpose::BuiltinSave || purpose == Purpose::Replace) pendingDir_.reset();
    refreshActions(); nextArchive(); if (!busy_) requestPreview();
}
void MainWindow::refreshActions() {
    if(operationTimer_){if(busy_&&!operationTimer_->isActive())operationTimer_->start();else if(!busy_)operationTimer_->stop();}
    const bool ready = !busy_ && !archive_.isEmpty() && (!executable_.isEmpty() || mmqt::isSpecialArchive(archive_));
    const bool canTransfer = ready && QFileInfo(archive_).isWritable() && !QFileInfo(archive_).isSymLink();
    const bool writable = canTransfer && !mmqt::isSpecialArchive(archive_);
    const auto selected = selection();
    const auto count = selected.size();
    if(restoreBackups_)restoreBackups_->setEnabled(canTransfer);
    if(preferences_)preferences_->setEnabled(!busy_);
    animation_->setEnabled(ready && count>0 && std::all_of(selected.cbegin(), selected.cend(), [this](const QString &name){return animationImage(name);}));
    if (compatVideo_) compatVideo_->setEnabled(ready && count==1 && directPlayback_ && displayedResource_==selected.value(0)); dependencies_->setEnabled(ready);
    paletteManager_->setEnabled(ready); statistics_->setEnabled(ready); batchRename_->setEnabled(writable && count>1);
    repairOrder_->setEnabled(writable && archive_.endsWith(".lod", Qt::CaseInsensitive));
    optimize_->setEnabled(writable);duplicate_->setEnabled(ready);
    copyResources_->setEnabled(ready&&count>0);cutResources_->setEnabled(canTransfer&&count>0);
    pasteResources_->setEnabled(canTransfer&&!clipboardNames_.isEmpty()&&clipboardArchive_!=archive_);
    merge_->setEnabled(writable); paletteImport_->setEnabled(writable && QFileInfo(archive_).suffix().compare("lod",Qt::CaseInsensitive)==0);
    recentMenu_->setEnabled(!busy_); const bool textSelected=count==1 && QSet<QString>{"txt","ini","lua","csv","tsv","json","xml","cfg","log","md","str","tab"}.contains(QFileInfo(selected.value(0)).suffix().toLower()); builtin_->setEnabled(ready && textSelected && writable); tableEdit_->setEnabled(ready && textSelected && writable); replace_->setEnabled(writable && count==1); properties_->setEnabled(ready && count==1); copyImage_->setEnabled(ready && count==1 && !displayedPreview_.image.isNull() && displayedResource_==selected.value(0)); compare_->setEnabled(ready); hex_->setEnabled(ready && count==1); rawHex_->setEnabled(ready && count==1);
    editor_->setEnabled(!busy_); new_->setEnabled(!busy_ && !executable_.isEmpty()); closeTab_->setEnabled(!busy_ && tabs_->count() > 0); tabs_->setEnabled(!busy_);
    external_->setEnabled(ready && count == 1); prepare_->setEnabled(ready && count > 0);
    reimport_->setEnabled(writable && !editFile_.isEmpty()); encoding_->setEnabled(!busy_); previewAction_->setEnabled(!busy_);
    open_->setEnabled(!busy_); configure_->setEnabled(!busy_); backup_->setEnabled(!busy_);
    refresh_->setEnabled(ready); add_->setEnabled(writable); extract_->setEnabled(ready && count > 0);
    extractAll_->setEnabled(ready && model_->rowCount() > 0); remove_->setEnabled(canTransfer && count > 0); rename_->setEnabled(writable && count == 1);
    view_->setEnabled(!busy_); grid_->setEnabled(!busy_); search_->setEnabled(!busy_); filterMode_->setEnabled(!busy_);
    backendStatus_->setText(executable_.isEmpty() ? "mmarch not found" : (version_.isEmpty() ? "mmarch configured" : "mmarch " + version_)); backendStatus_->setToolTip(executable_);
    if (!busy_) status_->setText(archive_.isEmpty() ? "Open a game archive to begin." : QString("%1 | %2 resources | %3 visible | %4 selected").arg(archiveTypes_.value(archive_)).arg(model_->rowCount()).arg(proxy_->rowCount()).arg(count));
}
void MainWindow::closeEvent(QCloseEvent *event) {
    if (busy_) { QMessageBox::information(this, "Operation running", "Wait for the active archive operation to finish before closing."); event->ignore(); return; }
    if (!editFile_.isEmpty() && fileHash(editFile_) != editHash_ && QMessageBox::question(this, "Unimported edits", "The edited resource has not been reimported. Close anyway? The file is preserved at:\n" + editFile_, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) { event->ignore(); return; }
    QStringList session; for (int i = 0; i < tabs_->count(); ++i) session << tabs_->tabData(i).toString();
    QSettings().setValue("browser/header",view_->horizontalHeader()->saveState()); QSettings().setValue("archive/lastSession", session); QSettings().setValue("window/geometry", saveGeometry()); QSettings().setValue("window/state",saveState()); QMainWindow::closeEvent(event);
}

void MainWindow::createArchive() {
    previewTimer_->stop();
    const QStringList types{"mmiconslod", "mm78gameslod", "mmbitmapslod", "mmspriteslod", "mm8loclod", "mm6gameslod", "mm78save", "mm6save", "mmsnd", "mm6vid", "h3mm78vid", "h3lod", "h3snd"};
    bool ok = false;
    QStringList choices; for(const auto &id:types) choices<<id+" — "+mmqt::archiveTypeDescription(id);
    int initial=0;
    if(QSettings().value("archive/inheritType",true).toBool()&&!archive_.isEmpty()){
        const auto label=archiveTypes_.value(archive_);
        for(int i=0;i<types.size();++i)if(label.endsWith("("+types.at(i)+")")){initial=i;break;}
    }
    const auto choice = QInputDialog::getItem(this, "New archive", "Choose the archive format for the resources you intend to store:", choices, initial, false, &ok);
    if (!ok) return;
    const auto type=types.value(choices.indexOf(choice)); if(type.isEmpty())return;
    QString extension = "lod";
    if (type.endsWith("snd")) extension = "snd";
    if (type.endsWith("vid")) extension = "vid";
    if(type=="mm78save") extension="mm7"; else if(type=="mm6save") extension="mm6";
    const auto directory = QDir(QSettings().value("archive/lastDirectory", QDir::homePath()).toString());
    const auto path = chooseArchiveDestination(this, "Create empty archive", directory.filePath("new." + extension), extension);
    if (path.isEmpty()) return;
    Request request{Operation::Create, QFileInfo(path).absoluteFilePath()}; request.archiveType = type;
    start(request);
}
void MainWindow::duplicateArchive(){
    if(busy_||archive_.isEmpty())return;
    const QFileInfo source(archive_);const auto suffix=source.suffix();
    const auto path = chooseArchiveDestination(this, "Save archive as / Duplicate",
                                               source.dir().filePath(source.completeBaseName()+"-copy."+suffix), suffix);
    if (path.isEmpty()) return;
    const QFileInfo target(path);if(target.exists()||target.isSymLink()||target.suffix().compare(suffix,Qt::CaseInsensitive)!=0){QMessageBox::warning(this,"Duplicate archive","Choose a new filename with the original extension. Existing files are not overwritten.");return;}
    Request r{Operation::Duplicate,archive_,{},target.absoluteFilePath(),false};r.expectedSize=source.size();r.expectedModified=source.lastModified();start(r);
}
void MainWindow::showArchive(const QString &path, const QStringList &entries, const QHash<QString,QString> &extensions, const QHash<QString,mmqt::ResourceStats> &stats) {
    const QFileInfo f(path); archiveStamps_[path]=QString::number(f.size())+":"+QString::number(f.lastModified().toMSecsSinceEpoch());
    listings_[path] = entries; extensions_[path]=extensions; stats_[path]=stats; archiveTypes_[path]=mmqt::archiveTypeName(path);
    auto recent = QSettings().value("archive/recent").toStringList(); recent.removeAll(path); recent.prepend(path); while (recent.size() > 12) recent.removeLast(); QSettings().setValue("archive/recent", recent); showRecent();
    int index = -1;
    for (int i = 0; i < tabs_->count(); ++i) if (tabs_->tabData(i).toString() == path) { index = i; break; }
    { const QSignalBlocker block(tabs_);
      if (index < 0) { index = tabs_->addTab(QFileInfo(path).fileName()); tabs_->setTabData(index, path); tabs_->setTabToolTip(index, path); }
      tabs_->setTabToolTip(index,path+"\n"+archiveTypes_.value(path)+" • "+mmqt::readableSize(f.size())); tabs_->setCurrentIndex(index);
    }
    switchTab(index);
}
void MainWindow::switchTab(int index) {
    if (busy_) return;
    if(!archive_.isEmpty()){gridScroll_[archive_]=grid_->verticalScrollBar()->value();tableScroll_[archive_]=view_->verticalScrollBar()->value();selectedNames_[archive_]=selection().value(0);}
    changingTab_ = true; previewTimer_->stop(); clearPreview(); invalidateDrag(); if(thumbCancel_) thumbCancel_->store(true); ++previewEpoch_;
    archive_ = index < 0 ? QString() : tabs_->tabData(index).toString();thumbnailStamp_=archive_.isEmpty()?QString():mmqt::previewKey(executable_,archive_,QString());
    const auto displayPath = QDir::toNativeSeparators(archive_);
    archivePathStatus_->setText(displayPath.isEmpty() ? QString() : QStringLiteral("| ") + displayPath);
    archivePathStatus_->setToolTip(displayPath.isEmpty() ? QString() : Qt::convertFromPlainText(displayPath, Qt::WhiteSpacePre));
    model_->setEntries(listings_.value(archive_), extensions_.value(archive_),stats_.value(archive_)); search_->setText(filters_.value(archive_)); filterMode_->setCurrentIndex(filterModes_.value(archive_,0)); updateFilter();
    const auto selected=selectedNames_.value(archive_);if(!selected.isEmpty())for(int r=0;r<proxy_->rowCount();++r){const auto i=proxy_->index(r,0);if(i.data(Qt::UserRole).toString()==selected){view_->selectionModel()->setCurrentIndex(i,QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);break;}}
    view_->verticalScrollBar()->setValue(tableScroll_.value(archive_));grid_->verticalScrollBar()->setValue(gridScroll_.value(archive_));const auto tabPath=archive_;QTimer::singleShot(0,this,[this,tabPath]{if(archive_==tabPath){view_->verticalScrollBar()->setValue(tableScroll_.value(tabPath));grid_->verticalScrollBar()->setValue(gridScroll_.value(tabPath));}});
    setWindowTitle(archive_.isEmpty() ? "MMArchiveX" : QFileInfo(archive_).fileName() + " — MMArchiveX");
    setWindowFilePath(archive_); changingTab_ = false; refreshActions(); if(selection().size()==1&&previewAction_->isChecked())previewTimer_->start();
}
void MainWindow::closeTab(int index) {
    if (busy_ || index < 0) return;
    const auto path = tabs_->tabData(index).toString();
    if(path==archive_){archive_.clear();}
    { const QSignalBlocker block(tabs_); tabs_->removeTab(index); }
    listings_.remove(path); extensions_.remove(path); stats_.remove(path); filters_.remove(path); filterModes_.remove(path); archiveStamps_.remove(path); archiveTypes_.remove(path);gridScroll_.remove(path);tableScroll_.remove(path);selectedNames_.remove(path); switchTab(tabs_->currentIndex());
}
void MainWindow::cancelMediaSeek(){
    if(mediaSeekTimer_&&mediaSeekTimer_->isActive()){mediaSeekTimer_->stop();if(audioOutput_)audioOutput_->setMuted(mediaSeekMuted_);}
    mediaSeekResume_=false;
}
void MainWindow::seekMedia(qint64 position){
    if(!player_||!player_->isSeekable()||player_->duration()<=0)return;
    position=std::clamp(position,qint64(0),player_->duration());
    if(!displayedPreview_.directBink){player_->setPosition(position);return;}
    // Avoid decoder/audio churn from repeated scrubbing requests. Pause and
    // mute while a Bink seek settles, then resume only if previously playing.
    if(!mediaSeekTimer_->isActive()){
        mediaSeekResume_=player_->playbackState()==QMediaPlayer::PlayingState;
        mediaSeekMuted_=audioOutput_->isMuted();
    }
    audioOutput_->setMuted(true);player_->pause();player_->setPosition(position);mediaSeekTimer_->start();
}
void MainWindow::stopAudio() {
#ifdef MMQT_ENABLE_3D
    if(mapPreview_)mapPreview_->setScene({});
#endif
    cancelMediaSeek();
    if(smackerPlayer_)smackerPlayer_->clear();
    directPlayback_=false;loopSeekPending_=false;loopPositionClock_.invalidate();loopRequestClock_.invalidate();loopPositionAnchor_=-1;if(compatVideo_)compatVideo_->setEnabled(false);
    if(player_) { player_->stop(); player_->setLoops(QMediaPlayer::Once); player_->setSource(QUrl()); player_->setVideoOutput(nullptr); }
    if(videoWidget_) {if(videoWidget_->isFullScreen())videoWidget_->setFullScreen(false);videoWidget_->hide();}
    if(waveform_) { waveform_->hide(); waveform_->setPeaks({}); }
    audioDir_.reset();
}
void MainWindow::showAudio(const mmqt::PreviewData &data) {
    stopAudio();
    if(data.smacker&&smackerPlayer_&&smackerPlayer_->load(data.name,data.smacker,loopVideo_->isChecked(),autoVideo_->isChecked())){
        preview_->setCurrentWidget(smackerPlayer_);fullPreview_->setEnabled(true);if(compatVideo_)compatVideo_->setEnabled(true);updateMediaInfo();return;
    }
    if(data.smacker&&data.bink){
        // A device may reject the decoded PCM format. Prefer the seek-friendly
        // compatibility stream rather than falling back immediately to Bink audio.
        directPlayback_=true;const auto key=previewWanted_;
        QTimer::singleShot(0,this,[this,key]{if(key==previewWanted_)fallbackVideo();});return;
    }
#ifdef Q_OS_LINUX
    // Keep short video previews on tmpfs when available, retaining ordinary
    // file-based playback (some platform backends require a real filename).
    if(data.video && data.bytes.size()<=16*1024*1024) {
        const QStorageInfo ram("/dev/shm");
        if(QFileInfo("/dev/shm").isDir() && ram.isValid() && ram.isReady() && ram.bytesAvailable()>data.bytes.size()+8*1024*1024) {
            auto dir=std::make_unique<QTemporaryDir>("/dev/shm/mmarchivex-XXXXXX");
            if(dir->isValid()) audioDir_=std::move(dir);
        }
    }
#endif
    if(!audioDir_)audioDir_=std::make_unique<QTemporaryDir>();
    audioTitle_->setText(data.name); audioPlay_->setEnabled(false); audioStop_->setEnabled(false); audioSeek_->setRange(0,0);
    preview_->setCurrentWidget(audioPage_);
    if(data.video) { videoWidget_->show(); player_->setVideoOutput(videoWidget_); }
    if(!audioDir_->isValid()) { audioTitle_->setText("Cannot create audio preview directory."); return; }
    const auto suffix=QFileInfo(data.name).suffix().toLower();
    const auto path=audioDir_->filePath("preview."+(data.video?(data.directSmacker?QString("smk"):data.directBink?QString(data.bytes.startsWith("KB2")?"bk2":"bik"):QString("mp4")):mmqt::isWave(data.bytes)?QString("wav"):suffix));
    QFile f(path); if(!f.open(QIODevice::WriteOnly) || f.write(data.bytes)!=data.bytes.size()) { audioTitle_->setText("Cannot write audio preview."); return; } f.close();
    if(!data.video) { waveform_->setPeaks(data.peaks); waveform_->show(); }
    player_->setLoops((data.video?loopVideo_->isChecked():loopAudio_->isChecked())?QMediaPlayer::Infinite:QMediaPlayer::Once);
    directPlayback_=data.directSmacker||data.directBink;if(compatVideo_)compatVideo_->setEnabled(directPlayback_);
    if(data.video) audioTitle_->setText(data.name+(data.directSmacker?" — direct SMK":data.directBink?" — direct Bink":data.cachedVideo?" — cached MP4":" — MP4 compatibility preview"));
    player_->setSource(QUrl::fromLocalFile(path)); updateMediaInfo(); audioPlay_->setEnabled(true); audioStop_->setEnabled(true);
    // QMediaPlayer accepts play() while the source is loading; no delayed
    // callback that could accidentally restart an obsolete or stopped resource.
    if(data.video?autoVideo_->isChecked():autoAudio_->isChecked()) player_->play();
}
void MainWindow::fallbackVideo() {
    if((!directPlayback_ && !(smackerPlayer_&&smackerPlayer_->active())) || busy_ || previewInFlight_ || selection().size()!=1 || previewWanted_.isEmpty() || !previewAction_->isChecked())return;
    const auto name=selection().first(), key=mmqt::previewKey(executable_,archive_,name);
    if(key!=previewWanted_)return;
    stopAudio(); previewCache_.remove(key); displayedPreview_={};displayedResource_.clear();
    preview_->setCurrentIndex(0); previewLabel_->setText("Preparing MP4 compatibility video…");
    previewRunning_=key; runningEpoch_=previewEpoch_; previewInFlight_=true;
    previewCancel_=std::make_shared<std::atomic_bool>(false);const auto cancel=previewCancel_; const auto exe=executable_,path=archive_;
    previewWatcher_.setFuture(QtConcurrent::run([exe,path,name,cancel]{return mmqt::loadPreview(exe,path,name,cancel,false,true);}));
}
void MainWindow::clearPreview() {
    copyImage_->setEnabled(false);fullPreview_->setEnabled(false);displayedResource_.clear();
    stopAudio(); previewLabel_->resetFit();
    if (previewCancel_) previewCancel_->store(true, std::memory_order_relaxed);
    previewWanted_.clear(); displayedPreview_ = {}; imageInfo_->setText("Image: —   |   Palette: —"); previewLabel_->setScaledContents(false); previewLabel_->setMinimumSize(0,0);
    previewText_->clear(); previewLabel_->clear(); previewLabel_->setToolTip(QString()); previewLabel_->setText("Select a resource to preview."); preview_->setCurrentIndex(0);
}
void MainWindow::invalidatePreviews() { ++previewEpoch_; previewCache_.clear(); clearPreview(); }
void MainWindow::requestPreview() {
    if (busy_ || changingTab_ || !previewAction_->isChecked() || archive_.isEmpty()) return;
    const auto selected=selection(); if(selected.size()!=1)return;
    if(thumbCancel_) thumbCancel_->store(true);
    const auto name = selected.first();
    const auto key = mmqt::previewKey(executable_, archive_, name);
    previewWanted_ = key;
    if (const auto *cached = previewCache_.object(key)) { displayedPreview_ = *cached; if(displayedPreview_.video&&!displayedPreview_.directSmacker&&!displayedPreview_.directBink)displayedPreview_.cachedVideo=true; renderPreview(displayedPreview_); return; }
    imageInfo_->setText("Loading preview…");
    if (previewInFlight_) return; // Only the latest selected item will run next.
    previewRunning_ = key; runningEpoch_ = previewEpoch_; previewInFlight_ = true;
    const auto executable = executable_, archive = archive_;
    previewCancel_ = std::make_shared<std::atomic_bool>(false); const auto cancel = previewCancel_;
    previewWatcher_.setFuture(QtConcurrent::run([executable, archive, name, cancel]{ return mmqt::loadPreview(executable, archive, name, cancel); }));
}
void MainWindow::previewFinished() {
    const auto result = previewWatcher_.result(); previewInFlight_ = false; previewCancel_.reset();
    if (!result.cancelled && runningEpoch_ == previewEpoch_ && result.error.isEmpty()) previewCache_.insert(previewRunning_, new mmqt::PreviewData(result), result.costKiB());
    if (busy_ || !previewAction_->isChecked() || previewWanted_.isEmpty()) return;
    if (!result.cancelled && previewWanted_ == previewRunning_ && runningEpoch_ == previewEpoch_ && selection().size() == 1 && mmqt::previewKey(executable_, archive_, selection().first()) == previewRunning_) {
        displayedPreview_ = result; renderPreview(displayedPreview_);
    } else requestPreview();
}
void MainWindow::exportTemporary(Purpose purpose, const QStringList &names) {
    if (busy_ || archive_.isEmpty() || names.isEmpty()) return;
    if (purpose == Purpose::Drag) {
        if (!dragRoot_) dragRoot_ = std::make_unique<QTemporaryDir>(QDir::tempPath() + "/mmarchivex-drag-XXXXXX");
        if (!dragRoot_->isValid()) { QMessageBox::warning(this, "Temporary storage", "Cannot create drag directory."); return; }
        pendingDir_ = std::make_unique<QTemporaryDir>(dragRoot_->filePath("export-XXXXXX"));
    } else if (purpose == Purpose::Edit) {
        const auto root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/external-edits";
        QDir().mkpath(root); pendingDir_ = std::make_unique<QTemporaryDir>(root + "/edit-XXXXXX");
    } else if ((purpose == Purpose::Builtin || purpose == Purpose::Table)) {
        const auto root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/external-edits";
        QDir().mkpath(root); pendingDir_ = std::make_unique<QTemporaryDir>(root + "/builtin-XXXXXX");
    } else pendingDir_ = std::make_unique<QTemporaryDir>();
    if (!pendingDir_->isValid()) { pendingDir_.reset(); QMessageBox::warning(this, "Temporary storage", "Cannot create export directory."); return; }
    const QFileInfo info(archive_);
    exportModified_ = info.lastModified(); exportSize_ = info.size();
    start({Operation::Extract, archive_, names, pendingDir_->path()}, purpose);
}
void MainWindow::renderPreview(const mmqt::PreviewData &data) {
    displayedResource_=selection().size()==1?selection().first():QString();
    copyImage_->setEnabled(!data.image.isNull());fullPreview_->setEnabled(!data.image.isNull());
    previewLabel_->resetFit();
    previewLabel_->setScaledContents(false); previewLabel_->setMinimumSize(0,0);
    QString palette=data.fullColor ? "Full color" : data.palette>=0 ? (data.paletteStatus.startsWith("Palette resource") ? QString("ID %1").arg(data.palette) : QString("ID %1 (header)").arg(data.palette)) : data.image.colorCount()>0 ? "Embedded" : "—";
    if(!data.paletteStatus.isEmpty()) palette += " — "+data.paletteStatus;
    imageInfo_->setText(QString("Image: %1   |   Palette: %2").arg(data.originalSize.isValid()?QString("%1 × %2").arg(data.originalSize.width()).arg(data.originalSize.height()):QString("—"),palette));
    imageInfo_->setToolTip(palette+"\nHeader ID is a reference, not proof that the color table is present. mmarch may correct known sprite IDs.");
    if(data.fontHeight>0){imageInfo_->setText(QString("Font: %1 px high | %2 glyph slots with width | codes %3–%4").arg(data.fontHeight).arg(data.fontGlyphs).arg(data.fontFirst).arg(data.fontLast));imageInfo_->setToolTip("Glyph atlas uses representative colors (transparent/background, shadow and foreground), not the game's external font palette.");}
    if (!data.error.isEmpty()) { preview_->setCurrentIndex(0); previewLabel_->setText(data.error); previewLabel_->setToolTip(data.error); return; }
#ifdef MMQT_ENABLE_3D
    if(data.map){if(!mapPreview_){mapPreview_=new MapPreviewWidget(preview_);preview_->addWidget(mapPreview_);}mapPreview_->setScene(data.map);preview_->setCurrentWidget(mapPreview_);fullPreview_->setEnabled(true);imageInfo_->setText(data.map->summary());imageInfo_->setToolTip(data.map->diagnostics.join('\n'));return;}
#endif
    if (data.audio || data.video) { showAudio(data); return; }
    if (!data.image.isNull()) {
        const int percent = zoom_->currentText().chopped(1).toInt();
        auto target = (data.originalSize.isValid()?data.originalSize:data.image.size()) * (percent / 100.0);
        target=target.scaled(target.boundedTo(QSize(3200,3200)),Qt::KeepAspectRatio);
        previewLabel_->setPreviewImage(data.image,target,stretch_->isChecked()); previewLabel_->setToolTip(QString("%1 — %2 × %3").arg(data.name).arg(data.originalSize.width()).arg(data.originalSize.height())); preview_->setCurrentIndex(0); return;
    }
    QString text;
    if (data.text) {
        text = decodePreview(data.bytes, mmqt::previewEncoding(data.bytes, encoding_->currentText(), data.truncated));
        if (tablePreview_) {
            preview_->removeWidget(tablePreview_);
            tablePreview_->deleteLater();
            tablePreview_ = nullptr;
        }
        if (tablePreviewAction_->isChecked()) {
            std::function<bool(const QString &)> save;
            if (!data.truncated && tableEdit_->isEnabled())
                save = [this](const QString &value) { return savePreviewTable(value); };
            tablePreview_ = createSpreadsheetPreview(preview_, data.name, text, save);
            if (tablePreview_) {
                preview_->addWidget(tablePreview_);
                preview_->setCurrentWidget(tablePreview_);
                imageInfo_->setText(data.truncated ? tr("Table preview truncated at 512 KiB. Open Table to edit the full resource.")
                                                   : tr("Tab-delimited data table"));
                imageInfo_->setToolTip(QString());
                return;
            }
        }
        if (data.truncated) text += "\n\n[Preview truncated at 512 KiB]";
    }
    else {
        text = QString("%1 — %2 bytes\n\n").arg(data.name).arg(data.size);
        for (qsizetype i = 0; i < data.bytes.size(); i += 16) {
            text += QString("%1  ").arg(i, 8, 16, QChar('0')); QString ascii;
            for (qsizetype j = i; j < i + 16; ++j) {
                if (j < data.bytes.size()) { const auto c = static_cast<unsigned char>(data.bytes[j]); text += QString("%1 ").arg(int(c), 2, 16, QChar('0')); ascii += c >= 32 && c < 127 ? QChar(ushort(c)) : QChar('.'); }
                else text += "   ";
            }
            text += " |" + ascii + "|\n";
        }
        if (data.truncated) text += "\n[Hex preview limited to 16 KiB]";
    }
    const auto stateExt=QFileInfo(data.name).suffix().toLower();
    if(stateExt=="dlv"||stateExt=="ddm") {
        const auto base=QFileInfo(data.name).completeBaseName()+(stateExt=="dlv"?".blv":".odm");
        imageInfo_->setText(QString("%1 | Dynamic %2 map state | %3 bytes").arg(stateExt.toUpper(),stateExt=="dlv"?"indoor":"outdoor").arg(data.size));
        imageInfo_->setToolTip("State data, not standalone geometry. Select "+base+" for the static 3D preview.");
        text="Dynamic map state (read-only hex preview).\nStatic geometry: "+base+"\n\n"+text;
    }
    previewText_->setPlainText(text); preview_->setCurrentIndex(1);
}
void MainWindow::invalidateDrag() { dragNames_.clear(); dragPaths_.clear(); dragArchive_.clear(); }
void MainWindow::prepareDrag(bool beginGesture) {
    if (busy_) return;
    auto names = selection(); if (names.isEmpty()) return;
    std::sort(names.begin(), names.end()); const QFileInfo info(archive_);
    if (dragArchive_ == archive_ && dragNames_ == names && dragModified_ == info.lastModified() && dragSize_ == info.size() && !dragPaths_.isEmpty()) {
        if (!beginGesture) { statusBar()->showMessage("Files ready: drag selection to Dolphin.", 10000); return; }
        previewTimer_->stop();
        auto *mime = new QMimeData; QList<QUrl> urls;
        for (const auto &path : dragPaths_) urls << QUrl::fromLocalFile(path);
        mime->setUrls(urls); auto *drag = new QDrag(browser_->currentWidget()); drag->setMimeData(mime); drag->exec(Qt::CopyAction, Qt::CopyAction); return;
    }
    exportTemporary(Purpose::Drag, names);
}
void MainWindow::openExternal() {
    previewTimer_->stop();
    if (busy_ || selection().size() != 1) return;
    if (!editFile_.isEmpty()) {
        if (QMessageBox::question(this, "External editing", "Replace the active editing session? Its extracted file will remain at:\n" + editFile_, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    }
    if (QMessageBox::question(this, "Open externally", "Open the extracted resource with the system's default application? Only open trusted resources.", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    exportTemporary(Purpose::Edit, selection());
}
void MainWindow::showEditState() {
    if (editFile_.isEmpty()) { editStatus_->hide(); return; }
    const QFileInfo edited(editFile_); const QFileInfo source(editArchive_);
    const bool conflict = source.size() != editSize_ || source.lastModified() != editModified_;
    QString state = conflict ? "Archive changed: reimport blocked" : "Save changes in your editor, then use Archive → Reimport edited resource";
    if (!conflict && (edited.lastModified() != editFileModified_ || edited.size() != editFileSize_)) state = "Changes detected — use Archive → Reimport edited resource";
    if (!edited.exists()) state = "Edited file is missing";
    editStatus_->setText(QString("External edit: %1 — %2").arg(editName_, state)); editStatus_->setToolTip(editFile_); editStatus_->show();
}
void MainWindow::reimportExternal() {
    previewTimer_->stop();
    if (busy_ || editFile_.isEmpty()) return;
    const QFileInfo info(editArchive_);
    if (info.size() != editSize_ || info.lastModified() != editModified_) { QMessageBox::warning(this, "Archive changed", "The original archive changed after export. To avoid overwriting newer resources, reimport is blocked. Your edited file remains at:\n" + editFile_); return; }
    if (editArchive_ != archive_) { QMessageBox::information(this, "Select archive", "Select the original archive tab (or reopen it) before reimporting."); return; }
    const auto hash = fileHash(editFile_);
    if (hash.isEmpty()) { QMessageBox::warning(this, "Cannot read file", editFile_); return; }
    if (hash == editHash_) { QMessageBox::information(this, "No changes", "The extracted resource has not changed. Save it in the external editor first."); return; }
    if (QMessageBox::question(this, "Reimport resource", "Replace " + editName_ + " in " + QFileInfo(editArchive_).fileName() + " with the edited file?", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    pendingDir_ = std::make_unique<QTemporaryDir>();
    if (!pendingDir_->isValid()) { pendingDir_.reset(); QMessageBox::warning(this, "Temporary storage", "Cannot create edit snapshot."); return; }
    const auto snapshot = pendingDir_->filePath(QFileInfo(editFile_).fileName());
    if (!QFile::copy(editFile_, snapshot) || fileHash(snapshot) != hash) { pendingDir_.reset(); QMessageBox::warning(this, "Resource changed", "Could not snapshot the edited file. Save it again and retry."); return; }
    reimportHash_ = hash;
    Request request{Operation::Add, editArchive_, {snapshot}, {}, backup_->isChecked()};
    request.expectedSize = editSize_; request.expectedModified = editModified_; request.replacementName = editName_;
    start(request, Purpose::Reimport);
}

void MainWindow::chooseEditor() {
    previewTimer_->stop(); if (busy_) return;
    bool ok = false;
    const auto path = QInputDialog::getText(this, "External editor", "Executable name or absolute path (empty = desktop default):", QLineEdit::Normal, editorExecutable_, &ok);
    if (!ok) return;
    const auto trimmed = path.trimmed();
    const auto resolved = trimmed.isEmpty() ? QString() : QStandardPaths::findExecutable(trimmed);
    if (!trimmed.isEmpty() && resolved.isEmpty()) { QMessageBox::warning(this, "Editor not found", "Specify an executable on PATH or its absolute path, without command-line arguments."); return; }
    editorExecutable_ = resolved; QSettings().setValue("editor/executable", resolved);
}

void MainWindow::showRecent() {
    recentMenu_->clear();
    const auto recent = QSettings().value("archive/recent").toStringList();
    for (const auto &path : recent) {
        auto *action = recentMenu_->addAction(QFileInfo(path).fileName() + " — " + QFileInfo(path).absolutePath());
        action->setEnabled(QFileInfo(path).isFile());
        connect(action, &QAction::triggered, this, [this, path]{ openArchive(path); });
    }
    recentMenu_->addSeparator();
    auto *restore = recentMenu_->addAction("Restore last session");
    const auto session = QSettings().value("archive/lastSession").toStringList();
    restore->setEnabled(!session.isEmpty());
    connect(restore, &QAction::triggered, this, [this, session]{
        QStringList existing; for (const auto &path : session) if (QFileInfo(path).isFile()) existing << path;
        openArchives(existing);
    });
    recentMenu_->addAction("Clear recent list", this, [this]{ QSettings().remove("archive/recent"); QTimer::singleShot(0, this, &MainWindow::showRecent); });
}
void MainWindow::viewHex(bool stored) {
    if(busy_ || selection().size()!=1) return;
    const auto name=selection().first();
    if(!stored) { exportTemporary(Purpose::Hex,{name}); return; }
    const auto ext=QFileInfo(archive_).suffix().toLower();
    const auto index=ext=="snd"?mmqt::readSndIndex(archive_):ext=="vid"?mmqt::readVidIndex(archive_):mmqt::readLodIndex(archive_);
    for(const auto &entry:index.entries) if(entry.name.compare(name,Qt::CaseInsensitive)==0) { hexDialog(this,archive_,entry.offset,entry.size,"Stored bytes — "+name); return; }
    QMessageBox::information(this,"Stored-byte view","Native stored-byte inspection is available for recognized LOD-style, MM SND and offset-table VID archives. Use View as hex (extracted) for other formats.");
}
void MainWindow::compareArchives() {
    if (busy_ || archive_.isEmpty()) return;
    previewTimer_->stop();
    const auto second = QFileDialog::getOpenFileName(this, "Compare with another archive", QFileInfo(archive_).absolutePath(), "Game archives (*.lod *.LOD *.snd *.SND *.vid *.VID *.pac *.lwd *.LWD *.hwl *.HWL *.mm6 *.mm7 *.dod);;All files (*)");
    if (!second.isEmpty()) start({Operation::Compare, archive_, {second}});
}
void MainWindow::mergeArchives() {
    if(busy_ || archive_.isEmpty()) return;
    const auto source=QFileDialog::getOpenFileName(this,"Merge source archive",QFileInfo(archive_).absolutePath(),"Game archives (*.lod *.LOD *.snd *.SND *.vid *.VID *.pac);;All files (*)");
    if(source.isEmpty()) return;
    if(QMessageBox::question(this,"Merge archives", "Merge from:\n"+source+"\nInto:\n"+archive_+"\n\nMatching resource names will be replaced. The source stays unchanged. A backup of the target will always be made.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    start({Operation::Merge,archive_,{source},{},true});
}
void MainWindow::archiveStatistics() {
    if(archive_.isEmpty() || busy_) return;
    const auto entries=listings_.value(archive_); const auto stats=stats_.value(archive_); const auto extensions=extensions_.value(archive_);
    qint64 stored=0, expanded=0, pairedStored=0; int known=0, paired=0;
    QMap<QString,int> types;
    for(const auto &name:entries) {
        const auto v=stats.value(name.toCaseFolded(),stats.value(name));
        if(v.stored>=0) { stored+=v.stored; ++known; }
        if(v.stored>=0 && v.expanded>=0) { pairedStored+=v.stored; expanded+=v.expanded; ++paired; }
        auto type=extensions.value(name.toCaseFolded(),extensions.value(name));
        if(type.isEmpty()) type=QFileInfo(name).suffix().toUpper(); ++types[type.isEmpty()?"Unknown":type];
    }
    QString report=QString("%1\nArchive type: %8\nArchive file: %2\nResources: %3\nKnown stored sizes: %4 (%5 entries)\nComparable expanded sizes: %6 (%7 entries)\n").arg(archive_).arg(mmqt::readableSize(QFileInfo(archive_).size())).arg(entries.size()).arg(mmqt::readableSize(stored)).arg(known).arg(mmqt::readableSize(expanded)).arg(paired).arg(archiveTypes_.value(archive_));
    if(expanded>0) report+=QString("Packed ratio (comparable entries only): %1%\n").arg(100.0*pairedStored/expanded,0,'f',1);
    report+="\nResource types:\n"; for(auto it=types.cbegin();it!=types.cend();++it) report+=QString("%1: %2\n").arg(it.key()).arg(it.value());
    QDialog d(this); d.setWindowTitle("Archive statistics"); d.resize(560,420); auto *l=new QVBoxLayout(&d);
    auto *text=new QPlainTextEdit(&d); text->setReadOnly(true); text->setPlainText(report); l->addWidget(text);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&d); l->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject); d.exec();
}
void MainWindow::managePalettes() {
    if(busy_ || archive_.isEmpty()) return;
    const auto palettes=mmqt::paletteResources(archive_);
    const auto index=mmqt::readLodIndex(archive_); const auto filename=QFileInfo(archive_).fileName().toLower();
    const bool canSave=!mmqt::isSpecialArchive(archive_) && index.error.isEmpty() && index.kind.startsWith("bitmaps") && (filename=="bitmaps.lod" || filename.endsWith(".bitmaps.lod")) && QFileInfo(archive_).isWritable() && !QFileInfo(archive_).isSymLink();
    const QFileInfo original(archive_); const auto originalSize=original.size(); const auto originalModified=original.lastModified();
    class PaletteDialog : public QDialog {
    public: using QDialog::QDialog; std::function<bool()> canDiscard;
        void reject() override { if(!canDiscard || canDiscard()) QDialog::reject(); }
    };
    PaletteDialog d(this); d.setWindowTitle("Palette manager"); d.resize(820,550);
    auto *layout=new QVBoxLayout(&d); auto *split=new QSplitter(&d); layout->addWidget(split,1);
    auto *list=new QListWidget(split); auto *grid=new QTableWidget(16,16,split); split->addWidget(list); split->addWidget(grid); split->setStretchFactor(1,1);
    grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); grid->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    grid->horizontalHeader()->hide(); grid->verticalHeader()->hide(); grid->setEditTriggers(QAbstractItemView::NoEditTriggers); grid->setSelectionMode(QAbstractItemView::SingleSelection);
    for(const auto &p:palettes) list->addItem(QString("%1 — %2").arg(p.id).arg(QFileInfo(p.archive).fileName()));
    auto *info=new QLabel(&d); info->setWordWrap(true); layout->addWidget(info);
    auto *bar=new QHBoxLayout; layout->addLayout(bar);
    auto *create=new QPushButton("New",&d); auto *load=new QPushButton("Open ACT",&d); auto *save=new QPushButton("Export ACT",&d); auto *commit=new QPushButton("Import into current archive",&d); auto *close=new QPushButton("Close",&d);
    for(auto *b:{create,load,save,commit,close}) bar->addWidget(b);
    QByteArray rgb; int id=-1; bool modified=false; int currentRow=-1; QString source;
    auto repaint=[&]{
        for(int i=0;i<256;++i) { auto *item=grid->item(i/16,i%16); if(!item) { item=new QTableWidgetItem; grid->setItem(i/16,i%16,item); }
            const auto c=rgb.size()==768?QColor(uchar(rgb[i*3]),uchar(rgb[i*3+1]),uchar(rgb[i*3+2])):QColor();
            item->setBackground(c.isValid()?QBrush(c):QBrush()); item->setToolTip(c.isValid()?QString("%1: %2").arg(i).arg(c.name()):QString()); }
        info->setText(rgb.size()==768?QString("Palette ID: %1 | %2%3. Double-click a color to edit. Changes affect only this draft until exported or imported.").arg(id).arg(source).arg(modified?" (modified)":""):"Select a palette, open an ACT file, or create a new one. Open the destination bitmap archive to enable importing.");
        save->setEnabled(rgb.size()==768); commit->setEnabled(canSave && rgb.size()==768);
    };
    auto discard=[&]{return !modified || QMessageBox::question(&d,"Discard draft?","Discard unsaved palette edits?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;};
    d.canDiscard=discard;
    connect(list,&QListWidget::currentRowChanged,&d,[&](int row){ if(row<0 || row>=palettes.size()) return; if(!discard()) {QSignalBlocker blocker(list); list->setCurrentRow(currentRow); return;} currentRow=row; const auto &p=palettes[row]; rgb=p.rgb; id=p.id; source=QFileInfo(p.archive).fileName(); modified=false; repaint(); });
    connect(grid,&QTableWidget::cellDoubleClicked,&d,[&](int row,int col){if(rgb.size()!=768) return; const int i=(row*16+col)*3; auto c=QColorDialog::getColor(QColor(uchar(rgb[i]),uchar(rgb[i+1]),uchar(rgb[i+2])),&d,"Edit RGB color"); if(c.isValid()) {rgb[i]=char(c.red());rgb[i+1]=char(c.green());rgb[i+2]=char(c.blue());modified=true;repaint();}});
    connect(create,&QPushButton::clicked,&d,[&]{if(!discard()) return; bool ok=false; int n=QInputDialog::getInt(&d,"New palette","Palette ID:",1,0,32767,1,&ok); if(!ok)return; {QSignalBlocker blocker(list);list->setCurrentRow(-1);} currentRow=-1;id=n;rgb=QByteArray(768,'\0');for(int i=0;i<256;++i) for(int j=0;j<3;++j) rgb[i*3+j]=char(i);source="New grayscale palette";modified=true;repaint();});
    connect(load,&QPushButton::clicked,&d,[&]{if(!discard())return;const auto path=QFileDialog::getOpenFileName(&d,"Open ACT",{},"Adobe color table (*.act)");if(path.isEmpty())return;QFile f(path);if(!f.open(QIODevice::ReadOnly)|| (f.size()!=768 && f.size()!=772)){QMessageBox::warning(&d,"Invalid ACT","Expected a 768-byte RGB table (optional 4-byte ACT footer).");return;}bool ok=false;int n=QInputDialog::getInt(&d,"Palette ID","Palette ID:",qMax(0,id),0,32767,1,&ok);if(!ok)return;{QSignalBlocker blocker(list);list->setCurrentRow(-1);}currentRow=-1;id=n;rgb=f.read(768);source=QFileInfo(path).fileName();modified=true;repaint();});
    connect(save,&QPushButton::clicked,&d,[&]{const auto path=QFileDialog::getSaveFileName(&d,"Export palette",QString("pal%1.act").arg(id,3,10,QChar('0')),"Adobe color table (*.act)");if(path.isEmpty())return;QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)||f.write(rgb)!=768||!f.commit()){QMessageBox::warning(&d,"Export failed",f.errorString());return;}modified=false;repaint();});
    bool importing=false;
    connect(commit,&QPushButton::clicked,&d,[&]{if(!canSave || rgb.size()!=768)return;bool ok=false;int n=QInputDialog::getInt(&d,"Import palette","Palette ID in target archive:",qMax(0,id),0,32767,1,&ok);if(!ok)return; if(QMessageBox::question(&d,"Import palette",QString("Write pal%1 into %2? This can recolor every resource referencing that palette. A backup is mandatory.").arg(n,3,10,QChar('0')).arg(QFileInfo(archive_).fileName()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return; id=n;importing=true;d.accept();});
    connect(close,&QPushButton::clicked,&d,[&]{d.reject();}); repaint(); if(!palettes.isEmpty())list->setCurrentRow(0);
    if(d.exec()!=QDialog::Accepted || !importing) return;
    if(QFileInfo(archive_).size()!=originalSize || QFileInfo(archive_).lastModified()!=originalModified){QMessageBox::warning(this,"Archive changed","Refresh the archive and try again.");return;}
    pendingDir_=std::make_unique<QTemporaryDir>(); if(!pendingDir_->isValid()){pendingDir_.reset();return;}
    const auto path=pendingDir_->filePath(QString("pal%1.act").arg(id,3,10,QChar('0'))); QFile f(path);
    if(!f.open(QIODevice::WriteOnly)||f.write(rgb)!=768){QMessageBox::warning(this,"Palette import","Cannot stage ACT file.");pendingDir_.reset();return;}f.close();
    pendingDir_->setAutoRemove(false);
    Request r{Operation::Add,archive_,{path},{},true};r.expectedSize=originalSize;r.expectedModified=originalModified;start(r,Purpose::BuiltinSave);
}
void MainWindow::importWithPalette() {
    if(busy_ || archive_.isEmpty()) return;
    const auto index=mmqt::readLodIndex(archive_);
    if(!index.error.isEmpty() || !(index.kind.startsWith("sprites") || index.kind.startsWith("bitmaps"))) { QMessageBox::information(this,"Palette import","Explicit palette IDs apply to MM sprite and bitmap LODs only."); return; }
    const auto files=QFileDialog::getOpenFileNames(this,"Choose indexed BMP resources",QFileInfo(archive_).absolutePath(),"Bitmap (*.bmp *.BMP)");
    if(files.isEmpty()) return;
    QMap<int,mmqt::PaletteResource> palettes;
    for(const auto &p:mmqt::paletteResources(archive_)) palettes[p.id]=p;
    if(palettes.isEmpty()) { QMessageBox::information(this,"Palette import","No valid named palettes found in sibling bitmap LODs. Import the needed ACT palette into a bitmap LOD first."); return; }
    QDialog picker(this); picker.setWindowTitle("Choose palette for BMP import"); picker.resize(480,460);
    auto *layout=new QVBoxLayout(&picker); auto *combo=new QComboBox(&picker); layout->addWidget(combo);
    auto *swatches=new QTableWidget(16,16,&picker); swatches->horizontalHeader()->hide(); swatches->verticalHeader()->hide(); swatches->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); swatches->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch); swatches->setSelectionMode(QAbstractItemView::NoSelection); swatches->setEditTriggers(QAbstractItemView::NoEditTriggers); layout->addWidget(swatches,1);
    for(auto i=palettes.cbegin();i!=palettes.cend();++i) combo->addItem(QString("%1 — %2").arg(i.key()).arg(QFileInfo(i.value().archive).fileName()),i.key());
    auto show=[&]{const auto rgb=palettes.value(combo->currentData().toInt()).rgb; if(rgb.size()!=768)return;for(int i=0;i<256;++i){auto *item=swatches->item(i/16,i%16);if(!item){item=new QTableWidgetItem;swatches->setItem(i/16,i%16,item);}const QColor c{uchar(rgb[i*3]), uchar(rgb[i*3+1]), uchar(rgb[i*3+2])};item->setBackground(QBrush(c));item->setToolTip(QString("%1: %2").arg(i).arg(c.name()));}};
    connect(combo,&QComboBox::currentIndexChanged,&picker,[&](int){show();}); show();
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&picker);layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::accepted,&picker,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&picker,&QDialog::reject);
    if(picker.exec()!=QDialog::Accepted)return;const int id=combo->currentData().toInt();
    if(QMessageBox::question(this,"Import with palette",QString("Import %1 BMP(s) using palette %2? Matching resources may be replaced. The supplied indexed colors must match the palette; mmarch may not verify that. A backup will be made.").arg(files.size()).arg(id),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    Request request{Operation::Add,archive_,files,{},true}; request.paletteId=id; start(request);
}
void MainWindow::editBuiltin(bool table) {
    if (busy_ || selection().size() != 1) return;
    static const QSet<QString> texts{"txt", "ini", "lua", "csv", "tsv", "json", "xml", "cfg", "log", "md", "str", "tab"};
    if (!texts.contains(QFileInfo(selection().first()).suffix().toLower())) { QMessageBox::information(this, "Text editor", "Select a text resource."); return; }
    exportTemporary(table ? Purpose::Table : Purpose::Builtin, selection());
}
bool MainWindow::savePreviewTable(const QString &value) {
    if (busy_ || preview_->currentWidget() != tablePreview_ || !tableEdit_->isEnabled()
        || displayedPreview_.truncated || selection() != QStringList{displayedResource_}) return false;
    const QFileInfo archive(archive_);
    const auto size = archive.size();
    const auto modified = archive.lastModified();
    if (previewWanted_ != mmqt::previewKey(executable_, archive_, displayedResource_)) {
        QMessageBox::warning(this, tr("Archive changed"), tr("Refresh the preview before saving this cell."));
        return false;
    }
    const auto raw = displayedPreview_.bytes;
    const auto encoding = mmqt::previewEncoding(raw, encoding_->currentText());
    const bool bom = encoding == "UTF-8" && raw.startsWith("\xef\xbb\xbf");
    const auto bytes = bom ? raw.mid(3) : raw;
    const auto encode = textEncoder(encoding);
    QByteArray original, encoded;
    if (!encode(decodePreview(bytes, encoding), original) || original != bytes || !encode(value, encoded)) {
        QMessageBox::warning(this, tr("Encoding mismatch"), tr("The original text and edited cell must both be representable in %1.").arg(encoding));
        return false;
    }
    if (bom) encoded.prepend("\xef\xbb\xbf");
    auto directory = std::make_unique<QTemporaryDir>();
    if (!directory->isValid() || !mmqt::MMArchBackend::safeName(displayedResource_)) {
        QMessageBox::warning(this, tr("Cannot save"), tr("Cannot stage this resource in a temporary directory."));
        return false;
    }
    const auto path = directory->filePath(displayedResource_);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(encoded) != encoded.size() || !file.commit()) {
        QMessageBox::warning(this, tr("Cannot save"), file.errorString());
        return false;
    }
    Request request{Operation::Add, archive_, {path}, {}, backup_->isChecked()};
    request.replacementName = displayedResource_;
    request.expectedSize = size;
    request.expectedModified = modified;
    directory->setAutoRemove(false);
    pendingDir_ = std::move(directory);
    start(request, Purpose::BuiltinSave);
    return true;
}
void MainWindow::editTextFile(const QString &path, const QByteArray &raw, bool tableMode) {
    const auto encoding = mmqt::previewEncoding(raw, encoding_->currentText());
    const bool bom = encoding == "UTF-8" && raw.startsWith("\xef\xbb\xbf");
    const auto bytes = bom ? raw.mid(3) : raw;
    const auto encode = textEncoder(encoding);
    const auto originalText = decodePreview(bytes, encoding);
    QByteArray roundtrip;
    if (originalText.contains(QChar(0)) || !encode(originalText, roundtrip) || roundtrip != bytes) {
        QMessageBox::warning(this, "Encoding mismatch", "Cannot round-trip this text safely in " + encoding + ". Choose the correct preview encoding or edit externally."); return;
    }
    const bool crlf = bytes.contains("\r\n");
    auto withoutCRLF = bytes; withoutCRLF.replace("\r\n", "");
    const bool crOnly = withoutCRLF.contains('\r');
    const bool lfOnly = withoutCRLF.contains('\n');
    if (!tableMode && ((crlf && (crOnly || lfOnly)) || (crOnly && lfOnly))) { QMessageBox::warning(this, "Mixed line endings", "Use an external editor for files with mixed line endings to preserve the original format."); return; }
    auto normalized = originalText; normalized.replace("\r\n", "\n"); normalized.replace('\r', '\n');
    auto canEncode=[&](const QString &value){QByteArray test;if(encode(value,test))return true;QMessageBox::warning(QApplication::activeModalWidget()?QApplication::activeModalWidget():this,"Cannot encode","One or more characters cannot be represented by "+encoding+". Correct the text or choose another encoding before editing.");return false;};
    QString text=tableMode?originalText:normalized;
    if(tableMode) {
        if(!editSpreadsheet(this,pending_.files.first(),text,canEncode))return;
    } else {
        QDialog dialog(this); dialog.setWindowTitle("Edit " + pending_.files.first()); dialog.resize(850,600);
        auto *layout=new QVBoxLayout(&dialog);layout->addWidget(new QLabel("Encoding: "+encoding+" | Save writes back to the archive.",&dialog));
        auto *editor=new LineNumberEdit(&dialog);editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));editor->setLineWrapMode(QPlainTextEdit::NoWrap);editor->setPlainText(normalized);layout->addWidget(editor,1);
        if(editor->toPlainText()!=normalized){QMessageBox::warning(this,"Text normalization","Use an external editor to preserve these bytes.");return;}

        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{if(canEncode(editor->toPlainText()))dialog.accept();});
        if(dialog.exec()!=QDialog::Accepted)return;text=editor->toPlainText();
    }
    if(tableMode){if(text==originalText)return;}else{if(text==normalized)return;if(crlf)text.replace("\n","\r\n");else if(crOnly)text.replace('\n','\r');}
    QByteArray encoded;
    if(!encode(text,encoded)){QMessageBox::warning(this,"Cannot encode","One or more characters cannot be represented by "+encoding+". No changes written.");return;}
    if(bom)encoded.prepend("\xef\xbb\xbf");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(encoded) != encoded.size() || !file.commit()) { QMessageBox::warning(this, "Cannot save", file.errorString()); return; }
    pendingDir_->setAutoRemove(false); // Preserve edited text if the archive transaction fails.
    Request request{Operation::Add, pending_.archive, {path}, {}, backup_->isChecked()};
    request.expectedSize = exportSize_; request.expectedModified = exportModified_; request.replacementName = pending_.files.first();
    start(request, Purpose::BuiltinSave);
}

namespace {
struct Dependency {QString name; int id; QStringList sources;};
QList<Dependency> dependenciesFor(const QString &path) {
    if(path.isEmpty()) return {};
    const auto key=mmqt::previewKey(QString(),path,QString());
    static thread_local QString cachedKey; static thread_local QList<Dependency> cached;
    if(cachedKey==key) return cached;
    QList<Dependency> out; const auto index=mmqt::readLodIndex(path);
    if(!index.error.isEmpty() || !(index.kind.startsWith("sprites") || index.kind.startsWith("bitmaps"))) return out;
    const auto palettes=mmqt::availablePalettes(path); QFile file(path); if(!file.open(QIODevice::ReadOnly)) return out;
    for(const auto &e:index.entries) {
        if(e.offset<0 || e.size<0 || !file.seek(e.offset)) continue;
        const auto info=mmqt::readPictureInfo(index,file.read(qMin(qint64(96),e.size)),e.size);
        if(info.dimensions.isValid() && !info.fullColor && (index.kind.startsWith("sprites")?info.palette>=0:info.palette>0)) out.append({e.name,info.palette,palettes.value(info.palette)});
    }
    if(mmqt::previewKey(QString(),path,QString())==key) {cachedKey=key; cached=out;}
    return out;
}
}
void MainWindow::updateFilter() {
    if(thumbTimer_ && thumbTimer_->interval()!=35)thumbTimer_->setInterval(35);
    const auto text=search_->text(); const int mode=filterMode_->currentIndex();
    if(!archive_.isEmpty() && !changingTab_) {filters_[archive_]=text; filterModes_[archive_]=mode;}
    proxy_->setFilterKeyColumn(mode==2?1:0);
    search_->setReadOnly(mode==4); search_->setToolTip(QString());
    if(mode==4) {
        QSet<QString> names; for(const auto &d:dependenciesFor(archive_)) if(d.sources.isEmpty()) names.insert(d.name);
        static_cast<ResourceProxy*>(proxy_)->setMissingNames(std::move(names),true);
    } else if(mode==0) {static_cast<ResourceProxy*>(proxy_)->setMissingNames({},false); proxy_->setFilterCaseSensitivity(Qt::CaseInsensitive); proxy_->setFilterFixedString(text);}
    else {
        static_cast<ResourceProxy*>(proxy_)->setMissingNames({},false);
        QString pattern=text;
        if(mode==1) pattern=text.isEmpty()?QString():QRegularExpression::wildcardToRegularExpression(text);
        if(mode==2) {while(pattern.startsWith('*') || pattern.startsWith('.')) pattern.remove(0,1); pattern=pattern.isEmpty()?QString():"^"+QRegularExpression::escape(pattern)+"$";}
        QRegularExpression rx(pattern,QRegularExpression::CaseInsensitiveOption);
        if(!rx.isValid()) {search_->setToolTip(rx.errorString()); rx=QRegularExpression("(?!)",QRegularExpression::CaseInsensitiveOption);}
        proxy_->setFilterRegularExpression(rx);
    }
    refreshActions();
}
void MainWindow::thumbnailTick() {
    if(busy_ || changingTab_ || archive_.isEmpty() || browser_->currentIndex()!=1 || thumbCancel_ || previewInFlight_ || previewTimer_->isActive() || QApplication::activeModalWidget()) {
        if(thumbTimer_->interval()!=250)thumbTimer_->setInterval(250);
        return;
    }
    const auto area=grid_->viewport()->rect(); if(area.isEmpty()) return;
    QSet<int> rows;
    const int dx=qMax(8,grid_->gridSize().width()/2),dy=qMax(8,grid_->gridSize().height()/2);
    for(int y=2;y<area.height();y+=dy) for(int x=2;x<area.width();x+=dx) {const auto i=grid_->indexAt(QPoint(x,y)); if(i.isValid()) rows.insert(i.row());}
    auto visible=rows.values(); std::sort(visible.begin(),visible.end()); QStringList batch;
    QString batchKey;
    static const QSet<QString> images{"bmp","png","jpg","jpeg","gif","pcx","tga","ico","act","webp","smk","bik","bk2","fnt"};
    const bool fontsEnabled=QSettings().value("preview/fonts",true).toBool();
    const auto isImage=[&](const QString &ext){return images.contains(ext)&&(ext!="fnt"||fontsEnabled);};
    for(int row:visible) {
        const auto name=proxy_->index(row,0).data(Qt::UserRole).toString(); if(name.isEmpty() || model_->hasThumbnail(name)) continue;
        const auto ext=proxy_->index(row,1).data().toString().toLower();
        if(!isImage(ext)) {model_->setThumbnail(name,QIcon::fromTheme("text-x-generic")); continue;}
        if(batchKey.isEmpty())batchKey=mmqt::previewKey(executable_,archive_,QString());
        if(const auto *data=previewCache_.object(mmqt::previewEntryKey(batchKey,name))) {if(!data->image.isNull()) {model_->setThumbnail(name,QIcon(QPixmap::fromImage(data->image.scaled(160,160,Qt::KeepAspectRatio,Qt::FastTransformation)))); continue;}}
        batch<<name; if(batch.size()>=16)break;
    }
    if(batch.isEmpty()&&thumbnailPrefetch_&&!visible.isEmpty()){const int perRow=qMax(1,area.width()/qMax(1,grid_->gridSize().width()));for(int r=qMax(0,visible.first()-perRow);r<qMin(proxy_->rowCount(),visible.last()+perRow+1)&&batch.size()<16;++r){const auto n=proxy_->index(r,0).data(Qt::UserRole).toString();const auto ext=proxy_->index(r,1).data().toString().toLower();if(!n.isEmpty()&&!model_->hasThumbnail(n)&&isImage(ext))batch<<n;}}
    if(batch.isEmpty()){if(thumbTimer_->interval()!=250)thumbTimer_->setInterval(250);return;}
    if(thumbTimer_->interval()!=35)thumbTimer_->setInterval(35);
    if(batchKey.isEmpty())batchKey=mmqt::previewKey(executable_,archive_,QString());
    thumbArchive_=archive_;thumbKey_=batchKey;thumbEpoch_=previewEpoch_;
    thumbCancel_=std::make_shared<std::atomic_bool>(false); const auto cancel=thumbCancel_; const auto exe=executable_,path=archive_;
    thumbWatcher_.setFuture(QtConcurrent::run([exe,path,batch,cancel]{return mmqt::loadThumbnails(exe,path,batch,cancel);}));
}
bool MainWindow::eventFilter(QObject *object,QEvent *event) {
    if(grid_ && object==grid_->viewport() && event->type()==QEvent::Resize && thumbTimer_ && thumbTimer_->interval()!=35)thumbTimer_->setInterval(35);
    if(object==videoWidget_&&event->type()==QEvent::KeyPress&&static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape&&videoWidget_->isFullScreen()){videoWidget_->setFullScreen(false);return true;}
    if(grid_&&object==grid_->viewport()&&event->type()==QEvent::Wheel){auto *wheel=static_cast<QWheelEvent*>(event);if(wheel->modifiers().testFlag(Qt::ControlModifier)){auto *size=findChild<QComboBox*>("thumbnailSize");if(size&&wheel->angleDelta().y())size->setCurrentIndex(qBound(0,size->currentIndex()+(wheel->angleDelta().y()>0?1:-1),size->count()-1));return true;}}
    if(object==tabs_ && event->type()==QEvent::MouseButtonRelease) {
        auto *mouse=static_cast<QMouseEvent*>(event); if(mouse->button()==Qt::MiddleButton) {closeTab(tabs_->tabAt(mouse->position().toPoint())); return true;}
    }
    return QMainWindow::eventFilter(object,event);
}
void MainWindow::showTabMenu(const QPoint &point) {
    const int index=tabs_->tabAt(point); if(index<0 || busy_) return;
    const auto path=tabs_->tabData(index).toString(); QMenu menu(this);
    auto *close=menu.addAction("Close tab"); auto *others=menu.addAction("Close other tabs"); auto *right=menu.addAction("Close tabs to the right");
    menu.addSeparator(); auto *copy=menu.addAction("Copy archive path"); auto *folder=menu.addAction("Open containing directory");
    const auto *chosen=menu.exec(tabs_->mapToGlobal(point));
    if(chosen==close) closeTab(index); else if(chosen==others) {for(int i=tabs_->count()-1;i>=0;--i) if(tabs_->tabData(i).toString()!=path) closeTab(i);}
    else if(chosen==right) {for(int i=tabs_->count()-1;i>index;--i) closeTab(i);}
    else if(chosen==copy) QApplication::clipboard()->setText(path); else if(chosen==folder) QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}
void MainWindow::paletteDependencies() {
    if(busy_ || archive_.isEmpty()) return;
    const auto deps=dependenciesFor(archive_); QDialog dialog(this); dialog.setWindowTitle("Palette dependencies — "+QFileInfo(archive_).fileName()); dialog.resize(780,520);
    auto *layout=new QVBoxLayout(&dialog); auto *note=new QLabel("Header references only; mmarch may correct some sprite IDs. Unused means unreferenced in this archive, not the entire game.",&dialog); note->setWordWrap(true); layout->addWidget(note);
    auto *filter=new QLineEdit(&dialog); filter->setPlaceholderText("Filter by resource, palette ID or source archive"); layout->addWidget(filter);
    auto *missing=new QCheckBox("Missing IDs only",&dialog); layout->addWidget(missing);
    auto *table=new QTableWidget(&dialog); table->setColumnCount(3); table->setHorizontalHeaderLabels({"Resource","Palette ID","Sources"}); table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->horizontalHeader()->setStretchLastSection(true); layout->addWidget(table);
    auto rebuild=[&]{table->setSortingEnabled(false); table->setRowCount(0); for(const auto &d:deps) {const auto sources=d.sources.isEmpty()?QString("Missing"):d.sources.join(", "); const auto id=QString::number(d.id); if(missing->isChecked()&&!d.sources.isEmpty()) continue; if(!(d.name+" "+id+" "+sources).contains(filter->text(),Qt::CaseInsensitive)) continue; const int row=table->rowCount(); table->insertRow(row); table->setItem(row,0,new QTableWidgetItem(d.name)); auto *item=new QTableWidgetItem; item->setData(Qt::DisplayRole,d.id); table->setItem(row,1,item); table->setItem(row,2,new QTableWidgetItem(sources));} table->setSortingEnabled(true);};
    connect(filter,&QLineEdit::textChanged,&dialog,[&]{rebuild();}); connect(missing,&QCheckBox::toggled,&dialog,[&]{rebuild();}); rebuild();
    QSet<int> used; int missingCount=0; for(const auto &d:deps){used.insert(d.id); if(d.sources.isEmpty()) ++missingCount;} const auto palettes=mmqt::availablePalettes(archive_); int unused=0,duplicates=0; for(auto it=palettes.cbegin();it!=palettes.cend();++it){if(!used.contains(it.key())) ++unused; if(it.value().size()>1) ++duplicates;}
    layout->addWidget(new QLabel(QString("%1 references | %2 missing | %3 locally unreferenced palette IDs | %4 duplicate IDs").arg(deps.size()).arg(missingCount).arg(unused).arg(duplicates),&dialog));
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog); layout->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject); dialog.exec();
}
bool MainWindow::animationImage(const QString &name) const {
    const auto found = extensions_.constFind(archive_);
    return mmqt::isAnimationImage(archive_,name,found==extensions_.cend()?QString():found.value().value(name.toCaseFolded()));
}
void MainWindow::animationPlayer() {
    if(busy_ || archive_.isEmpty()) return;
    auto frames=selection(); if(frames.isEmpty() || !std::all_of(frames.cbegin(),frames.cend(),[this](const QString &name){return animationImage(name);})) return;
    const auto initialFrame=frames.first();
    if(frames.size()==1) {auto detected=mmqt::animationFrames(listings_.value(archive_),frames.first()); detected.erase(std::remove_if(detected.begin(),detected.end(),[this](const QString &name){return !animationImage(name);}),detected.end()); if(detected.size()<2) {QMessageBox::information(this,"No animation detected","Select multiple image resources manually, then open Sprite animation. Numbered objects are not automatically treated as animations."); return;} frames=detected;}
    else {std::sort(frames.begin(),frames.end(),[](const QString &a,const QString &b){return a.compare(b,Qt::CaseInsensitive)<0;});}
    if(frames.size()>128) {QMessageBox::warning(this,"Animation","Select at most 128 frames."); return;}
    stopAudio(); previewTimer_->stop(); if(thumbCancel_) thumbCancel_->store(true); if(previewCancel_) previewCancel_->store(true);
    QDialog dialog(this); dialog.setWindowTitle("Sprite animation"); dialog.resize(730,520); auto *layout=new QVBoxLayout(&dialog); auto *split=new QHBoxLayout; layout->addLayout(split,1);
    auto *names=new QListWidget(&dialog); names->addItems(frames); names->setDragDropMode(QAbstractItemView::InternalMove); names->setMinimumWidth(180); split->addWidget(names);
    auto *image=new FitImageLabel(&dialog); image->setAlignment(Qt::AlignCenter); image->setMinimumSize(100,100); image->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored); split->addWidget(image,1);
    auto *status=new QLabel("Drag frame names to reorder; click Load / Play to apply.",&dialog); status->setWordWrap(true); layout->addWidget(status);
    auto *row=new QHBoxLayout; auto *play=new QPushButton("Load / Play",&dialog); auto *pause=new QPushButton("Pause",&dialog); auto *prev=new QPushButton("Previous",&dialog); auto *next=new QPushButton("Next",&dialog); auto *fps=new QSpinBox(&dialog); fps->setRange(1,30); fps->setValue(12); fps->setSuffix(" FPS"); auto *loop=new QCheckBox("Loop",&dialog); loop->setChecked(true);
    auto *first=new QPushButton("First",&dialog),*last=new QPushButton("Last",&dialog),*exportFrame=new QPushButton("Export frame…",&dialog);
    for(QWidget *w:QList<QWidget*>{play,pause,first,prev,next,last,fps,loop,exportFrame}) row->addWidget(w); layout->addLayout(row);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog); layout->addWidget(buttons); connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QTimer timer; QVector<QImage> images; QStringList loaded; int current=0;QSize canvas;
    auto draw=[&]{if(images.isEmpty()) return; QImage frame(canvas,QImage::Format_ARGB32_Premultiplied);frame.fill(Qt::transparent);{QPainter p(&frame);const auto &im=images.at(current);p.drawImage((canvas.width()-im.width())/2,(canvas.height()-im.height())/2,im);}image->setPreviewImage(frame, frame.size(), true); {const QSignalBlocker blocker(names);const auto items=names->findItems(loaded.value(current),Qt::MatchExactly);if(!items.isEmpty())names->setCurrentItem(items.first());} status->setText(QString("%1 / %2 — %3").arg(current+1).arg(images.size()).arg(loaded.value(current)));};
    auto selectFrame=[&](QListWidgetItem *item){if(!item||images.isEmpty())return;const int i=loaded.indexOf(item->text());if(i>=0){timer.stop();current=i;draw();}};
    connect(names,&QListWidget::currentItemChanged,&dialog,[&](QListWidgetItem *item,QListWidgetItem *){selectFrame(item);});
    connect(names,&QListWidget::itemClicked,&dialog,selectFrame);
    connect(&timer,&QTimer::timeout,&dialog,[&]{if(images.isEmpty()) return; if(current+1>=images.size()&&!loop->isChecked()){timer.stop(); return;} current=(current+1)%images.size(); draw();});
    connect(fps,&QSpinBox::valueChanged,&dialog,[&](int v){timer.setInterval(1000/v);}); connect(pause,&QPushButton::clicked,&dialog,[&]{if(timer.isActive()) timer.stop(); else if(!images.isEmpty()) timer.start(1000/fps->value());});
    connect(prev,&QPushButton::clicked,&dialog,[&]{timer.stop(); if(!images.isEmpty()){current=(current+images.size()-1)%images.size(); draw();}}); connect(next,&QPushButton::clicked,&dialog,[&]{timer.stop(); if(!images.isEmpty()){current=(current+1)%images.size();draw();}});
    connect(first,&QPushButton::clicked,&dialog,[&]{timer.stop();if(!images.isEmpty()){current=0;draw();}});connect(last,&QPushButton::clicked,&dialog,[&]{timer.stop();if(!images.isEmpty()){current=images.size()-1;draw();}});
    auto shortcut=[&](int key,QPushButton *button){auto *s=new QShortcut(QKeySequence(key),&dialog);connect(s,&QShortcut::activated,button,&QPushButton::click);};shortcut(Qt::Key_Left,prev);shortcut(Qt::Key_Right,next);shortcut(Qt::Key_Home,first);shortcut(Qt::Key_End,last);
    connect(exportFrame,&QPushButton::clicked,&dialog,[&]{if(images.isEmpty())return;timer.stop();auto path=QFileDialog::getSaveFileName(&dialog,"Export current frame",loaded.value(current)+".png","PNG (*.png);;BMP (*.bmp)");if(!path.isEmpty()&&!images.at(current).save(path))QMessageBox::warning(&dialog,"Export failed","Could not save frame.");});
    struct Batch {QVector<QImage> images; QString error;}; QFutureWatcher<Batch> worker; std::shared_ptr<std::atomic_bool> cancel;
    connect(&worker,&QFutureWatcher<Batch>::finished,&dialog,[&]{const auto b=worker.result(); play->setEnabled(true); names->setEnabled(true); if(!b.error.isEmpty()){status->setText(b.error); return;} images=b.images; canvas=QSize(1,1);for(const auto &im:images)canvas=canvas.expandedTo(im.size()); current=qMax(0,int(loaded.indexOf(initialFrame))); draw(); timer.start(1000/fps->value());});
    auto load=[&]{if(worker.isRunning()) return; timer.stop(); images.clear(); loaded.clear(); for(int i=0;i<names->count();++i) loaded<<names->item(i)->text(); play->setEnabled(false); names->setEnabled(false); status->setText("Loading frames through existing preview backend…"); cancel=std::make_shared<std::atomic_bool>(false); const auto c=cancel; const auto path=archive_,exe=executable_; const auto sequence=loaded;
        worker.setFuture(QtConcurrent::run([path,exe,sequence,c]{Batch out; qint64 memory=0; const auto stamp=mmqt::previewKey(exe,path,QString()); for(const auto &name:sequence){if(c->load()){out.error="Cancelled";break;} auto data=mmqt::loadPreview(exe,path,name,c); if(data.image.isNull()){out.error=name+": "+(data.error.isEmpty()?QString("Not an image"):data.error);break;} memory+=data.image.sizeInBytes(); if(memory>64*1024*1024){out.error="Animation exceeds 64 MiB decoded frame limit.";break;} out.images<<data.image;} if(mmqt::previewKey(exe,path,QString())!=stamp) out.error="Archive or palettes changed while loading."; return out;}));};
    connect(play,&QPushButton::clicked,&dialog,load); QTimer::singleShot(0,&dialog,load); dialog.exec(); timer.stop(); if(cancel) cancel->store(true); worker.waitForFinished(); if(!busy_) requestPreview();
}

void MainWindow::updateMediaInfo(){
    if(!player_||!imageInfo_)return;
    if(smackerPlayer_&&smackerPlayer_->active()){imageInfo_->setText(smackerPlayer_->info());imageInfo_->setToolTip(displayedPreview_.bink?"Buffered Bink video and PCM playback; original archive bytes unchanged.":"Original Smacker picture timing and native PCM output.");return;}
    if(displayedPreview_.audio){const auto a=displayedPreview_.originalAudio;const auto codec=a.codec.isEmpty()?player_->metaData().stringValue(QMediaMetaData::AudioCodec):a.codec;
        imageInfo_->setText(QString("Audio: %1 | %2 Hz | %3 bit | %4 ch | %5 s").arg(codec.isEmpty()?QString("—"):codec,a.sampleRate>0?QString::number(a.sampleRate):QString("—"),a.bits>0?QString::number(a.bits):QString("—"),a.channels>0?QString::number(a.channels):QString("—"),player_->duration()>0?QString::number(player_->duration()/1000.0,'f',2):QString("—")));imageInfo_->setToolTip("Original audio format before preview conversion; bit depth is the stored format field, when available.");return;}
    if(!displayedPreview_.video)return;
    const auto meta=player_->metaData();const auto resolution=displayedPreview_.bink&&displayedPreview_.originalSize.isValid()?displayedPreview_.originalSize:meta.value(QMediaMetaData::Resolution).toSize();const double fps=displayedPreview_.bink&&displayedPreview_.originalFps>0?displayedPreview_.originalFps:meta.value(QMediaMetaData::VideoFrameRate).toDouble();
    QString codec=meta.stringValue(QMediaMetaData::VideoCodec);if(displayedPreview_.bink)codec=displayedPreview_.directBink?"Bink":"Bink (MP4 preview)";else if(displayedPreview_.directSmacker)codec="Smacker";else if(codec.isEmpty())codec="H.264 (preview)";
    imageInfo_->setText(QString("Video: %1 | %2 FPS | %3 s | %4").arg(resolution.isValid()?QString("%1 × %2").arg(resolution.width()).arg(resolution.height()):QString("—"),fps>0?QString::number(fps,'f',2):QString("—"),displayedPreview_.videoDurationMs>0?QString::number(displayedPreview_.videoDurationMs/1000.0,'f',2):player_->duration()>0?QString::number(player_->duration()/1000.0,'f',2):QString("—"),codec));
    imageInfo_->setToolTip("Resolution, frame rate and codec of the current playback stream. Compatibility MP4 may differ from the original.");
}
void MainWindow::resourceProperties(){
    if(busy_||selection().size()!=1)return;const auto name=selection().first();const auto ext=QFileInfo(archive_).suffix().toLower();const auto index=ext=="snd"?mmqt::readSndIndex(archive_):ext=="vid"?mmqt::readVidIndex(archive_):mmqt::readLodIndex(archive_);const auto stats=stats_.value(archive_).value(name.toCaseFolded());
    QDialog d(this);d.setWindowTitle("Resource properties — "+name);d.resize(640,470);auto *l=new QVBoxLayout(&d);auto *text=new QPlainTextEdit(&d);text->setReadOnly(true);l->addWidget(text,1);QStringList lines;auto add=[&](const QString &k,const QString &v){lines<<k+": "+v;};auto bytes=[](qint64 n){return n<0?QString("Unknown"):mmqt::readableSize(n)+QString(" (%1 bytes)").arg(n);};
    add("Name",name);add("Archive",archive_);add("Archive type",archiveTypes_.value(archive_));add("Archive file size",bytes(QFileInfo(archive_).size()));add("Resource type",extensions_.value(archive_).value(name.toCaseFolded(),QFileInfo(name).suffix().toUpper()));add("Stored size",bytes(stats.stored));add("Expanded size",bytes(stats.expanded));if(stats.stored>=0&&stats.expanded>0)add("Packed ratio",QString::number(100.0*stats.stored/stats.expanded,'f',2)+"%");
    for(const auto &e:index.entries)if(e.name.compare(name,Qt::CaseInsensitive)==0){add("Archive offset",QString("0x%1 (%2)").arg(e.offset,0,16).arg(e.offset));const auto info=mmqt::readPictureInfo(index,mmqt::readLodBytes(archive_,e,0,96),e.size);if(info.dimensions.isValid())add("Dimensions",QString("%1 × %2").arg(info.dimensions.width()).arg(info.dimensions.height()));if(info.palette>=0){add("Palette header ID",QString::number(info.palette));const auto sources=mmqt::availablePalettes(archive_).value(info.palette);add("External palette sources",sources.isEmpty()?QString("None found"):sources.join("; "));}if(info.fullColor)add("Color format","Full color");break;}
    mmqt::WaveInfo originalAudio;
    if(ext=="snd")for(const auto &e:index.entries)if(e.name.compare(name,Qt::CaseInsensitive)==0|| (name.endsWith(".wav",Qt::CaseInsensitive)&&e.name.compare(name.chopped(4),Qt::CaseInsensitive)==0)){QString error;originalAudio=mmqt::waveInfo(mmqt::readSndWave(archive_,e,error));break;}
    const bool currentPreview=displayedResource_==name;
    if(!originalAudio.valid()&&currentPreview)originalAudio=displayedPreview_.originalAudio;
    if(originalAudio.valid()){add("Original audio codec",originalAudio.codec);add("Sample rate",QString::number(originalAudio.sampleRate)+" Hz");add("Channels",QString::number(originalAudio.channels));add("Stored bits per sample",originalAudio.bits>0?QString::number(originalAudio.bits):QString("Unknown / not applicable"));}
#ifdef MMQT_ENABLE_3D
    if(currentPreview&&displayedPreview_.map){const auto&m=*displayedPreview_.map;add("Map",m.summary());add("Model vertices",QString::number(m.vertices));add("Facets",QString::number(m.facets));add("Models",QString::number(m.models));add("Camera start",QString("%1, %2, %3").arg(m.start.x()).arg(m.start.y()).arg(m.start.z()));for(const auto &msg:m.diagnostics)add("Map diagnostic",msg);}
#endif
    if(currentPreview){if(displayedPreview_.fontHeight>0){add("Font glyph height",QString::number(displayedPreview_.fontHeight)+" px");add("Font glyph slots with width",QString::number(displayedPreview_.fontGlyphs));add("Font character range",QString("%1–%2").arg(displayedPreview_.fontFirst).arg(displayedPreview_.fontLast));}if(!displayedPreview_.paletteStatus.isEmpty())add("Preview palette status",displayedPreview_.paletteStatus);if(!displayedPreview_.error.isEmpty())add("Preview diagnostic",displayedPreview_.error);if(displayedPreview_.video||displayedPreview_.audio){const auto md=player_->metaData();add("Playback duration",QString::number((smackerPlayer_&&smackerPlayer_->active()?smackerPlayer_->durationMs():player_->duration())/1000.0,'f',3)+" s");if(displayedPreview_.video)add("Video",imageInfo_->text());const auto codec=md.stringValue(QMediaMetaData::AudioCodec);if(!codec.isEmpty())add("Playback audio codec",codec);}}
    text->setPlainText(lines.join('\n'));auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&d);l->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);d.exec();
}
void MainWindow::repairDirectoryOrder() {
    if (busy_ || archive_.isEmpty()) return;
    if (editArchive_ == archive_ && !editFile_.isEmpty() && fileHash(editFile_) != editHash_) {
        QMessageBox::warning(this, "Unimported edits", "Reimport your edited resource before repairing the directory.");
        return;
    }
    if (QMessageBox::question(this, "Repair Directory Order",
            "Check the LOD directory and sort its entries for game lookup?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    start({Operation::RepairDirectoryOrder, archive_, {}, {}, backup_->isChecked()});
}

void MainWindow::optimizeArchive(){
    if(busy_||archive_.isEmpty())return;
    const bool backup=QSettings().value("archive/backupOptimize",true).toBool();
    if(backup&&QMessageBox::question(this,"Optimize archive","Compact unused archive space? Stored resource bytes (including text) must remain identical. A backup is created before any change.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    start({Operation::Optimize,archive_,{},{},backup});
}
void MainWindow::copyResources(bool cut){
    if(busy_||selection().isEmpty()||archive_.isEmpty())return;
    const QFileInfo info(archive_);clipboardArchive_=archive_;clipboardNames_=selection();clipboardSize_=info.size();clipboardModified_=info.lastModified();clipboardCut_=cut;
    statusBar()->showMessage(QString("%1 %2 resource(s). Switch to another archive tab and paste.").arg(cut?"Cut":"Copied").arg(clipboardNames_.size()),10000);refreshActions();
}
void MainWindow::pasteResources(){
    if(busy_||clipboardNames_.isEmpty()||clipboardArchive_==archive_)return;
    const auto source=QFileInfo(clipboardArchive_);if(source.size()!=clipboardSize_||source.lastModified()!=clipboardModified_){QMessageBox::warning(this,"Paste resources","Source archive changed. Copy or cut the selection again.");return;}
    QStringList collisions;for(const auto &n:clipboardNames_)if(listings_.value(archive_).contains(n,Qt::CaseInsensitive))collisions<<n;
    const bool backup=QSettings().value("archive/backupTransfer",true).toBool();
    const auto sourceType=mmqt::archiveTypeName(clipboardArchive_),targetType=mmqt::archiveTypeName(archive_);const bool different=sourceType!=targetType;
    const bool toHwl = targetType == "HWL hardware textures (D3DT)" && clipboardArchive_.endsWith(".lwd", Qt::CaseInsensitive);
    const bool fromHwl = sourceType == "HWL hardware textures (D3DT)" && archive_.endsWith(".lwd", Qt::CaseInsensitive);
    QString message=QString("%1 %2 resource(s) from %3 into %4?").arg(clipboardCut_?"Move":"Copy").arg(clipboardNames_.size()).arg(source.fileName(),QFileInfo(archive_).fileName());
    if (toHwl) message += "\nConvert to HWL with 5 bits per color channel and 1-bit transparency. Frames use zero placement offsets unless replacing a frame with the same base dimensions.";
    else if (fromHwl) message += "\nConvert to 24-bit LWD with color-key transparency. Sprite placement offsets cannot be stored in LWD.";
    else message += "\nStored resource bytes are preserved.";
    if(!collisions.isEmpty())message+=QString("\n%1 existing resource(s) will be replaced:\n%2").arg(collisions.size()).arg(collisions.mid(0,12).join("\n"));
    message+=backup?"\nBackups will be created.":"\nBackups are disabled for transfers.";
    if(different && !toHwl && !fromHwl)message+="\nDifferent archive types:\nSource: "+sourceType+"\nDestination: "+targetType+"\nIncompatible raw layouts will still be rejected.";
    if((backup||different)&&QMessageBox::question(this,"Paste resources",message,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    Request r{Operation::Transfer,archive_,clipboardNames_,{},backup};r.sourceArchive=clipboardArchive_;r.sourceSize=clipboardSize_;r.sourceModified=clipboardModified_;r.cut=clipboardCut_;start(r);
}
void MainWindow::replaceResource(){
    if(busy_||selection().size()!=1)return;const auto name=selection().first();if(!mmqt::MMArchBackend::safeName(name)){QMessageBox::warning(this,"Replace resource","Unsupported resource name.");return;}
    const auto ext=extensions_.value(archive_).value(name.toCaseFolded(),QFileInfo(name).suffix().toUpper()).toLower();const auto input=QFileDialog::getOpenFileName(this,"Replace "+name,QFileInfo(archive_).absolutePath(),"All files (*)");if(input.isEmpty())return;
    const QFileInfo original(archive_),selected(input);if(!selected.isFile()||selected.canonicalFilePath()==original.canonicalFilePath())return;
    // Preserve extensionless archive names via the import format's extension.
    QString target=name;if(QFileInfo(name).suffix().isEmpty()&&!ext.isEmpty()&&ext!="—")target+='.'+ext;
    const auto expectedSuffix=QFileInfo(target).suffix();if(!expectedSuffix.isEmpty()&&expectedSuffix.compare(selected.suffix(),Qt::CaseInsensitive)!=0){QMessageBox::warning(this,"Replace resource","Choose a replacement with the same exported format ("+expectedSuffix+").");return;}
    int palette=-1;const auto idx=mmqt::readLodIndex(archive_);if(ext=="bmp"&&(idx.kind.startsWith("sprites")||idx.kind.startsWith("bitmaps")))for(const auto &e:idx.entries)if(e.name.compare(name,Qt::CaseInsensitive)==0){const auto info=mmqt::readPictureInfo(idx,mmqt::readLodBytes(archive_,e,0,96),e.size);if(info.palette>=0&&mmqt::availablePalettes(archive_).contains(info.palette)){const auto answer=QMessageBox::question(this,"Replace image",QString("Preserve palette ID %1?").arg(info.palette),QMessageBox::Yes|QMessageBox::No|QMessageBox::Cancel);if(answer==QMessageBox::Cancel)return;if(answer==QMessageBox::Yes)palette=info.palette;}break;}
    if(QMessageBox::question(this,"Replace resource","Replace "+name+" using:\n"+input+"\nThe archive resource name will be preserved.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    pendingDir_=std::make_unique<QTemporaryDir>();if(!pendingDir_->isValid()||!QFile::copy(input,pendingDir_->filePath(target))){pendingDir_.reset();QMessageBox::warning(this,"Replace resource","Cannot stage replacement.");return;}
    Request request{Operation::Add,archive_,{pendingDir_->filePath(target)},{},backup_->isChecked()};request.expectedSize=original.size();request.expectedModified=original.lastModified();request.replacementName=name;request.paletteId=palette;start(request,Purpose::Replace);
}

void MainWindow::restoreBackup(){
    if(busy_||archive_.isEmpty())return;const auto directory=QSettings().value("archive/backupDirectory").toString();const auto backups=mmqt::MMArchBackend::backupFiles(archive_,directory);if(backups.isEmpty()){QMessageBox::information(this,"Backups","No backups were found in the configured backup location.");return;}
    QStringList choices;for(const auto &p:backups){const QFileInfo f(p);choices<<f.fileName()+" | "+f.lastModified().toString(Qt::ISODate)+" | "+mmqt::readableSize(f.size());}bool ok=false;const auto chosen=QInputDialog::getItem(this,"Restore backup","Select a backup (newest first):",choices,0,false,&ok);if(!ok)return;const auto path=backups.value(choices.indexOf(chosen));if(path.isEmpty())return;
    if(QMessageBox::question(this,"Restore archive","Restore this backup? A safety backup of the current archive will be made first.\n"+path,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    Request request{Operation::Restore,archive_,{path},{},true};const QFileInfo original(archive_);request.expectedSize=original.size();request.expectedModified=original.lastModified();start(request);
}
