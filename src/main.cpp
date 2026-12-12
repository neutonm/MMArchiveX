#include "ui/MainWindow.h"
#include "ArchiveLaunch.h"
#include <QFileInfo>
#include <QApplication>
#include <QIcon>
#include <QPixmap>
#include <QSettings>
#ifdef MMQT_ENABLE_3D
#include <QSurfaceFormat>
#include <QByteArray>
#endif
int main(int argc, char *argv[]) {
#ifdef MMQT_ENABLE_3D
    // Match Qt's window/compositor API by default. Do not request a core
    // profile before the actual driver capabilities are known.
    auto format=QSurfaceFormat::defaultFormat();
    format.setVersion(2,0);format.setProfile(QSurfaceFormat::NoProfile);
    const auto api=qgetenv("MMQT_GL_API").toLower();
    if(api=="gles")format.setRenderableType(QSurfaceFormat::OpenGLES);
    else if(api=="desktop")format.setRenderableType(QSurfaceFormat::OpenGL);
    QSurfaceFormat::setDefaultFormat(format);
#endif
    QApplication app(argc, argv);
    app.setApplicationName("MMArchiveX"); app.setOrganizationName("MMArchiveX"); app.setApplicationVersion(MMARCHIVEX_VERSION);
    QSettings settings;
    if (!settings.value("migration/legacySettings", false).toBool()) {
        const QSettings legacy("MMArchiveQt", "MMArchiveQt");
        for (const auto &key : legacy.allKeys())
            if (!settings.contains(key)) settings.setValue(key, legacy.value(key));
        settings.setValue("migration/legacySettings", true);
    }
#ifdef Q_OS_LINUX
    app.setDesktopFileName(QStringLiteral("mmarchivex"));
#endif
    QStringList paths;
    for (const auto &arg : app.arguments().mid(1)) paths.append(QFileInfo(arg).absoluteFilePath());
    ArchiveLaunch launch;
    // A platform plugin can process socket events while constructing the first window.
    const auto startupFiles = QObject::connect(&launch, &ArchiveLaunch::filesReceived,
                                                &app, [&paths](const QStringList &files) { paths += files; });
    if (launch.route(paths, settings.value(ArchiveLaunch::reuseSetting, true).toBool())) return 0;

    const QPixmap artwork(QStringLiteral(":/icons/mmarchivex.png"));
    QIcon icon;
    for (int size : {16, 24, 32, 48, 64, 128, 256})
        icon.addPixmap(artwork.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    app.setWindowIcon(icon);
    MainWindow window; window.show();
    QObject::disconnect(startupFiles);
    QObject::connect(&launch, &ArchiveLaunch::filesReceived, &window, [&window](const QStringList &files) {
        window.openArchives(files);
        window.setWindowState(window.windowState() & ~Qt::WindowMinimized);
        window.raise();
        window.activateWindow();
    });
    if (!paths.isEmpty()) window.openArchives(paths);
    return app.exec();
}
