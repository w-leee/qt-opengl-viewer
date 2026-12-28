#pragma once

#include <QMainWindow>
#include <QHash>
#include <QElapsedTimer>
#include <QUrl>
#include <array>
#include "data/TurbineData.h"
class QLabel;
class QPushButton;
class QTimer;
class WindScene;
class TrendChart;
class TurbineSource;
class EnvironmentSource;

struct EnvironmentReading;
class Dashboard : public QMainWindow {
public:
    explicit Dashboard(TurbineSource *source, bool simulated, const QUrl &gatewayUrl, QWidget *parent = nullptr);
private:
    void selectTurbine(int index);
    void refresh();
    void updateEnvironment(const EnvironmentReading &reading);
    void clearEnvironment(const QString &message);
    void receiveSnapshot(const QVector<TurbineReading> &readings);
    WindScene *scene = nullptr;
    TrendChart *chart = nullptr;
    QLabel *power = nullptr, *wind = nullptr, *speed = nullptr, *temperature = nullptr;
    QLabel *selectedTitle = nullptr, *clock = nullptr, *status = nullptr, *connection = nullptr;
    QLabel *environmentTemperature = nullptr, *environmentHumidity = nullptr, *gatewayStatus = nullptr;
    QPushButton *pauseButton = nullptr;
    std::array<QPushButton *, 3> turbines{};
    QTimer *timer = nullptr;
    TurbineSource *source;
    EnvironmentSource *environmentSource = nullptr;
    QVector<TurbineReading> readings;
    QHash<QString, QVector<PowerSample>> history;
    QString selectedId;
    QString sourceMessage;
    QElapsedTimer frameClock;
    bool simulated = false;
    bool sourceHealthy = false;
    bool paused = false;
};
