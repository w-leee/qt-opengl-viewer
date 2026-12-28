#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

enum class TurbineState { Running, Stopped, Fault, Unknown };

struct TurbineReading {
    QString id;
    QString name;
    TurbineState state = TurbineState::Unknown;
    QDateTime timestamp;
    double powerMw = 0;
    double windSpeedMs = 0;
    double rotorSpeedRpm = 0;
    double temperatureC = 0;
    double ratedPowerMw = 0;
};

struct PowerSample { QDateTime timestamp; double powerMw; };

QString stateText(TurbineState state);
// 严格校验服务器返回，失败时不使用任何部分数据。
bool parseTurbineSnapshot(const QByteArray &json, QVector<TurbineReading> &readings, QString &error);
