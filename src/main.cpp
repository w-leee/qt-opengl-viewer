#include "Dashboard.h"
#include "data/TurbineSource.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QSurfaceFormat>
#include <QDebug>
#include <memory>

int main(int argc, char *argv[]) {
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("Aether Wind");
    QCommandLineParser parser;
    parser.setApplicationDescription("桌面风机监测演示");
    parser.addHelpOption();
    QCommandLineOption apiOption("api-base", "使用后端服务地址，例如 http://localhost:8080", "url");
    parser.addOption(apiOption);
    QCommandLineOption gatewayOption("gateway-url", "温湿度网关完整 HTTP 地址", "url", "http://127.0.0.1:8080/api/v1/environment");
    parser.addOption(gatewayOption);
    parser.process(app);
    const bool simulated=!parser.isSet(apiOption);
    std::unique_ptr<TurbineSource> source;
    if(simulated) source=std::make_unique<SimulatedTurbineSource>();
    else {
        const QUrl url(parser.value(apiOption));
        if (!url.isValid() || url.host().isEmpty() || (url.scheme()!="http" && url.scheme()!="https") || !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment()) {
            qCritical() << "Invalid --api-base URL"; return 1;
        }
        source=std::make_unique<HttpTurbineSource>(url);
    }
    const QUrl gatewayUrl(parser.value(gatewayOption));
    if (!gatewayUrl.isValid() || gatewayUrl.host().isEmpty() || (gatewayUrl.scheme()!="http" && gatewayUrl.scheme()!="https") || !gatewayUrl.userInfo().isEmpty() || gatewayUrl.hasFragment()) {
        qCritical() << "Invalid --gateway-url"; return 1;
    }
    Dashboard window(source.get(), simulated, gatewayUrl);
    window.show();
    return app.exec();
}
