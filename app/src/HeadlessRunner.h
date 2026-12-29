// SPDX-License-Identifier: MIT
#ifndef HEADLESSRUNNER_H
#define HEADLESSRUNNER_H

#include "WarningCheck.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QObject>
#include <QSettings>

namespace bb { namespace system { class InvokeRequest; } }
namespace bb { namespace platform { class NotificationDialog; } }
class QTimer;

// Checks the warnings once without any window, notifies the new ones, then quits.
// With a pop-up on the screen it stays until that is answered: the pop-up belongs to this process.
class HeadlessRunner : public QObject
{
    Q_OBJECT
public:
    explicit HeadlessRunner(QObject *parent = 0);

private Q_SLOTS:
    void onInvoked(const bb::system::InvokeRequest &request);
    void run();
    void firstRun();
    void check();
    void onDone();
    void onTick();
    void showTestPopup();
    void onPopupDone();
    void onPopupExpired();

private:
    bool notePause();
    void notify(const QString &title, const QString &body);
    void showPopup(const QString &title, const QString &body);
    void closePopup(const QString &result);
    void quitIfDone();

    static WarningResult work(const QSettings *app, QSettings *state, const volatile int *cancel);

    bool m_started; // a check is running
    bool m_ranOnce;
    QSettings m_app;
    QSettings m_state; // only written by this program
    QFutureWatcher<WarningResult> m_watcher;
    volatile int m_cancel;
    QDateTime m_lastTick;
    int m_ran;      // seconds of running time, pauses not counted
    int m_pauses;
    bool m_restart; // check again when the current check has stopped
    QTimer *m_tick;
    bb::platform::NotificationDialog *m_popup; // 0 = none on the screen
    QTimer *m_popupLimit;
    bool m_testPending; // the test pop-up comes in a few seconds
};

#endif
