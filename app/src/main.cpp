// SPDX-License-Identifier: MIT
#include "AlertClient.h"
#include "Feedback.h"
#include "BackgroundTimer.h"
#include "WeatherClient.h"
#include "TlsHttp.h"

#include <QDeclarativeError>
#include <QTextCodec>
#include <QTimer>
#include <bb/cascades/AbstractCover>
#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>

using namespace bb::cascades;

Q_DECL_EXPORT int main(int argc, char **argv)
{
    // Qt 4 reads C string literals as Latin-1 by default; our sources are UTF-8.
    QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));
    QTextCodec::setCodecForTr(QTextCodec::codecForName("UTF-8"));
    Application app(argc, argv);
    QCoreApplication::setOrganizationName("WeatherBerry");
    QCoreApplication::setApplicationName("WeatherBerry");
    tlsHttpGlobalInit();
    WeatherClient weather;
    AlertClient alerts;
    BackgroundTimer background;
    QObject::connect(&background, SIGNAL(message(QString)), &weather, SLOT(log(QString)));
    QObject::connect(&alerts, SIGNAL(logLine(QString)), &weather, SLOT(log(QString)));
    QObject::connect(&weather, SIGNAL(placeShown(double, double, QString, QString)),
                     &alerts, SLOT(setPlace(double, double, QString, QString)));
    QObject::connect(&weather, SIGNAL(placeUnknown()), &alerts, SLOT(clearPlace()));
    weather.announcePlace(); // the place was chosen before the connection existed
    Feedback feedback("akosjuhaszme+bb@gmail.com", "https://github.com/akosjuhaszme/weatherberry/issues/new/choose");
    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(&app);
    qml->setContextProperty("_weather", &weather);
    qml->setContextProperty("_feedback", &feedback);
    qml->setContextProperty("_alerts", &alerts);
    qml->setContextProperty("_background", &background);
    AbstractPane *root = qml->createRootObject<AbstractPane>();
    Application::instance()->setScene(root);
    // Active Frame on the home screen: place, temperature and any warning.
    QmlDocument *coverQml = QmlDocument::create("asset:///cover.qml").parent(&app);
    coverQml->setContextProperty("_weather", &weather);
    coverQml->setContextProperty("_alerts", &alerts);
    AbstractCover *cover = coverQml->hasErrors() ? 0 : coverQml->createRootObject<AbstractCover>();
    if (cover)
        Application::instance()->setCover(cover);
    else // the system then shows a small picture of the app itself
        weather.log("home screen frame: could not be created");
    const QList<QDeclarativeError> errors = coverQml->errors();
    for (int i = 0; i < errors.size(); ++i)
        weather.log("home screen frame: " + errors.at(i).toString());
    // The system takes the timer only from an app in the foreground, so not at once.
    QTimer::singleShot(3000, &background, SLOT(ensure()));
    return Application::exec();
}
