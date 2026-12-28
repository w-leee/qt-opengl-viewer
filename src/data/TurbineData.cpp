#include "TurbineData.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>
#include <cmath>

QString stateText(TurbineState state) {
    switch (state) {
    case TurbineState::Running: return QStringLiteral("运行中");
    case TurbineState::Stopped: return QStringLiteral("已停机");
    case TurbineState::Fault: return QStringLiteral("故障");
    default: return QStringLiteral("未知");
    }
}

bool parseTurbineSnapshot(const QByteArray &json, QVector<TurbineReading> &readings, QString &error) {
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject() || !doc.object().value("turbines").isArray()) {
        error = QStringLiteral("数据格式错误：需要 turbines 数组"); return false;
    }
    QVector<TurbineReading> result;
    QSet<QString> ids;
    const auto array = doc.object().value("turbines").toArray();
    for (const auto &value : array) {
        if (!value.isObject()) { error = QStringLiteral("设备记录不是对象"); return false; }
        auto o = value.toObject();
        TurbineReading r;
        r.id=o.value("id").toString().trimmed(); r.name=o.value("name").toString().trimmed();
        const auto timestamp = o.value("timestamp").toString();
        r.timestamp=QDateTime::fromString(timestamp, Qt::ISODateWithMs);
        if (!r.timestamp.isValid()) r.timestamp=QDateTime::fromString(timestamp, Qt::ISODate);
        // 时间必须带 Z 或 UTC 偏移量，避免把服务器本地时间当作客户端时间。
        const bool hasZone = timestamp.endsWith('Z', Qt::CaseInsensitive) ||
            (timestamp.size() >= 6 && (timestamp.at(timestamp.size()-6)=='+' || timestamp.at(timestamp.size()-6)=='-') && timestamp.at(timestamp.size()-3)==':');
        const auto state=o.value("state").toString();
        if(state=="running") r.state=TurbineState::Running;
        else if(state=="stopped") r.state=TurbineState::Stopped;
        else if(state=="fault") r.state=TurbineState::Fault;
        else if(state=="unknown") r.state=TurbineState::Unknown;
        else { error=QStringLiteral("设备状态无效"); return false; }
        const auto number=[&](const char *key, double &out) { const auto v=o.value(QLatin1String(key)); if(!v.isDouble() || !std::isfinite(v.toDouble())) return false; out=v.toDouble(); return true; };
        if(r.id.isEmpty() || r.name.isEmpty() || ids.contains(r.id) || !r.timestamp.isValid() || !hasZone ||
           !number("powerMw",r.powerMw) || !number("windSpeedMs",r.windSpeedMs) ||
           !number("rotorSpeedRpm",r.rotorSpeedRpm) || !number("temperatureC",r.temperatureC) ||
           !number("ratedPowerMw",r.ratedPowerMw) || r.ratedPowerMw<=0 || r.windSpeedMs<0 || r.rotorSpeedRpm<0) {
            error=QStringLiteral("设备字段缺失、重复或无效"); return false;
        }
        ids.insert(r.id); result.append(r);
    }
    readings=std::move(result); error.clear(); return true;
}
