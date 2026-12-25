// SPDX-License-Identifier: MIT
#ifndef HEADLESSRUNNER_H
#define HEADLESSRUNNER_H

#include "WarningCheck.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QObject>
#include <QSettings>

namespace bb { namespace system { class InvokeRequest; } }

// Checks the warnings once without any window, notifies the new ones, then quits.
class HeadlessRunner : public QObject
{
    Q_OBJECT
public:
    explicit HeadlessRunner(QObject *parent = 0);

private Q_SLOTS:
    void onInvoked(const bb::system::InvokeRequest &request);
    void run();
    void check();
    void onDone();
    void onTick();

private:
    bool notePause();
    void notify(const QString &title, const QString &body);

    static WarningResult work(const QSettings *app, QSettings *state, const volatile int *cancel);

    bool m_started;
    QSettings m_app;
    QSettings m_state; // only written by this program
    QFutureWatcher<WarningResult> m_watcher;
    volatile int m_cancel;
    QDateTime m_lastTick;
    int m_ran;      // seconds of running time, pauses not counted
    int m_pauses;
    bool m_restart; // check again when the current check has stopped
};

#endif
