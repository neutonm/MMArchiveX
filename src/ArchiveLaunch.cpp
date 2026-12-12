#include "ArchiveLaunch.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

namespace {
constexpr int maxMessage = 4 * 1024 * 1024;
constexpr int timeout = 5000;

void receive(QLocalSocket *peer, ArchiveLaunch *receiver) {
    peer->setReadBufferSize(maxMessage + 1);
    QObject::connect(peer, &QLocalSocket::disconnected, peer, &QObject::deleteLater);
    QTimer::singleShot(timeout, peer, [peer] { peer->abort(); });
    const auto read = [peer, receiver] {
        if (peer->bytesAvailable() > maxMessage) { peer->abort(); return; }
        if (!peer->canReadLine()) return;
        const auto message = QJsonDocument::fromJson(peer->readLine());
        QStringList paths;
        for (const auto &item : message.array()) {
            if (!item.isString() || !QDir::isAbsolutePath(item.toString())) { peer->abort(); return; }
            paths.append(item.toString());
        }
        if (paths.isEmpty()) { peer->abort(); return; }
        emit receiver->filesReceived(paths);
        peer->write("1");
        peer->disconnectFromServer();
    };
    QObject::connect(peer, &QLocalSocket::readyRead, peer, read);
    read();
}
}

bool ArchiveLaunch::route(const QStringList &paths, bool reuse) {
    // Keep independent desktop sessions and user profiles in separate registries.
    auto session = qgetenv("WAYLAND_DISPLAY");
    if (session.isEmpty()) session = qgetenv("DISPLAY");
    if (session.isEmpty()) session = qgetenv("SESSIONNAME");
    const auto id = QCryptographicHash::hash(session, QCryptographicHash::Sha256).toHex().left(16);
    const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (root.isEmpty()) return false;
    const QDir dir(root + "/instances/" + QString::fromLatin1(id));
    if (!dir.mkpath(".")) return false;

    // Serialize discovery and registration so simultaneous first launches see one another.
    QLockFile startup(dir.filePath("startup.lock"));
    if (!startup.tryLock(timeout)) return false;
    const auto message = QJsonDocument(QJsonArray::fromStringList(paths)).toJson(QJsonDocument::Compact) + '\n';
    for (const auto &file : dir.entryInfoList({"MMArchiveX-*.instance"}, QDir::Files, QDir::Name)) {
        const auto name = file.completeBaseName();
        QLockFile owner(file.absoluteFilePath());
        owner.setStaleLockTime(0);
        if (owner.tryLock()) { // Previous owner exited without removing its registration.
            QLocalServer::removeServer(name);
            continue;
        }
        if (!reuse || paths.isEmpty() || message.size() > maxMessage) continue;
        QLocalSocket socket;
        socket.connectToServer(name);
        if (!socket.waitForConnected(timeout)) continue;
        if (socket.write(message) == message.size() &&
            (socket.bytesToWrite() == 0 || socket.waitForBytesWritten(timeout)) &&
            (socket.bytesAvailable() || socket.waitForReadyRead(timeout)) && socket.read(1) == "1")
            return true;
    }
    // Every window can accept a future launch, including windows opened with reuse disabled.
    const auto name = "MMArchiveX-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    registration_ = std::make_unique<QLockFile>(dir.filePath(name + ".instance"));
    if (!registration_->tryLock()) return false;
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&server_, &QLocalServer::newConnection, this, [this] {
        while (auto *peer = server_.nextPendingConnection()) receive(peer, this);
    });
    if (!server_.listen(name)) registration_.reset();
    return false;
}
