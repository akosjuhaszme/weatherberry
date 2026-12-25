// SPDX-License-Identifier: MIT
// One look at HungaroMet's files for the background program: are there new warnings
// for the chosen place? No window, no event loop; blocks until it is done.
#ifndef WARNINGCHECK_H
#define WARNINGCHECK_H

#include <QSettings>
#include <QString>

struct WarningResult {
    QString title, body; // the notification; empty title = nothing new
    QString summary;     // one line for the Settings page
};

// app: the app's settings (read only). state: what was notified before and the names of the
// files already read; the caller syncs it after showing the notification.
WarningResult checkWarnings(const QSettings &app, QSettings *state);

#endif
