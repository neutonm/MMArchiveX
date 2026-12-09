#include "ui/MainWindow.h"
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
    const QPixmap artwork(QStringLiteral(":/icons/mmarchivex.png"));
    QIcon icon;
    for (int size : {16, 24, 32, 48, 64, 128, 256})
        icon.addPixmap(artwork.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    app.setWindowIcon(icon);
    MainWindow window; window.show();
    if (app.arguments().size() > 1) window.openArchives(app.arguments().mid(1));
    return app.exec();
}
