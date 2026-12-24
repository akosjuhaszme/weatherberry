// SPDX-License-Identifier: MIT
#ifndef ALERTCLIENT_H
#define ALERTCLIENT_H

#include "AlertParser.h"
#include "MeteoAlarm.h"

#include <QByteArray>
#include <QDateTime>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <map>

// Official warnings, no key needed. Hungarian places: HungaroMet's open data server; their terms
// ask for the texts to be shown unmodified and the source to be named. Other European places:
// MeteoAlarm's feeds; their terms ask for the original text, the national service's name, the time
// of issue, a link, a fixed disclaimer and a delay under ten minutes.
class AlertClient : public QObject
{
    Q_OBJECT
    // One of the two sources covers the shown place.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool meteoAlarm READ meteoAlarm NOTIFY changed) // the source is MeteoAlarm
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

    bool available() const { return m_district > 0 || m_country != 0; }
    bool meteoAlarm() const { return m_country != 0; }
    QString reason() const { return m_reason; }
    int level() const { return m_level; }
    QString barText() const { return m_barText; }
    QVariantList sections() const { return m_sections; }
    QString areaText() const { return m_areaText; }
    QString checkedText() const { return m_checkedText; }
    bool busy() const { return m_job != 0; }

    Q_INVOKABLE void refresh();

public Q_SLOTS:
    // name: as Open-Meteo knows the place; empty for My location.
    void setPlace(double lat, double lon, const QString &timezone, const QString &name);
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
    typedef std::map<std::string, MaCap> Caps; // by address; a warning never changes under its address
    struct Job {
        Feed feeds[FeedCount]; // in: file names already known
        // MeteoAlarm only (country != 0)
        const MaCountry *country;
        QDateTime started;
        double lat, lon;
        QString name;
        bool haveAdmins;     // in and out: the place's administrative areas are known
        QStringList admins;  // levels 1 to 4
        MaFeed feed;         // in: the last one, so an unchanged large file is not read again
        size_t feedSize;
        bool feedKept;       // out: unchanged
        std::string error, detailError;
        Caps caps;           // in: known, out: with the new ones
        bool more;           // out: not all the outlines were read yet
        Job() : country(0), lat(0), lon(0), haveAdmins(false), feedSize(0), feedKept(false), more(false) {}
    };
    static void runJob(Job *job);
    static void runMeteoAlarm(Job *job);
    static void findAdmins(Job *job);
    void doneMeteoAlarm(const Job &job);
    void evaluate();
    void evaluateMeteoAlarm();

    int m_district, m_county; // area codes; 0 = not in Hungary or no place yet
    int m_level;
    QString m_reason, m_barText, m_areaText, m_checkedText;
    QVariantList m_sections;
    std::string m_files[FeedCount];
    AlertDoc m_docs[Text];
    QString m_text;
    QDateTime m_lastOk[FeedCount], m_lastTry;
    const MaCountry *m_country; // 0 = the place is not covered by MeteoAlarm, or it is in Hungary
    double m_lat, m_lon;
    QString m_name;
    bool m_haveAdmins;
    QStringList m_admins;
    MaFeed m_feed;
    size_t m_feedSize;
    Caps m_caps;
    bool m_more;
    QDateTime m_feedOk;
    Job *m_job;
    QFutureWatcher<void> m_watcher;
    QTimer m_timer;
};

#endif
