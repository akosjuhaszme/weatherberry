// SPDX-License-Identifier: MIT
#ifndef HEADLESSRUNNER_H
#define HEADLESSRUNNER_H

#include <QObject>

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

private:
    void notify(const QString &title, const QString &body);

    bool m_test; // started by the button on the Settings page
    bool m_done;
};

#endif
