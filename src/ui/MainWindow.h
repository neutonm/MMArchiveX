#pragma once
#include <QMainWindow>
#include <QFutureWatcher>
#include <QDateTime>
#include <QHash>
#include <QCache>
#include <QElapsedTimer>
#include "core/Preview.h"
#include <QByteArray>
#include <memory>
#include "core/ArchiveBackend.h"
class QAction;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class FitImageLabel;
class QMediaPlayer;
class SmackerPlayer;
#ifdef MMQT_ENABLE_3D
class MapPreviewWidget;
#endif
class QVideoWidget;
class QAudioOutput;
class QSlider;
class WaveformWidget;
class QPushButton;
class QLineEdit;
class QSortFilterProxyModel;
class QProgressBar;
class QTabBar;
class QPlainTextEdit;
class QStackedWidget;
class QTemporaryDir;
class QTimer;
class QComboBox;
class QToolButton;
class QMenu;
class ArchiveModel;
class ArchiveView;
class ArchiveGrid;
class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void openArchive(const QString &path);
    void openArchives(const QStringList &paths);
    ~MainWindow() override;
protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *object,QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
private:
    void buildUi();
    void populateResourceMenu(QMenu &menu);
    enum class Purpose { Normal, Drag, Edit, Reimport, Builtin, Table, BuiltinSave, Hex, Replace };
    void chooseBackend();
    void createArchive();
    void duplicateArchive();
    void seekMedia(qint64 position);
    void cancelMediaSeek();
    void switchTab(int index);
    void closeTab(int index);
    void showArchive(const QString &path, const QStringList &entries, const QHash<QString,QString> &extensions, const QHash<QString,mmqt::ResourceStats> &stats);
    void stopAudio();
    void fallbackVideo();
    void showAudio(const mmqt::PreviewData &data);
    void requestPreview();
    void clearPreview();
    void renderPreview(const mmqt::PreviewData &data);
    void previewFinished();
    void invalidatePreviews();
    void handleDrop(const QStringList &files);
    void nextArchive();
    void editBuiltin(bool table = false);
    void replaceResource();
    void resourceProperties();
    void updateMediaInfo();
    void restoreBackup();
    void showRecent();
    void compareArchives();
    void mergeArchives();
    void optimizeArchive();
    void repairDirectoryOrder();
    void copyResources(bool cut);
    void pasteResources();
    void importWithPalette();
    void managePalettes();
    void archiveStatistics();
    void animationPlayer();
    bool animationImage(const QString &name) const;
    void paletteDependencies();
    void updateFilter();
    void thumbnailTick();
    void showTabMenu(const QPoint &point);
    void viewHex(bool stored);
    void editTextFile(const QString &path, const QByteArray &raw, bool table = false);
    void prepareDrag(bool beginGesture);
    void openExternal();
    void chooseEditor();
    void reimportExternal();
    void exportTemporary(Purpose purpose, const QStringList &names);
    void showEditState();
    void invalidateDrag();
    void chooseArchive();
    void addFiles(const QStringList &files);
    void chooseFiles();
    void extractFiles(bool all);
    void removeFiles();
    void renameFile();
    void batchRename();
    void start(const mmqt::Request &request, Purpose purpose = Purpose::Normal);
    void finished();
    void refreshActions();
    QStringList selection() const;
    QString executable_, archive_, version_;
    mmqt::Request pending_;
    QFutureWatcher<mmqt::Result> watcher_;
    std::shared_ptr<std::atomic_bool> operationCancel_;
    QElapsedTimer operationClock_;
    QPushButton *cancelOperation_ = nullptr;
    QFutureWatcher<mmqt::PreviewData> previewWatcher_;
    QCache<QString, mmqt::PreviewData> previewCache_{64 * 1024};
    QString previewWanted_, previewRunning_;
    quint64 previewEpoch_ = 0, runningEpoch_ = 0;
    bool previewInFlight_ = false;
    std::shared_ptr<std::atomic_bool> previewCancel_;
    QStringList openQueue_;
    QMenu *recentMenu_ = nullptr;
    QAction *fullPreview_ = nullptr;
    QAction *repairOrder_ = nullptr;
    QAction *optimize_ = nullptr, *copyResources_ = nullptr, *cutResources_ = nullptr, *pasteResources_ = nullptr;
    QString clipboardArchive_;
    QStringList clipboardNames_;
    qint64 clipboardSize_ = -1;
    QDateTime clipboardModified_;
    bool clipboardCut_ = false;
    QAction *tableEdit_ = nullptr, *replace_ = nullptr, *properties_ = nullptr, *copyImage_ = nullptr, *loopAudio_ = nullptr;
    QAction *builtin_ = nullptr, *compare_ = nullptr, *hex_ = nullptr, *rawHex_ = nullptr;
    QAction *autoAudio_ = nullptr, *autoVideo_ = nullptr, *loopVideo_ = nullptr, *merge_ = nullptr, *paletteImport_ = nullptr, *paletteManager_ = nullptr, *statistics_ = nullptr, *batchRename_ = nullptr;
    QComboBox *zoom_ = nullptr;
    QToolButton *stretch_ = nullptr;
    QLabel *imageInfo_ = nullptr;
    mmqt::PreviewData displayedPreview_;
    ArchiveModel *model_ = nullptr;
    ArchiveView *view_ = nullptr;
    ArchiveGrid *grid_ = nullptr;
    QStackedWidget *browser_ = nullptr;
    QComboBox *filterMode_ = nullptr;
    QAction *animation_ = nullptr, *dependencies_ = nullptr;
    QTimer *thumbTimer_ = nullptr;
    QFutureWatcher<QList<mmqt::PreviewData>> thumbWatcher_;
    std::shared_ptr<std::atomic_bool> thumbCancel_;
    QString thumbKey_, thumbArchive_, thumbnailStamp_;
    quint64 thumbEpoch_ = 0;
    QHash<QString,int> filterModes_;
    QHash<QString,int> gridScroll_, tableScroll_;
    QHash<QString,QString> selectedNames_;
    bool thumbnailPrefetch_ = true;
    QHash<QString,QString> archiveStamps_, archiveTypes_;
    QTimer *reloadTimer_ = nullptr;
    QSortFilterProxyModel *proxy_ = nullptr;
    QLineEdit *search_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *archivePathStatus_ = nullptr;
    QLabel *backendStatus_ = nullptr;
    QProgressBar *progress_ = nullptr;
    QAction *open_ = nullptr, *refresh_ = nullptr, *add_ = nullptr, *extract_ = nullptr,
            *extractAll_ = nullptr, *remove_ = nullptr, *rename_ = nullptr, *backup_ = nullptr, *configure_ = nullptr;
    QTabBar *tabs_ = nullptr;
    QHash<QString, QStringList> listings_;
    QHash<QString, QHash<QString,QString>> extensions_;
    QHash<QString, QHash<QString,mmqt::ResourceStats>> stats_;
    QHash<QString, QString> filters_;
    QStackedWidget *preview_ = nullptr;
    FitImageLabel *previewLabel_ = nullptr;
    QMediaPlayer *player_ = nullptr;
    SmackerPlayer *smackerPlayer_ = nullptr;
