// SPDX-License-Identifier: MIT
#include "HeadlessRunner.h"
#include "MemoryLimit.h"

#include <QCoreApplication>
#include <QTimer>
#include <QtCore/QtConcurrentRun>
#include <bb/platform/Notification>
#include <bb/platform/NotificationDialog>
#include <bb/platform/NotificationError>
#include <bb/platform/NotificationResult>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <bb/system/SystemUiButton>
#include <unistd.h>

using namespace bb::system;

static const int kTick = 2;     // seconds
static const int kLimit = 75;   // seconds of running time: a connection that hangs must not keep the phone busy
static const int kPause = 30;   // a longer gap between two ticks: the phone had stopped this program
static const int kMaxPauses = 5;
static const int kPopupMinutes = 60; // an unanswered pop-up is old news after this; the Hub keeps the warning
static const int kTestDelay = 10;    // seconds, to leave the app or lock the phone first

// Given to the notification or the button instead of invoking it here: the system is said to
// refuse invocations by a background program.
static InvokeRequest openApp()
{
    InvokeRequest open;
    open.setTarget("com.github.akosjuhaszme.weatherberry.ui"); // see bar-descriptor.xml
    open.setAction("bb.action.OPEN");
    open.setMimeType("application/vnd.weatherberry.open");
    return open;
}

// Not m_app: the worker may be using it.
static bool popupWanted()
{
    return QSettings("WeatherBerry", "WeatherBerry").value("alerts/popup", true).toBool();
}

// While the phone sleeps it may stop this program in the middle of a check until the
// next start of the timer, which then only wakes this process. A wall-clock limit would
// then end it at once and both checks would be lost, so only running time is counted,
// and a check that was paused is done again with fresh connections.
HeadlessRunner::HeadlessRunner(QObject *parent)
    : QObject(parent), m_started(false), m_ranOnce(false), m_app("WeatherBerry", "WeatherBerry"), m_state("WeatherBerry", "WeatherBerryAlerts")
    , m_cancel(0), m_lastTick(QDateTime::currentDateTime()), m_ran(0), m_pauses(0), m_restart(false)
    , m_tick(new QTimer(this)), m_popup(0), m_popupLimit(new QTimer(this)), m_testPending(false)
{
    connect(&m_watcher, SIGNAL(finished()), this, SLOT(onDone()));
    InvokeManager *invoke = new InvokeManager(this);
    connect(invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)),
            this, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QTimer::singleShot(3000, this, SLOT(firstRun())); // in case the request does not arrive
    connect(m_tick, SIGNAL(timeout()), this, SLOT(onTick()));
    m_tick->start(kTick * 1000);
    m_popupLimit->setSingleShot(true);
    connect(m_popupLimit, SIGNAL(timeout()), this, SLOT(onPopupExpired()));
}

// May come again while a check is running or a pop-up waits for its answer.
void HeadlessRunner::onInvoked(const InvokeRequest &request)
{
    if (request.data() == "test") { // the button on the Settings page
        notify(tr("WeatherBerry test"), tr("Notifications for weather warnings work."));
        if (popupWanted() && !m_testPending) {
            m_testPending = true;
            QTimer::singleShot(kTestDelay * 1000, this, SLOT(showTestPopup()));
        }
    }
    run();
}

void HeadlessRunner::firstRun()
{
    if (!m_ranOnce)
        run();
}

void HeadlessRunner::run()
{
    if (m_started)
        return;
    m_started = true;
    m_ranOnce = true;
    m_ran = 0;
    m_pauses = 0;
    if (!m_tick->isActive()) { // was only waiting for the answer to a pop-up
        m_lastTick = QDateTime::currentDateTime();
        m_tick->start(kTick * 1000);
    }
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
    m_state.setValue("memory", memoryLimitText()); // the app writes it in its log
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
    if (!result.severe.isEmpty() && popupWanted())
        showPopup(result.title, result.severe + "\n" + tr("Source: HungaroMet"));
    const bool again = m_restart && (result.failed || result.summary.isEmpty());
    m_restart = false;
    if (again) {
        m_state.sync();
        QTimer::singleShot(3000, this, SLOT(check())); // the phone may still be connecting
        return;
    }
    m_state.setValue("lastResult", m_pauses > 0 ? tr("%1 (the phone had paused the check)").arg(result.summary) : result.summary);
    m_state.sync();
    m_started = false;
    m_tick->stop();
    quitIfDone();
}

void HeadlessRunner::quitIfDone()
{
    if (!m_started && !m_popup && !m_testPending)
        QTimer::singleShot(500, QCoreApplication::instance(), SLOT(quit()));
}

void HeadlessRunner::showTestPopup()
{
    m_testPending = false;
    if (!m_popup) // never over a real warning
        showPopup(tr("WeatherBerry test"), tr("This is how an orange or red weather warning appears."));
}

// The buttons are in this order, see onPopupDone().
void HeadlessRunner::showPopup(const QString &title, const QString &body)
{
    if (m_popup)
        closePopup(tr("replaced by a newer one"));
    m_popup = new bb::platform::NotificationDialog(this);
    m_popup->setTitle(title);
    m_popup->setBody(body);
    m_popup->appendButton(new SystemUiButton(tr("Close")));
    m_popup->appendButton(new SystemUiButton(tr("Open")), openApp());
    connect(m_popup, SIGNAL(finished(bb::platform::NotificationResult::Type)), this, SLOT(onPopupDone()));
    // Not m_state: the worker may be using it.
    QSettings state("WeatherBerry", "WeatherBerryAlerts");
    state.setValue("popupTime", QDateTime::currentDateTime().toString(Qt::ISODate));
    state.setValue("popupResult", tr("no answer yet"));
    state.sync();
    m_popupLimit->start(kPopupMinutes * 60 * 1000);
    m_popup->show();
}

void HeadlessRunner::onPopupDone()
{
    if (!m_popup || sender() != m_popup)
        return;
    if (m_popup->result() == bb::platform::NotificationResult::Error)
        closePopup(tr("the phone refused it (error %1)").arg(int(m_popup->error())));
    else if (m_popup->buttonSelection() && m_popup->buttonSelection() == m_popup->buttonAt(1))
        closePopup(tr("Open pressed"));
    else
        closePopup(tr("closed"));
    quitIfDone();
}

void HeadlessRunner::onPopupExpired()
{
    if (!m_popup)
        return;
    closePopup(tr("not answered in %1 minutes").arg(kPopupMinutes));
    quitIfDone();
}

void HeadlessRunner::closePopup(const QString &result)
{
    m_popupLimit->stop();
    QSettings state("WeatherBerry", "WeatherBerryAlerts");
    state.setValue("popupResult", result);
    state.sync();
    disconnect(m_popup, 0, this, 0);
    m_popup->cancel(); // nothing happens if it is already gone
    m_popup->deleteLater();
    m_popup = 0;
}

void HeadlessRunner::notify(const QString &title, const QString &body)
{
    bb::platform::Notification *n = new bb::platform::Notification(this);
    n->setTitle(title);
    n->setBody(body);
    n->setInvokeRequest(openApp()); // a tap in the Hub opens the app
    n->notify();
}
