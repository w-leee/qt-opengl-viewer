#include "EnvironmentSource.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <cmath>

QString EnvironmentReading::description() const {
    if (state == EnvironmentState::Legacy)
        return QStringLiteral("旧版接口 · 来源、采样时间和串口状态未知");

    QString origin = QStringLiteral("来源未知");
    if (source == "simulated") origin = QStringLiteral("模拟串口");
    if (source == "esp32") origin = QStringLiteral("ESP32");
    QString message;
    switch (state) {
    case EnvironmentState::Ok: message = QStringLiteral("串口已连接"); break;
    case EnvironmentState::Waiting: message = QStringLiteral("串口已连接，等待首条有效数据"); break;
    case EnvironmentState::Disconnected: message = QStringLiteral("串口未连接"); break;
    case EnvironmentState::Stale: message = QStringLiteral("串口已连接，采样已过期（至少 15 秒）"); break;
    case EnvironmentState::Legacy: break;
    }
    const QString time = sampledAt.isValid()
        ? QStringLiteral("最后采样 %1").arg(sampledAt.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"))
        : QStringLiteral("暂无有效采样");
    return origin + "  ·  " + message + "  ·  " + time;
}

static bool parseLegacy(const QByteArray &body, EnvironmentReading &reading) {
    static const QRegularExpression pattern(QStringLiteral(R"(^\s*([+-]?(?:\d+(?:\.\d*)?|\.\d+))\s*,\s*([+-]?(?:\d+(?:\.\d*)?|\.\d+))\s*$)"));
    if (body.size() > 128) return false;
    const auto match = pattern.match(QString::fromLatin1(body));
    if (!match.hasMatch()) return false;
    bool okT = false, okH = false;
    const double t = match.captured(1).toDouble(&okT), h = match.captured(2).toDouble(&okH);
    if (!okT || !okH || !std::isfinite(t) || !std::isfinite(h) || h < 0 || h > 100) return false;
    reading = {};
    reading.state = EnvironmentState::Legacy;
    reading.temperatureC = t;
    reading.humidityPercent = h;
    return true;
}

bool parseEnvironmentReading(const QByteArray &body, EnvironmentReading &reading) {
    if (body.size() > 4096) return false;
    if (!body.trimmed().startsWith('{')) return parseLegacy(body, reading);

    const auto doc = QJsonDocument::fromJson(body);
    if (!doc.isObject()) return false;
    const auto obj = doc.object();
    const auto state = obj.value("state").toString();
    const auto connected = obj.value("serialConnected");
    EnvironmentReading result;
    if (state == "ok") result.state = EnvironmentState::Ok;
    else if (state == "waiting") result.state = EnvironmentState::Waiting;
    else if (state == "stale") result.state = EnvironmentState::Stale;
    else if (state == "disconnected") result.state = EnvironmentState::Disconnected;
    else return false;
    if (!connected.isBool() || connected.toBool() != (state != "disconnected")) return false;

    result.source = obj.value("source").toString();
    if (result.source != "simulated" && result.source != "esp32" && result.source != "unknown")
        return false;
    const auto timestamp = obj.value("sampledAt");
    if (!timestamp.isNull()) {
        const auto iso = timestamp.toString();
        result.sampledAt = QDateTime::fromString(iso, Qt::ISODateWithMs);
        if (!iso.endsWith('Z') || !result.sampledAt.isValid()) return false;
    }
    if ((state == "ok" || state == "stale") && !result.sampledAt.isValid()) return false;

    const auto temperature = obj.value("temperatureC");
    const auto humidity = obj.value("humidityPercent");
    if (state == "ok") {
        if (!temperature.isDouble() || !humidity.isDouble() ||
            !std::isfinite(temperature.toDouble()) || !std::isfinite(humidity.toDouble()) ||
            humidity.toDouble() < 0 || humidity.toDouble() > 100) return false;
        result.temperatureC = temperature.toDouble();
        result.humidityPercent = humidity.toDouble();
    } else if (!temperature.isNull() || !humidity.isNull()) {
        return false;
    }
    reading = result;
    return true;
}

EnvironmentSource::EnvironmentSource(const QUrl &url, QObject *parent)
    : QObject(parent), endpoint(url), network(new QNetworkAccessManager(this)), timer(new QTimer(this)) {
    timer->setInterval(3000);
    connect(timer, &QTimer::timeout, this, &EnvironmentSource::poll);
}
void EnvironmentSource::start() { if (!running) { running = true; timer->start(); poll(); } }
void EnvironmentSource::stop() {
    running = false; timer->stop();
    if (reply) { auto *old = reply; reply = nullptr; old->disconnect(this); old->abort(); old->deleteLater(); }
}
void EnvironmentSource::poll() {
    if (!running || reply) return;
    QNetworkRequest request(endpoint); request.setTransferTimeout(5000);
    request.setRawHeader("Accept", "application/json, text/plain");
    reply = network->get(request); auto *current = reply;
    connect(current, &QNetworkReply::finished, this, [this, current] {
        if (reply == current) reply = nullptr;
        if (!running) { current->deleteLater(); return; }
        const int status = current->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (current->error() != QNetworkReply::NoError || status != 200) {
            const QString detail = status ? QString("HTTP %1").arg(status) : current->errorString();
            emit errorOccurred(QStringLiteral("请求失败（%1）").arg(detail));
        } else {
            EnvironmentReading reading;
            if (parseEnvironmentReading(current->readAll(), reading)) emit readingReceived(reading);
            else emit errorOccurred(QStringLiteral("网关返回格式无效"));
        }
        current->deleteLater();
    });
}
