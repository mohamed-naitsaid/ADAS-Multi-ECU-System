
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QLockFile>
#include <QDir>
#include <QDebug>

#include "backend/VehicleDataModel.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    QLockFile canLock(QDir::tempPath()+QStringLiteral("/adas-cockpit-can0.lock"));
    if (qgetenv("ADAS_CAN_MODE")=="physical" && !canLock.tryLock(0)) {
        qCritical() << "Another cockpit owns can0; stop it first.";
        return 2;
    }
    // Create the ADAS backend
    VehicleDataModel vehicleModel;

    QQmlApplicationEngine engine;

    // Expose the C++ backend to QML
    engine.rootContext()->setContextProperty(
        "vehicle",
        &vehicleModel
    );

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() {
            QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection
    );

    engine.loadFromModule(
        "ADAS_Digital_Cockpit",
        "Main"
    );

    return QGuiApplication::exec();
}
