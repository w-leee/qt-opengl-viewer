#include "TurbineSource.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <cmath>

SimulatedTurbineSource::SimulatedTurbineSource(QObject *parent) : TurbineSource(parent), timer(new QTimer(this)) {
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, this, [this] { elapsed += 1; publish(); });
}
void SimulatedTurbineSource::start() { if (!timer->isActive()) { publish(); timer->start(); } }
void SimulatedTurbineSource::stop() { timer->stop(); }
void SimulatedTurbineSource::publish() {
    QVector<TurbineReading> readings;
    for (int i=0;i<3;++i) {
        double offset=i*1.3;
        readings.append({QString("WT-0%1").arg(i+1), QStringLiteral("风力发电机组 %1").arg(i+1), TurbineState::Running,
            QDateTime::currentDateTimeUtc(), 2.75+.22*std::sin(elapsed*.21+offset),
            8.4+.8*std::sin(elapsed*.16+offset), 12.2+.6*std::sin(elapsed*.19+offset),
            36.0+1.4*std::sin(elapsed*.08+offset), 3.5});
    }
    emit snapshotReady(readings);
}

HttpTurbineSource::HttpTurbineSource(const QUrl &baseUrl, QObject *parent)
    : TurbineSource(parent), endpoint(baseUrl), network(new QNetworkAccessManager(this)), timer(new QTimer(this)) {
    QString path=endpoint.path();
    while(path.endsWith('/')) path.chop(1);
    endpoint.setPath(path + "/api/v1/turbines");
    endpoint.setQuery(QString()); endpoint.setFragment(QString());
    timer->setInterval(3000);
    connect(timer, &QTimer::timeout, this, &HttpTurbineSource::poll);
}
void HttpTurbineSource::start() { if (!running) { running=true; timer->start(); poll(); } }
void HttpTurbineSource::stop() { running=false; timer->stop(); if(inFlight) { auto *reply=inFlight; inFlight=nullptr; reply->disconnect(this); reply->abort(); reply->deleteLater(); } }
void HttpTurbineSource::poll() {
    if (!running || inFlight) return;
    QNetworkRequest request(endpoint);
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(5000);
    inFlight=network->get(request);
    auto *reply=inFlight;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (inFlight==reply) inFlight=nullptr;
        if (!running) { reply->deleteLater(); return; }
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if(reply->error()!=QNetworkReply::NoError || status!=200) {
            emit sourceError(QStringLiteral("后端请求失败 (%1): %2").arg(status).arg(reply->errorString()));
        } else {
            QVector<TurbineReading> readings; QString error;
            if(parseTurbineSnapshot(reply->readAll(),readings,error)) emit snapshotReady(readings);
            else emit sourceError(error);
        }
        reply->deleteLater();
    });
}