#ifdef MMQT_ENABLE_3D
    MapPreviewWidget *mapPreview_ = nullptr;
#endif
    QVideoWidget *videoWidget_ = nullptr;
    QAudioOutput *audioOutput_ = nullptr;
    QWidget *audioPage_ = nullptr;
    QLabel *audioTitle_ = nullptr, *audioTime_ = nullptr;
    QPushButton *audioPlay_ = nullptr, *audioStop_ = nullptr;
    QSlider *audioSeek_ = nullptr;
    WaveformWidget *waveform_ = nullptr;
    std::unique_ptr<QTemporaryDir> audioDir_;
    QAction *tablePreviewAction_ = nullptr;
    QWidget *tablePreview_ = nullptr;
    bool savePreviewTable(const QString &value);
    QPlainTextEdit *previewText_ = nullptr;
    QComboBox *encoding_ = nullptr;
    QTimer *previewTimer_ = nullptr;
    QTimer *editTimer_ = nullptr;
    QLabel *editStatus_ = nullptr;
    QAction *duplicate_ = nullptr, *restoreBackups_ = nullptr, *preferences_ = nullptr;
    QTimer *operationTimer_ = nullptr;
    QTimer *mediaSeekTimer_ = nullptr;
    bool mediaSeekResume_ = false, mediaSeekMuted_ = false;
    QAction *new_ = nullptr, *closeTab_ = nullptr, *previewAction_ = nullptr,
            *external_ = nullptr, *reimport_ = nullptr, *prepare_ = nullptr, *editor_ = nullptr;
    Purpose purpose_ = Purpose::Normal;
    std::unique_ptr<QTemporaryDir> pendingDir_;
    std::unique_ptr<QTemporaryDir> dragRoot_;
    QStringList dragNames_, dragPaths_;
    QString dragArchive_;
    QDateTime exportModified_;
    qint64 exportSize_ = -1;
    QDateTime dragModified_;
    qint64 dragSize_ = -1;
    QString editArchive_, editFile_, editName_;
    QDateTime editModified_, editFileModified_;
    qint64 editFileSize_ = -1;
    QString editorExecutable_;
    qint64 editSize_ = -1;
    QByteArray editHash_;
    QByteArray reimportHash_;
    bool directPlayback_ = false, loopSeekPending_ = false;
    QElapsedTimer loopPositionClock_, loopRequestClock_;
    qint64 loopPositionAnchor_ = -1;
    QString displayedResource_;
    QAction *compatVideo_ = nullptr;
    int lastThumbScroll_=0;
    bool changingTab_ = false;
    bool busy_ = false;
};
