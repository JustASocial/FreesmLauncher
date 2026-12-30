#include "ElySession.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>

namespace {
void respond(QTcpSocket* socket, int code, const QByteArray& body = {})
{
    socket->write("HTTP/1.1 " + QByteArray::number(code) + (code < 300 ? " OK" : " Error") +
                  "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                  QByteArray::number(body.size()) + "\r\n\r\n" + body);
    socket->disconnectFromHost();
}
}

ElySession::ElySession(QString uuid, QString token, QObject* parent)
    : QTcpServer(parent), m_uuid(uuid), m_token(token), m_ticket(QUuid::createUuid().toString(QUuid::Id128))
{
    setProxy(QNetworkProxy::NoProxy);
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (auto* socket = nextPendingConnection()) {
            socket->setReadBufferSize(8192);
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QTimer::singleShot(15000, socket, &QTcpSocket::abort);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { handle(socket); });
        }
    });
}

QString ElySession::discoveryUrl() const
{
    return QString("http://127.0.0.1:%1/discovery").arg(serverPort());
}

void ElySession::handle(QTcpSocket* socket)
{
    if (socket->property("answered").toBool())
        return;
    auto data = socket->peek(8192);
    if (data.size() >= 8192)
        return respond(socket, 413);
    auto end = data.indexOf("\r\n\r\n");
    if (end < 0)
        return;
    auto lines = data.left(end).split('\n');
    auto request = lines.takeFirst().trimmed();
    if (request == "GET /discovery HTTP/1.1") {
        socket->setProperty("answered", true);
        return respond(socket, 200, QString(R"({"discovery":{"session":{"endpoints":{"join":{"uri":"http://127.0.0.1:%1/join"},"getProfileById":{"uri":"https://authserver.ely.by/session/profile/{profileId}"}}},"profiles":{"endpoints":{"getByName":{"uri":"https://authserver.ely.by/api/users/profiles/minecraft/{name}"},"getTexture":{"validUris":["https://ely.by/storage/","http://ely.by/storage/","https://textures.ely.by/","http://textures.ely.by/","https://skinsystem.ely.by/","http://skinsystem.ely.by/","https://textures.minecraft.net/texture/","http://textures.minecraft.net/texture/"]}}}}})")
                                    .arg(serverPort()).toUtf8());
    }
    if (request != "POST /join HTTP/1.1")
        return respond(socket, 404);
    int size = 0;
    for (auto line : lines) {
        line = line.trimmed().toLower();
        if (line.startsWith("content-length:"))
            size = line.mid(15).trimmed().toInt();
        if (line.startsWith("origin:") || line.startsWith("transfer-encoding:"))
            return respond(socket, 403);
    }
    if (size <= 0 || size > 4096)
        return respond(socket, 400);
    if (data.size() < end + 4 + size)
        return;
    socket->setProperty("answered", true);
    auto body = QJsonDocument::fromJson(data.mid(end + 4, size)).object();
    const auto hash = body.value("serverId").toString();
    static const QRegularExpression validHash("^-?[a-fA-F0-9]{1,40}$");
    if (body.value("accessToken").toString() != m_ticket || body.value("selectedProfile").toString() != m_uuid ||
        !validHash.match(hash).hasMatch())
        return respond(socket, 403);

    QNetworkRequest join(QUrl("https://authserver.ely.by/session/join"));
    join.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    join.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    join.setTransferTimeout(12000);
    QJsonObject payload{{"accessToken", m_token}, {"selectedProfile", m_uuid}, {"serverId", hash}};
    auto* reply = m_network.post(join, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, socket, [reply, socket] {
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        respond(socket, status == 204 || status == 200 ? 204 : (status == 403 || status == 401 ? 403 : 502));
    });
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}
