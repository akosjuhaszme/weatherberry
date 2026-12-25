// SPDX-License-Identifier: MIT
#include "HeadlessRunner.h"
#include "WarningCheck.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>
#include <bb/platform/Notification>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <unistd.h>

using namespace bb::system;

HeadlessRunner::HeadlessRunner(QObject *parent)
    : QObject(parent), m_test(false), m_done(false)
{
    // The system ends the program if a connection hangs, so it cannot keep the phone busy.
    alarm(75);
    InvokeManager *invoke = new InvokeManager(this);
    connect(invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)),
            this, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QTimer::singleShot(3000, this, SLOT(run())); // in case the request does not arrive
}

void HeadlessRunner::onInvoked(const InvokeRequest &request)
{
    m_test = request.data() == "test";
    run();
}

void HeadlessRunner::run()
{
    if (m_done)
        return;
    m_done = true;
    const QSettings app("WeatherBerry", "WeatherBerry");
    QSettings state("WeatherBerry", "WeatherBerryAlerts"); // only written here
    state.setValue("lastWake", QDateTime::currentDateTime().toString(Qt::ISODate));
    state.sync();
    if (m_test)
        notify(tr("WeatherBerry test"), tr("Notifications for weather warnings work."));
    const WarningResult result = checkWarnings(app, &state);
    if (!result.title.isEmpty())
        notify(result.title, result.body);
    state.setValue("lastResult", result.summary);
    state.sync();
    QTimer::singleShot(500, QCoreApplication::instance(), SLOT(quit()));
}

void HeadlessRunner::notify(const QString &title, const QString &body)
{
    bb::platform::Notification *n = new bb::platform::Notification(this);
    n->setTitle(title);
    n->setBody(body);
    InvokeRequest open; // a tap in the Hub opens the app
    open.setTarget("com.github.akosjuhaszme.weatherberry.ui"); // see bar-descriptor.xml
    open.setAction("bb.action.OPEN");
    open.setMimeType("application/vnd.weatherberry.open");
    n->setInvokeRequest(open);
    n->notify();
}
