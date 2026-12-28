#pragma once
#include <QObject>
#include <QDateTime>
#include <QUrl>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

enum class EnvironmentState { Ok, Waiting, Stale, Disconnected, Legacy };

struct EnvironmentReading {
    EnvironmentState state = EnvironmentState::Disconnected;
    QString source = QStringLiteral("unknown");
    QDateTime sampledAt;
    std::optional<double> temperatureC;
    std::optional<double> humidityPercent;

    QString description() const;
};

bool parseEnvironmentReading(const QByteArray &body, EnvironmentReading &reading);

class EnvironmentSource : public QObject {
    Q_OBJECT
public:
    explicit EnvironmentSource(const QUrl &url, QObject *parent = nullptr);
    void start();
    void stop();
signals:
    void readingReceived(const EnvironmentReading &reading);
    void errorOccurred(const QString &message);
private:
    void poll();
    QUrl endpoint;
    QNetworkAccessManager *network;
    QNetworkReply *reply = nullptr;
    QTimer *timer;
    bool running = false;
};
