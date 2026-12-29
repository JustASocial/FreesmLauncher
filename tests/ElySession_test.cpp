#include "minecraft/launch/ElySession.h"
#include <QCoreApplication>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QNetworkProxy>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    ElySession bridge("0123456789abcdef0123456789abcdef", "never-send-this", &app);
    if (!bridge.listen(QHostAddress::LocalHost))
        return 1;
    QNetworkAccessManager client;
    client.setProxy(QNetworkProxy::NoProxy);
    QTimer::singleShot(8000, &app, [&app] { app.exit(2); });
    auto* discovery = client.get(QNetworkRequest(QUrl(bridge.discoveryUrl())));
    QObject::connect(discovery, &QNetworkReply::finished, &app, [&] {
        auto body = discovery->readAll();
        auto url = QJsonDocument::fromJson(body).object()["discovery"].toObject()["session"].toObject()
                       ["endpoints"].toObject()["join"].toObject()["uri"].toString();
        if (body.contains("never-send-this") || body.contains(bridge.ticket().toUtf8())
            || url != QString("http://127.0.0.1:%1/join").arg(bridge.serverPort()))
            return app.exit(3);
        QNetworkRequest request{QUrl(url)};
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        auto* rejected = client.post(request, R"({"accessToken":"wrong","selectedProfile":"0123456789abcdef0123456789abcdef","serverId":"deadbeef"})");
        QObject::connect(rejected, &QNetworkReply::finished, &app, [rejected, &app] {
            app.exit(rejected->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 403 ? 0 : 4);
        });
    });
    return app.exec();
}
