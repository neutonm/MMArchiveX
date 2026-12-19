#include "FileAssociations.h"
#include <QCoreApplication>
#include <QStandardPaths>
#include <QSettings>
#include <QDir>
#include <QSaveFile>
#include <QProcess>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QStringList>
#include <QFileInfo>
#include <QFile>
namespace {
const QStringList extensions{"lod","snd","vid","pac","lwd","hwl","mm6","mm7","dod"};
QString mime(const QString &ext){return "application/x-might-magic-"+ext;}
#ifndef Q_OS_WIN
bool writeFile(const QString &path,const QByteArray &bytes){QSaveFile f(path);return f.open(QIODevice::WriteOnly)&&f.write(bytes)==bytes.size()&&f.commit();}
bool run(const QString &program,const QStringList &args){auto exe=QStandardPaths::findExecutable(program);if(exe.isEmpty())return false;QProcess p;p.start(exe,args);if(!p.waitForStarted(1000))return false;if(!p.waitForFinished(5000)){p.kill();p.waitForFinished(1000);return false;}return p.exitStatus()==QProcess::NormalExit&&p.exitCode()==0;}
#endif
}
void registerFileAssociations(QWidget *parent){
#ifdef Q_OS_WIN
    if(QMessageBox::question(parent,"File associations","Register MMArchiveX as an available handler for game archives and saved games? Your current default applications will not be changed.")!=QMessageBox::Yes)return;
    const QString executable=QDir::toNativeSeparators(QCoreApplication::applicationFilePath());QSettings reg("HKEY_CURRENT_USER\\Software\\Classes",QSettings::NativeFormat);
    QSettings caps("HKEY_CURRENT_USER\\Software\\MMArchiveX\\Capabilities",QSettings::NativeFormat);
    caps.setValue("ApplicationName","MMArchiveX");caps.setValue("ApplicationDescription","Might and Magic archive manager");
    for(const auto &ext:extensions){const QString id="MMArchiveX."+ext;reg.setValue(id+"/Default","Might and Magic "+ext.toUpper()+" resource archive");reg.setValue(id+"/DefaultIcon/Default","\""+executable+"\",0");reg.setValue(id+"/shell/open/command/Default","\""+executable+"\" \"%1\"");reg.setValue("."+ext+"/OpenWithProgids/"+id,QString());caps.setValue("FileAssociations/."+ext,id);}
    QSettings registered("HKEY_CURRENT_USER\\Software\\RegisteredApplications",QSettings::NativeFormat);registered.setValue("MMArchiveX","Software\\MMArchiveX\\Capabilities");reg.sync();caps.sync();registered.sync();if(reg.status()!=QSettings::NoError||caps.status()!=QSettings::NoError||registered.status()!=QSettings::NoError){QMessageBox::warning(parent,"File associations","Could not complete registration.");return;}
    QMessageBox::information(parent,"File associations","Registered for this Windows account. Use Open with → Choose another app, or Windows Settings → Default apps to make MMArchiveX the default.");QDesktopServices::openUrl(QUrl("ms-settings:defaultapps"));
#elif defined(Q_OS_LINUX)
    const auto reply=QMessageBox::question(parent,"File associations","Register MMArchiveX and make it the default application for LOD, SND, VID, PAC, LWD, HWL, MM6, MM7 and DOD files? Choose No to register without changing defaults.",QMessageBox::Yes|QMessageBox::No|QMessageBox::Cancel,QMessageBox::No);if(reply==QMessageBox::Cancel)return;
    const auto root=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);QDir d(root);if(root.isEmpty()||!d.mkpath("mime/packages")||!d.mkpath("applications")||!d.mkpath("icons/hicolor/scalable/apps")){QMessageBox::warning(parent,"File associations","Cannot create user MIME/application directories.");return;}
    QString xml="<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<mime-info xmlns=\"http://www.freedesktop.org/standards/shared-mime-info\">\n";QString types;for(const auto &ext:extensions){xml+="  <mime-type type=\""+mime(ext)+"\"><comment>Might and Magic "+ext.toUpper()+" archive</comment><glob pattern=\"*."+ext+"\"/></mime-type>\n";types+=mime(ext)+";";}xml+="</mime-info>\n";
    // AppImage mount paths disappear when the process exits.
    auto path=QCoreApplication::applicationFilePath();
    const auto appDir=qEnvironmentVariable("APPDIR");
    const auto image=qEnvironmentVariable("APPIMAGE");
    if (!appDir.isEmpty() && path.startsWith(appDir + '/') && QFileInfo(image).isExecutable())
        path=image;
    path.replace("\\","\\\\\\\\");path.replace("\"","\\\\\"");path.replace("$","\\\\$");path.replace("`","\\\\`");path.replace("%","%%");
    const auto desktop=QString("[Desktop Entry]\nType=Application\nName=MMArchiveX\nComment=Browse Might and Magic archives\nExec=\"%1\" %F\nIcon=mmarchivex\nTerminal=false\nCategories=Utility;Archiving;\nMimeType=%2\n").arg(path,types);
    if(!writeFile(d.filePath("mime/packages/mmarchivex-mime.xml"),xml.toUtf8())||!writeFile(d.filePath("applications/mmarchivex.desktop"),desktop.toUtf8())||!run("update-mime-database",{d.filePath("mime")})){QMessageBox::warning(parent,"File associations","Could not finish MIME registration. Check update-mime-database and user directory permissions.");return;}
    QFile icon(":/icons/mmarchivex.svg");
    if(icon.open(QIODevice::ReadOnly)) writeFile(d.filePath("icons/hicolor/scalable/apps/mmarchivex.svg"),icon.readAll());
    run("update-desktop-database",{d.filePath("applications")});QStringList failures;if(reply==QMessageBox::Yes)for(const auto &ext:extensions)if(!run("xdg-mime",{"default","mmarchivex.desktop",mime(ext)}))failures<<ext;
    QMessageBox::information(parent,"File associations",failures.isEmpty()?QString("Registered for this account. Your file manager may need to refresh. If you move the executable, register it again."):QString("Registration completed, but default selection failed for: ")+failures.join(", "));
#else
    QMessageBox::information(parent,"File associations","Automatic registration is available for Linux and Windows.");
#endif
}
