#include "ElyTextures.h"
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>
#include <utility>

ElyTextures::ElyTextures(QObject* parent) : QObject(parent), m_manager(new QNetworkAccessManager(this)) {}

bool ElyTextures::trusted(QUrl url)
{
    if (!url.isValid() || url.scheme() != "https" || url.port(443) != 443 || !url.userInfo().isEmpty())
        return false;
    const auto host = url.host();
    return (host == "ely.by" && url.path().startsWith("/storage/skins/")) ||
           host == "textures.ely.by" || host == "skinsystem.ely.by" ||
           (host == "textures.minecraft.net" && url.path().startsWith("/texture/"));
}

void ElyTextures::get(QUrl url, int limit, std::function<void(QByteArray)> callback)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(4000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    auto* reply = m_manager->get(req);
    reply->setReadBufferSize(limit + 1);
    connect(reply, &QNetworkReply::readyRead, reply, [reply, limit] {
        if (reply->bytesAvailable() > limit)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, limit, callback = std::move(callback)] {
        reply->deleteLater();
        if (!m_done)
            return;
        if (reply->error() != QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200 ||
            reply->bytesAvailable() > limit)
            return finish();
        callback(reply->readAll());
    });
}

void ElyTextures::fetch(QString uuid, std::function<void()> done)
{
    m_done = std::move(done);
    static const QRegularExpression valid("^[a-f0-9]{32}\\z");
    if (!valid.match(uuid).hasMatch())
        return finish();
    m_base = QDir::current().absoluteFilePath("cache/ely-skins/" + uuid);
    QDir().mkpath(QFileInfo(m_base).absolutePath());
    for (auto model : {QStringLiteral("classic"), QStringLiteral("slim")}) {
        const auto candidate = m_base + "-" + model + ".png";
        if (QFileInfo(candidate).isFile()) {
            m_path = candidate;
            m_model = model;
        }
    }
    QTimer::singleShot(6500, this, [this] { finish(); });
    get(QUrl("https://authserver.ely.by/session/profile/" + uuid), 262144, [this, uuid](QByteArray data) {
        const auto profile = QJsonDocument::fromJson(data).object();
        if (profile["id"].toString().remove('-').toLower() != uuid)
            return finish();
        for (auto prop : profile["properties"].toArray()) {
            const auto obj = prop.toObject();
            if (obj["name"].toString() != "textures")
                continue;
            const auto body = QJsonDocument::fromJson(QByteArray::fromBase64(obj["value"].toString().toLatin1())).object();
            const auto skin = body["textures"].toObject()["SKIN"].toObject();
            if (skin.isEmpty()) {
                if (body["textures"].isObject()) {
                    if (!m_path.isEmpty()) QFile::remove(m_path);
                    m_path.clear();
                }
                return finish();
            }
            QUrl url(skin["url"].toString(), QUrl::StrictMode);
            if (url.scheme() == "http")
                url.setScheme("https");
            if (!trusted(url))
                return finish();
            const QString model = skin["metadata"].toObject()["model"].toString() == "slim" ? "slim" : "classic";
            get(url, 1024 * 1024, [this, model](QByteArray png) {
                if (png.size() < 24 || !png.startsWith(QByteArray::fromHex("89504e470d0a1a0a")) ||
                    png.mid(16, 4) != QByteArray::fromHex("00000040") ||
                    (png.mid(20, 4) != QByteArray::fromHex("00000040") && png.mid(20, 4) != QByteArray::fromHex("00000020")))
                    return finish();
                const auto img = QImage::fromData(png, "PNG");
                if (img.width() != 64 || (img.height() != 32 && img.height() != 64))
                    return finish();
                const auto path = m_base + "-" + model + ".png";
                QSaveFile file(path);
                if (file.open(QIODevice::WriteOnly) && file.write(png) == png.size() && file.commit()) {
                    if (!m_path.isEmpty() && m_path != path)
                        QFile::remove(m_path);
                    m_path = path;
                    m_model = model;
                    qInfo() << "Ely.by skin ready" << model << img.size();
                }
                finish();
            });
            return;
        }
        finish();
    });
}

void ElyTextures::finish()
{
    if (!m_done)
        return;
    auto cb = std::exchange(m_done, std::function<void()>{});
    cb();
}

void ElyTextures::apply(QProcessEnvironment& env) const
{
    if (m_path.isEmpty())
        return;
    env.insert("HORIZON_OFFLINE_SKIN", m_path);
    env.insert("HORIZON_OFFLINE_SKIN_MODEL", m_model);
}
