// SPDX-License-Identifier: MIT
#include "HeadlessRunner.h"

#include <QCoreApplication>
#include <QTimer>
#include <QtCore/QtConcurrentRun>
#include <bb/platform/Notification>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <unistd.h>

using namespace bb::system;

static const int kTick = 2;     // seconds
static const int kLimit = 75;   // seconds of running time: a connection that hangs must not keep the phone busy
static const int kPause = 30;   // a longer gap between two ticks: the phone had stopped this program
static const int kMaxPauses = 5;

// While the phone sleeps it may stop this program in the middle of a check until the
// next start of the timer, which then only wakes this process. A wall-clock limit would
// then end it at once and both checks would be lost, so only running time is counted,
// and a check that was paused is done again with fresh connections.
HeadlessRunner::HeadlessRunner(QObject *parent)
    : QObject(parent), m_started(false), m_app("WeatherBerry", "WeatherBerry"), m_state("WeatherBerry", "WeatherBerryAlerts")
    , m_cancel(0), m_lastTick(QDateTime::currentDateTime()), m_ran(0), m_pauses(0), m_restart(false)
{
    connect(&m_watcher, SIGNAL(finished()), this, SLOT(onDone()));
    InvokeManager *invoke = new InvokeManager(this);
    connect(invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)),
            this, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QTimer::singleShot(3000, this, SLOT(run())); // in case the request does not arrive
    QTimer *tick = new QTimer(this);
    connect(tick, SIGNAL(timeout()), this, SLOT(onTick()));
    tick->start(kTick * 1000);
}

// May come again while a check is running.
void HeadlessRunner::onInvoked(const InvokeRequest &request)
{
    if (request.data() == "test") // the button on the Settings page
        notify(tr("WeatherBerry test"), tr("Notifications for weather warnings work."));
    run();
}

void HeadlessRunner::run()
{
    if (m_started)
        return;
    m_started = true;
    check();
}

WarningResult HeadlessRunner::work(const QSettings *app, QSettings *state, const volatile int *cancel)
{
    return checkWarnings(*app, state, cancel);
}

void HeadlessRunner::check()
{
    m_cancel = 0;
    m_app.sync(); // the place may have changed during a pause
    m_state.setValue("lastWake", QDateTime::currentDateTime().toString(Qt::ISODate));
    m_state.sync();
    m_watcher.setFuture(QtConcurrent::run(&HeadlessRunner::work, &m_app, &m_state, &m_cancel));
}

// True if the phone had stopped this program since the last look.
bool HeadlessRunner::notePause()
{
    const QDateTime now = QDateTime::currentDateTime();
    const int gap = m_lastTick.secsTo(now);
    m_lastTick = now;
    if ((gap <= kPause && gap >= 0) || m_pauses >= kMaxPauses)
        return false;
    ++m_pauses;
    m_ran = 0; // the fresh check gets the whole time again
    m_restart = m_started; // set back when the check turns out to be complete
    return true;
}

void HeadlessRunner::onTick()
{
    if (notePause()) {
        m_cancel = 1; // its connections are most likely dead
        return;
    }
    m_ran += kTick;
    if (m_ran < kLimit)
        return;
    // A connection attempt cannot be interrupted, so leave without waiting for it.
    // The worker may be using m_state.
    QSettings state("WeatherBerry", "WeatherBerryAlerts");
    state.setValue("lastResult", tr("stopped after %1 s, no answer").arg(kLimit));
    state.sync();
    _exit(1);
}

void HeadlessRunner::onDone()
{
    notePause();
    const WarningResult result = m_watcher.result();
    if (!result.title.isEmpty())
        notify(result.title, result.body);
    const bool again = m_restart && (result.failed || result.summary.isEmpty());
    m_restart = false;
    if (again) {
        m_state.sync();
        QTimer::singleShot(3000, this, SLOT(check())); // the phone may still be connecting
        return;
    }
    m_state.setValue("lastResult", m_pauses > 0 ? tr("%1 (the phone had paused the check)").arg(result.summary) : result.summary);
    m_state.sync();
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
