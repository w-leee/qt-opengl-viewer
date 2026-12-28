#include "Dashboard.h"
#include "WindScene.h"
#include "data/TurbineSource.h"
#include "data/EnvironmentSource.h"
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

class TrendChart : public QWidget {
public:
    explicit TrendChart(QWidget *parent=nullptr) : QWidget(parent) { setMinimumHeight(150); }
    void setSamples(const QVector<PowerSample> &points, double rating) { samples=points; ratedPower=rating; update(); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        QRectF plot=rect().adjusted(36,14,-12,-26);
        p.setFont(QFont("Segoe UI",8));
        for(int i=0;i<5;++i) { qreal y=plot.top()+plot.height()*i/4; p.setPen(QColor("#203a42")); p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y)); p.setPen(QColor("#718f95")); p.drawText(QRectF(0,y-8,30,16),Qt::AlignRight,QString::number(100-i*25)); }
        QPainterPath line, fill;
        for(int i=0;i<samples.size();++i) {
            double age=samples[i].timestamp.msecsTo(samples.last().timestamp)/1000.0;
            double value=std::clamp(samples[i].powerMw/ratedPower,0.0,1.0);
            QPointF point(plot.right()-plot.width()*age/45.0,plot.bottom()-value*plot.height());
            if(i==0){line.moveTo(point);fill.moveTo(point.x(),plot.bottom());fill.lineTo(point);} else {line.lineTo(point);fill.lineTo(point);}
        }
        if(!samples.isEmpty()) {
            fill.lineTo(plot.right(),plot.bottom()); fill.closeSubpath();
            QLinearGradient gradient(0,plot.top(),0,plot.bottom()); gradient.setColorAt(0,QColor(42,218,190,80)); gradient.setColorAt(1,QColor(42,218,190,0));
            p.fillPath(fill,gradient); p.setPen(QPen(QColor("#55ead1"),2)); p.drawPath(line);
        } else { p.setPen(QColor("#718f95")); p.drawText(plot,Qt::AlignCenter,"暂无采样数据"); }
        p.setPen(QColor("#718f95")); p.drawText(QRectF(plot.left(),plot.bottom()+7,plot.width(),18),Qt::AlignLeft,"过去 45 秒"); p.drawText(QRectF(plot.left(),plot.bottom()+7,plot.width(),18),Qt::AlignRight,"现在");
    }
private: QVector<PowerSample> samples; double ratedPower=1;
};

