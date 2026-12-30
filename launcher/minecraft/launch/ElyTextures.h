#pragma once
#include <QObject>
#include <QUrl>
#include <QProcessEnvironment>
#include <functional>

// Obtain public profile textures only. No account secrets are needed.
class ElyTextures final : public QObject {
public:
    explicit ElyTextures(QObject* parent);
    void fetch(QString uuid, std::function<void()> done);
    void apply(QProcessEnvironment& env) const;
    bool pending() const { return bool(m_done); }
    static bool trusted(QUrl url);

private:
    void get(QUrl url, int limit, std::function<void(QByteArray)> callback);
    void finish();
    class QNetworkAccessManager* m_manager;
    QString m_base, m_path, m_model;
    std::function<void()> m_done;
};
