// SPDX-License-Identifier: MIT
#ifndef ALERTCLIENT_H
#define ALERTCLIENT_H

#include "AlertParser.h"

#include <QDateTime>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

// Official warnings for Hungarian places from HungaroMet's open data server (no key).
// Their terms ask for the texts to be shown unmodified and the source to be named.
class AlertClient : public QObject
{
    Q_OBJECT
    // The shown place is in Hungary, so warnings exist for it.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // -1 no bar, 0 neutral bar (unknown level or check failed), 1 yellow, 2 orange, 3 red
    // Why there are no warnings to show; empty when available.
    Q_PROPERTY(QString reason READ reason NOTIFY changed)
    Q_PROPERTY(int level READ level NOTIFY changed)
    Q_PROPERTY(QString barText READ barText NOTIFY changed)
    // Page: { title, body, level }
    Q_PROPERTY(QVariantList sections READ sections NOTIFY changed)
    Q_PROPERTY(QString areaText READ areaText NOTIFY changed)
    Q_PROPERTY(QString checkedText READ checkedText NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)

public:
    explicit AlertClient(QObject *parent = 0);

    bool available() const { return m_district > 0; }
    QString reason() const { return m_reason; }
    int level() const { return m_level; }
    QString barText() const { return m_barText; }
    QVariantList sections() const { return m_sections; }
    QString areaText() const { return m_areaText; }
    QString checkedText() const { return m_checkedText; }
    bool busy() const { return m_job != 0; }

    Q_INVOKABLE void refresh();

public Q_SLOTS:
    void setPlace(double lat, double lon, const QString &timezone);
    void clearPlace();

Q_SIGNALS:
    void changed();
    void logLine(const QString &line);

private Q_SLOTS:
    void onDone();
    void onTimer();

private:
    enum { Now, Today, Tomorrow, Text, FeedCount };
    struct Feed {
        std::string file;  // newest file name on the server
        std::string body;  // its unpacked content; empty = not fetched again (file unchanged)
        std::string error;
    };
    struct Job {
        Feed feeds[FeedCount]; // in: file names already known
    };
    static void runJob(Job *job);
    void evaluate();

    int m_district, m_county; // area codes; 0 = not in Hungary or no place yet
    int m_level;
    QString m_reason, m_barText, m_areaText, m_checkedText;
    QVariantList m_sections;
    std::string m_files[FeedCount];
    AlertDoc m_docs[Text];
    QString m_text;
    QDateTime m_lastOk[FeedCount], m_lastTry;
    Job *m_job;
    QFutureWatcher<void> m_watcher;
    QTimer m_timer;
};

#endif
