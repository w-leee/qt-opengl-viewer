#include "data/TurbineData.h"
#include "data/TurbineSource.h"
#include "data/EnvironmentSource.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <iostream>

int main(int argc, char **argv) {
    QCoreApplication app(argc,argv);
    const QByteArray item=R"({"id":"WT-01","name":"Turbine 1","state":"running","timestamp":"2026-01-01T12:00:00Z","powerMw":2.5,"windSpeedMs":8.5,"rotorSpeedRpm":12,"temperatureC":37,"ratedPowerMw":3.5})";
    QVector<TurbineReading> readings; QString error;
    auto check=[&](bool ok,const char *message) { if(!ok) std::cerr << message << '\n'; return ok; };
    if(!check(parseTurbineSnapshot("{\"turbines\":["+item+"]}",readings,error),"valid snapshot rejected")) return 1;
    if(!check(readings.size()==1 && readings[0].id=="WT-01" && readings[0].state==TurbineState::Running && readings[0].powerMw==2.5,"valid fields parsed incorrectly")) return 1;
    if(!check(!parseTurbineSnapshot("{\"turbines\":["+item+","+item+"]}",readings,error),"duplicate ID accepted")) return 1;
    if(!check(readings.size()==1 && readings[0].id=="WT-01","failure changed prior data")) return 1;
    QByteArray missing=item; missing.replace("\"ratedPowerMw\":3.5", "\"ratedPowerMw\":0");
    if(!check(!parseTurbineSnapshot("{\"turbines\":["+missing+"]}",readings,error),"invalid rating accepted")) return 1;
    QByteArray noZone=item; noZone.replace("2026-01-01T12:00:00Z","2026-01-01T12:00:00");
    if(!check(!parseTurbineSnapshot("{\"turbines\":["+noZone+"]}",readings,error),"timestamp without zone accepted")) return 1;
    if(!check(!parseTurbineSnapshot("not json",readings,error),"malformed JSON accepted")) return 1;
    EnvironmentReading sample;
    const QByteArray valid=R"({"state":"ok","serialConnected":true,"source":"simulated","sampledAt":"2026-12-28T06:42:07.403Z","temperatureC":24.3,"humidityPercent":50.4})";
    if(!check(parseEnvironmentReading(valid,sample) && sample.state==EnvironmentState::Ok &&
              sample.temperatureC==24.3 && sample.humidityPercent==50.4 &&
              sample.sampledAt.toUTC().toString(Qt::ISODateWithMs)=="2026-12-28T06:42:07.403Z" &&
              sample.source=="simulated","valid JSON gateway sample rejected")) return 1;
    const QByteArray stale=R"({"state":"stale","serialConnected":true,"source":"esp32","sampledAt":"2026-12-28T06:42:07.403Z","temperatureC":null,"humidityPercent":null})";
    if(!check(parseEnvironmentReading(stale,sample) && sample.state==EnvironmentState::Stale &&
              !sample.temperatureC && !sample.humidityPercent && sample.sampledAt.isValid() &&
              sample.description().contains("ESP32"),"stale reading still visible or lost timestamp")) return 1;
    const QByteArray waiting=R"({"state":"waiting","serialConnected":true,"source":"unknown","sampledAt":null,"temperatureC":null,"humidityPercent":null})";
    if(!check(parseEnvironmentReading(waiting,sample) && sample.state==EnvironmentState::Waiting &&
              !sample.sampledAt.isValid() && !sample.temperatureC,"waiting state incorrect")) return 1;
    QByteArray disconnected=stale;
    disconnected.replace("stale","disconnected").replace("true","false");
    if(!check(parseEnvironmentReading(disconnected,sample) && sample.state==EnvironmentState::Disconnected &&
              !sample.humidityPercent,"disconnect not detected")) return 1;
    for(auto bad : {QByteArray(valid).replace("true","false"),QByteArray(valid).replace("50.4","101"),
                    QByteArray(valid).replace("403Z","403"),QByteArray(valid).replace("ok","stale"),
                    QByteArray(valid).replace("24.3","null"),QByteArray(valid).replace("ok","unexpected")}) {
        if(!check(!parseEnvironmentReading(bad,sample),"invalid gateway state accepted")) return 1;
    }
    if(!check(parseEnvironmentReading("23.5,65.2\n",sample) && sample.state==EnvironmentState::Legacy &&
              sample.temperatureC==23.5 && sample.humidityPercent==65.2 && !sample.sampledAt.isValid(),"legacy gateway reading not parsed")) return 1;
    if(!check(!parseEnvironmentReading("23.5,101",sample) && sample.humidityPercent==65.2,"invalid humidity accepted or output changed")) return 1;
    if(!check(!parseEnvironmentReading("23.5,65.2,bad",sample),"malformed gateway reading accepted")) return 1;
    SimulatedTurbineSource source; int deliveries=0;
    QObject::connect(&source,&TurbineSource::snapshotReady,&app,[&](const QVector<TurbineReading> &snapshot) { if(snapshot.size()==3) ++deliveries; });
    source.start();
    if(!check(deliveries==1,"simulation did not publish immediately")) return 1;
    source.stop(); QEventLoop loop; QTimer::singleShot(1200,&loop,&QEventLoop::quit); loop.exec();
    if(!check(deliveries==1,"stopped simulation emitted data")) return 1;
    std::cout << "Data parsing and simulation checks passed\n";
    return 0;
}
