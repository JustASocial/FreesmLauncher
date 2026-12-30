#pragma once
#include <QWidget>
#include <QJsonObject>
#include <QTemporaryDir>
#include <functional>
class MinecraftInstance;
class HorizonImport : public QWidget {
public:
    HorizonImport(MinecraftInstance* instance, QString kind, bool curse);
    std::function<void(QString)> findPort;
    bool busy() const { return working; }
    static bool setEnabled(const QString&, const QString&, bool);
private:
    void get(const QUrl&, std::function<void(QByteArray)> callback, bool download = false);
    void search();
    void versions();
    void install();
    void convert(QString path);
    void translator(QString jar);
    void finishPort(const QString& dest, const QJsonObject& report);
    void done(const QString& message);
    void start();
    MinecraftInstance* instance;
    QString game, kind;
    bool curse, working = false;
    class QNetworkAccessManager* net;
    class QLineEdit* query;
    class QListWidget* projects;
    class QLabel* status;
    class QComboBox* files;
    class QProgressBar* progress;
    class QPushButton *download, *find, *local, *translate;
    std::unique_ptr<QTemporaryDir> temp;
};
