#pragma once

#include "TurbineData.h"
#include <QObject>
#include <QUrl>
class QTimer;
class QNetworkAccessManager;
class QNetworkReply;

// 所有数据源在 GUI 线程异步通知订阅者；stop 后不能继续交付数据。
class TurbineSource : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual void start() = 0;
    virtual void stop() = 0;
signals:
    void snapshotReady(const QVector<TurbineReading> &readings);
    void sourceError(const QString &message);
};

class SimulatedTurbineSource final : public TurbineSource {
    Q_OBJECT
public:
    explicit SimulatedTurbineSource(QObject *parent = nullptr);
    void start() override;
    void stop() override;
private:
    void publish();
    QTimer *timer;
    double elapsed = 0;
};

class HttpTurbineSource final : public TurbineSource {
    Q_OBJECT
public:
    explicit HttpTurbineSource(const QUrl &baseUrl, QObject *parent = nullptr);
    void start() override;
    void stop() override;
private:
    void poll();
    QUrl endpoint;
    QNetworkAccessManager *network;
    QNetworkReply *inFlight = nullptr;
    QTimer *timer;
    bool running = false;
};
