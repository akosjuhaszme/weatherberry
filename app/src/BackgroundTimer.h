// SPDX-License-Identifier: MIT
#ifndef BACKGROUNDTIMER_H
#define BACKGROUNDTIMER_H

#include <QObject>
#include <QSettings>
#include <QString>

namespace bb { namespace system { class InvokeManager; } }

// Asks the system to start the background program (headless.cpp) at regular
// intervals, also while the app is closed. From SyncBerry (akosjuhaszme/syncberry).
class BackgroundTimer : public QObject
{
    Q_OBJECT
    // Minutes between two checks for new warnings, 0 if turned off.
    Q_PROPERTY(int minutes READ minutes WRITE setMinutes NOTIFY minutesChanged)
    // Orange and red warnings also as a pop-up over whatever is on the screen.
    Q_PROPERTY(bool popup READ popup WRITE setPopup NOTIFY popupChanged)
    // When the background program last ran and what it found.
    Q_PROPERTY(QString lastCheck READ lastCheck NOTIFY lastCheckChanged)
public:
    explicit BackgroundTimer(QObject *parent = 0);
    int minutes() const;
    void setMinutes(int minutes);
    bool popup() const;
    void setPopup(bool on);
    QString lastCheck() const;
    // Reads lastCheck again: the background program writes it.
    Q_INVOKABLE void reload();
    // Starts the background program right away, with a test notification and,
    // if turned on, a test pop-up ten seconds later.
    Q_INVOKABLE void tryNow();

public slots:
    // Registers the timer unless it is known to work or was registered just now.
    // Only works while the app is in the foreground: the system refuses the
    // requests of others with "bad request".
    void ensure();
    void apply();

signals:
    void minutesChanged();
    void popupChanged();
    void lastCheckChanged();
    void message(const QString &line);

private slots:
    void onDeregistered();
    void registerTimer();
    void onRegistered();
    void onTried();

private:
    bb::system::InvokeManager *m_invoke;
    QSettings m_settings;
    bool m_running;
    int m_attempt; // see registerTimer()
    QString m_refused; // what the system said to the earlier attempts
    bool m_again; // the interval was changed while a request was running
};

#endif