namespace {
QLabel *label(const QString &text,const char *style=nullptr) { auto *l=new QLabel(text); if(style) l->setObjectName(style); return l; }
QFrame *panel() { auto *f=new QFrame; f->setObjectName("panel"); return f; }
QLabel *addMetricLabels(QVBoxLayout *layout,const QString &title,const QString &initial) {
    auto *caption=label(title,"caption"); auto *value=label(initial,"metric"); layout->addWidget(caption); layout->addWidget(value); return value;
}
}
Dashboard::Dashboard(TurbineSource *dataSource, bool isSimulated, const QUrl &gatewayUrl, QWidget *parent) : QMainWindow(parent), source(dataSource), simulated(isSimulated) {
    setWindowTitle("AETHER WIND / 风场监测中心"); resize(1440,900); setMinimumSize(1000,680);
    auto *root=new QWidget; root->setObjectName("root"); setCentralWidget(root);
    auto *outer=new QVBoxLayout(root); outer->setContentsMargins(30,22,30,20); outer->setSpacing(18);
    auto *top=new QHBoxLayout;
    auto *brand=new QVBoxLayout; brand->setSpacing(2); brand->addWidget(label("AETHER  /  WIND", "brand")); brand->addWidget(label("智能风场 · 运行监测中心", "subtitle")); top->addLayout(brand); top->addStretch();
    connection=label("●  等待数据", "online"); top->addWidget(connection); top->addSpacing(20); clock=label("", "clock"); top->addWidget(clock); outer->addLayout(top);

    auto *hero=new QHBoxLayout; auto *headline=new QVBoxLayout; headline->addWidget(label("OPERATIONS OVERVIEW", "eyebrow")); headline->addWidget(label("风场运行总览", "heading")); headline->addWidget(label("WIND FARM 01  /  实时运行态势", "subtitle")); hero->addLayout(headline); hero->addStretch();
    auto *demo=label(simulated ? "●  风机模拟  /  DEMO" : "●  风机后端  /  API", "badge"); hero->addWidget(demo); outer->addLayout(hero);

    auto *metrics=new QHBoxLayout; metrics->setSpacing(12);
    auto addMetric=[&](const QString &title,const QString &value,const QString &hint)->QLabel* { auto *card=panel(); auto *lay=new QVBoxLayout(card); lay->setContentsMargins(18,14,18,14); auto *v=addMetricLabels(lay,title,value); lay->addWidget(label(hint,"hint")); metrics->addWidget(card); return v; };
    power=addMetric("当前有功功率", "--", "风机数据"); wind=addMetric("实时风速", "--", "风机数据"); speed=addMetric("叶轮转速", "--", "风机数据"); temperature=addMetric("机舱温度", "--", "风机数据");
    environmentTemperature=addMetric("环境温度", "--", "环境网关"); environmentHumidity=addMetric("环境湿度", "--", "环境网关"); outer->addLayout(metrics);
    gatewayStatus=label("●  温湿度网关：等待连接", "gatewayStatus");
    gatewayStatus->setTextFormat(Qt::PlainText);
    outer->addWidget(gatewayStatus);

    auto *content=new QHBoxLayout; content->setSpacing(14); outer->addLayout(content,1);
    auto *scenePanel=panel(); auto *sceneLayout=new QVBoxLayout(scenePanel); sceneLayout->setContentsMargins(1,1,1,1); sceneLayout->setSpacing(0);
    scene=new WindScene; sceneLayout->addWidget(scene,1);
    auto *sceneBar=new QWidget; auto *bar=new QHBoxLayout(sceneBar); bar->setContentsMargins(18,8,18,10); bar->addWidget(label("◉  实时三维场景", "sceneLabel")); bar->addStretch();
    auto *reset=new QPushButton("重置视角"); reset->setObjectName("secondary"); bar->addWidget(reset); sceneLayout->addWidget(sceneBar); content->addWidget(scenePanel, 7);
    connect(reset,&QPushButton::clicked,scene,&WindScene::resetCamera);

    auto *side=new QVBoxLayout; side->setSpacing(14); content->addLayout(side,3);
    auto *list=panel(); auto *listLayout=new QVBoxLayout(list); listLayout->setContentsMargins(18,16,18,16); listLayout->setSpacing(8); listLayout->addWidget(label("DEVICE LIST  /  设备列表", "section")); listLayout->addWidget(label("选择风机查看实时状态", "hint"));
    for(int i=0;i<3;++i) { turbines[i]=new QPushButton; turbines[i]->setObjectName("device"); turbines[i]->setCheckable(true); turbines[i]->hide(); listLayout->addWidget(turbines[i]); connect(turbines[i],&QPushButton::clicked,this,[this,i]{ selectTurbine(i); }); }
    side->addWidget(list);
    auto *trend=panel(); auto *trendLayout=new QVBoxLayout(trend); trendLayout->setContentsMargins(18,16,18,14); auto *trendHead=new QHBoxLayout; trendHead->addWidget(label("POWER TREND  /  功率趋势", "section")); trendHead->addStretch(); trendHead->addWidget(label("% / 额定功率", "hint")); trendLayout->addLayout(trendHead); selectedTitle=label("等待设备数据", "subtitle"); trendLayout->addWidget(selectedTitle); chart=new TrendChart; trendLayout->addWidget(chart,1); side->addWidget(trend,1);
    auto *bottom=new QHBoxLayout; status=label("●  等待数据", "hint"); bottom->addWidget(status); bottom->addStretch(); pauseButton=new QPushButton("暂停更新"); pauseButton->setObjectName("secondary"); bottom->addWidget(pauseButton); bottom->addWidget(label("AETHER WIND   ©  DEMO", "hint")); outer->addLayout(bottom);
    connect(pauseButton, &QPushButton::clicked, this, [this] {
        paused = !paused;
        pauseButton->setText(paused ? "继续更新" : "暂停更新");
        if (paused) {
            source->stop();
            environmentSource->stop();
            clearEnvironment("更新已暂停");
        } else {
            clearEnvironment("等待连接");
            source->start();
            environmentSource->start();
        }
        frameClock.restart();
        refresh();
    });
    setStyleSheet(R"(
      QWidget#root { background:#08151c; color:#d8eeee; font-family:'Microsoft YaHei UI'; font-size:12px; }
      QFrame#panel { background:#0d2028; border:1px solid #1d3c43; border-radius:8px; }
      QLabel#brand { font-family:'Segoe UI'; font-size:17px; font-weight:800; letter-spacing:3px; color:#76f5da; }
      QLabel#subtitle { color:#88a8ac; font-size:11px; }
      QLabel#eyebrow { font-family:'Segoe UI'; color:#50c9b7; font-size:10px; font-weight:700; letter-spacing:2px; }
      QLabel#heading { color:#f1ffff; font-size:25px; font-weight:700; }
      QLabel#online { color:#70e5bc; font-weight:600; }
      QLabel#clock { color:#94b0b3; font-family:'Segoe UI'; }
      QLabel#badge { background:#123f3d; color:#74e6d0; border:1px solid #236860; padding:7px 12px; border-radius:5px; font-size:10px; }
      QLabel#caption { color:#8baaad; font-size:11px; }
      QLabel#metric { color:#f1ffff; font-family:'Segoe UI'; font-size:24px; font-weight:600; }
      QLabel#hint { color:#6f9999; font-size:10px; }
      QLabel#section { color:#cbe1e1; font-size:11px; font-weight:700; }
      QLabel#sceneLabel { color:#b1d0ce; font-weight:600; }
      QPushButton#device { color:#9bbab9; text-align:left; background:#102a31; border:1px solid #1b3c42; border-radius:5px; padding:11px 4px; }
      QPushButton#device:hover { border-color:#46bba9; }
      QPushButton#device:checked { background:#123e3d; color:#7df4d7; border:1px solid #43c5ae; }
      QPushButton#secondary { background:#14313a; color:#b9dcda; border:1px solid #2a5055; border-radius:4px; padding:7px 13px; }
      QPushButton#secondary:hover { background:#1d4850; }
    )");
    connect(source,&TurbineSource::snapshotReady,this,&Dashboard::receiveSnapshot);
    connect(source,&TurbineSource::sourceError,this,[this](const QString &message){ sourceHealthy=false; sourceMessage=message; refresh(); });
    environmentSource=new EnvironmentSource(gatewayUrl,this);
    connect(environmentSource, &EnvironmentSource::readingReceived, this, &Dashboard::updateEnvironment);
    connect(environmentSource, &EnvironmentSource::errorOccurred, this, &Dashboard::clearEnvironment);
    frameClock.start(); timer=new QTimer(this); timer->setInterval(40);
    connect(timer,&QTimer::timeout,this,[this]{ const float dt=std::min(frameClock.restart()/1000.0,0.1); if(!paused) scene->advance(dt); refresh(); });
    timer->start(); source->start(); environmentSource->start(); refresh();
}
void Dashboard::clearEnvironment(const QString &message) {
    environmentTemperature->setText("--");
    environmentHumidity->setText("--");
    gatewayStatus->setText("●  温湿度网关：" + message);
    gatewayStatus->setStyleSheet(paused ? "color:#d6bc79" : "color:#ef9a83");
}

