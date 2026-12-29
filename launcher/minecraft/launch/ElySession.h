#pragma once
#include <QTcpServer>
#include <QNetworkAccessManager>

// One loopback discovery service per game. Only the opaque ticket goes to Horizon.
class ElySession final : public QTcpServer {
public:
    ElySession(QString uuid, QString token, QObject* parent);
    QString discoveryUrl() const;
    QString ticket() const { return m_ticket; }

private:
    void handle(QTcpSocket* socket);
    QNetworkAccessManager m_network;
    const QString m_uuid, m_token, m_ticket;
};
