// SPDX-License-Identifier: MIT
// One look at HungaroMet's files for the background program: are there new warnings
// for the chosen place? No window, no event loop; blocks until it is done, so call it
// from a worker thread.
#ifndef WARNINGCHECK_H
#define WARNINGCHECK_H

#include <QSettings>
#include <QString>

struct WarningResult {
    QString title, body; // the notification; empty title = nothing new
    QString summary;     // one line for the Settings page; empty = cancelled
    QString severe;      // the lines of body that are orange or red; empty = none
    bool failed;         // something could not be read
    WarningResult() : failed(false) {}
};

// app: the app's settings (read only). state: what was notified before and the names of the
// files already read; the caller syncs it after showing the notification.
// *cancel: set to 1 to stop after the current file; state is then left as it was, so that
// the next check finds the same warnings again.
WarningResult checkWarnings(const QSettings &app, QSettings *state, const volatile int *cancel = 0);

#endif