void Dashboard::updateEnvironment(const EnvironmentReading &reading) {
    if (!reading.temperatureC || !reading.humidityPercent) {
        clearEnvironment(reading.description());
        return;
    }
    environmentTemperature->setText(QString::number(*reading.temperatureC, 'f', 1) + " °C");
    environmentHumidity->setText(QString::number(*reading.humidityPercent, 'f', 1) + " %");
    gatewayStatus->setText("●  温湿度网关：" + reading.description());
    gatewayStatus->setStyleSheet(reading.state == EnvironmentState::Legacy
        ? "color:#d6bc79" : "color:#70e5bc");
}

void Dashboard::selectTurbine(int index) {
    if(index<0 || index>=readings.size() || index>=3) return;
    selectedId=readings[index].id;
    refresh();
}
void Dashboard::receiveSnapshot(const QVector<TurbineReading> &snapshot) {
    for (const auto &next : snapshot) {
        for (const auto &previous : readings) {
            if (next.id == previous.id && next.timestamp < previous.timestamp) {
                sourceHealthy=false; sourceMessage=QStringLiteral("设备 %1 的时间戳早于上次数据").arg(next.id); refresh(); return;
            }
        }
    }
    readings=snapshot; sourceHealthy=true; sourceMessage.clear();
    QSet<QString> activeIds;
    bool found=false;
    for(int i=0;i<readings.size() && i<3;++i) {
        const auto &r=readings[i]; activeIds.insert(r.id); if(r.id==selectedId) found=true;
        auto &samples=history[r.id];
        if(samples.isEmpty() || samples.last().timestamp<r.timestamp) samples.append({r.timestamp,r.powerMw});
        while(!samples.isEmpty() && samples.first().timestamp.msecsTo(samples.last().timestamp)>45000) samples.removeFirst();
        while(samples.size()>100) samples.removeFirst();
    }
    for(auto it=history.begin(); it!=history.end();) { if(!activeIds.contains(it.key())) it=history.erase(it); else ++it; }
    if(!found) selectedId=readings.isEmpty()?QString():readings.first().id;
    refresh();
}
void Dashboard::refresh() {
    clock->setText(QDateTime::currentDateTime().toString("yyyy.MM.dd  hh:mm:ss"));
    connection->setText(paused ? "●  已暂停" : sourceHealthy ? "●  风机数据已连接" : "●  风机数据异常");
    connection->setStyleSheet(paused ? "color:#c6a768" : sourceHealthy ? "color:#70e5bc" : "color:#ef9a83");
    status->setText(paused ? "●  更新已暂停" : !sourceHealthy ? "●  " + (sourceMessage.isEmpty()?QStringLiteral("等待数据"):sourceMessage) : simulated ? "●  风机数据为模拟值" : "●  已连接后端");
    int selectedIndex=-1;
    for(int i=0;i<3;++i) {
        bool exists=i<readings.size(); turbines[i]->setVisible(exists);
        if(exists) { const auto &r=readings[i]; const qint64 age=r.timestamp.msecsTo(QDateTime::currentDateTimeUtc()); const bool available=sourceHealthy && age>=-30000 && (paused || age<=15000); turbines[i]->setText(QString("  ●    %1    %2  ›").arg(r.id,available?stateText(r.state):QStringLiteral("数据不可用"))); turbines[i]->setChecked(r.id==selectedId); if(r.id==selectedId) selectedIndex=i; }
    }
    scene->setTurbineCount(std::min(3,int(readings.size()))); scene->setSelected(selectedIndex,selectedId);
    if(selectedIndex<0) { power->setText("--"); wind->setText("--"); speed->setText("--"); temperature->setText("--"); selectedTitle->setText("暂无设备数据"); chart->setSamples({},1); return; }
    const auto &r=readings[selectedIndex];
    const qint64 age=r.timestamp.msecsTo(QDateTime::currentDateTimeUtc());
    const bool fresh=sourceHealthy && age>=-30000 && (paused || age<=15000);
    selectedTitle->setText(QString("%1 · %2 · %3").arg(r.id, stateText(r.state), fresh ? r.timestamp.toLocalTime().toString("hh:mm:ss") : QStringLiteral("数据不可用")));
    power->setText(fresh?QString::number(r.powerMw,'f',2)+" MW":"--");
    wind->setText(fresh?QString::number(r.windSpeedMs,'f',1)+" m/s":"--");
    speed->setText(fresh?QString::number(r.rotorSpeedRpm,'f',1)+" rpm":"--");
    temperature->setText(fresh?QString::number(r.temperatureC,'f',1)+" °C":"--");
    chart->setSamples(fresh?history.value(r.id):QVector<PowerSample>{},r.ratedPowerMw);
}
