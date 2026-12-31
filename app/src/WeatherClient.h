// SPDX-License-Identifier: MIT
#ifndef WEATHERCLIENT_H
#define WEATHERCLIENT_H

#include "TlsHttp.h"

#include <QFutureWatcher>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QDateTime>
#include <QtLocationSubset/QGeoPositionInfoSource>
#include <QtLocationSubset/QGeoPositionInfo>
using QtMobilitySubset::QGeoPositionInfo;
using QtMobilitySubset::QGeoPositionInfoSource;
#include <QVariantList>
#include <QVariantMap>

// Weather from Open-Meteo (free, no key): place search, saved places,
// current conditions, next 24 hours and 7 days. Plain HTTPS via TlsHttp.
class WeatherClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool hasPlace READ hasPlace NOTIFY placesChanged)
    Q_PROPERTY(QString placeName READ placeName NOTIFY placesChanged)
    // Saved places: { name, detail, current (bool) }
    Q_PROPERTY(QVariantList places READ places NOTIFY placesChanged)
    // Search results: { name, detail }
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
    // { temp, feels, text, icon, humidity, wind, precip, updated }
    Q_PROPERTY(QVariantMap current READ current NOTIFY forecastChanged)
    // Each: { time, temp, icon, precip }
    Q_PROPERTY(QVariantList hourly READ hourly NOTIFY forecastChanged)
    // Each: { day, max, min, icon, text, precip, sun }
    Q_PROPERTY(QVariantList daily READ daily NOTIFY forecastChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logChanged)
    // "My location" (phone position) as the first place.
    Q_PROPERTY(bool useLocation READ useLocation WRITE setUseLocation NOTIFY placesChanged)
    // Why "My location" has no new position; empty when it has one.
    Q_PROPERTY(QString locationNote READ locationNote NOTIFY locationNoteChanged)
    Q_PROPERTY(int placeIndex READ placeIndex NOTIFY placesChanged)
    Q_PROPERTY(int placeCount READ placeCount NOTIFY placesChanged)
    Q_PROPERTY(bool imperial READ imperial WRITE setImperial NOTIFY unitsChanged)

public:
    explicit WeatherClient(QObject *parent = 0);

    bool busy() const { return m_forecastJob != 0 || m_searchJob != 0; }
    QString status() const { return m_status; }
    bool hasPlace() const { return m_currentPlace >= 0 && m_currentPlace < m_places.size(); }
    QString placeName() const;
    QVariantList places() const;
    QVariantList searchResults() const;
    QVariantMap current() const { return m_current; }
    QVariantList hourly() const { return m_hourly; }
    QVariantList daily() const { return m_daily; }
    QString logText() const { return m_log.join("\n"); }
    bool useLocation() const;
    void setUseLocation(bool on);
    QString locationNote() const { return m_locationNote; }
    int placeIndex() const { return m_currentPlace; }
    int placeCount() const { return m_places.size(); }
    bool imperial() const { return m_imperial; }
    void setImperial(bool on);

    Q_INVOKABLE void search(const QString &name);
    Q_INVOKABLE void addSearchResult(int index);
    Q_INVOKABLE void selectPlace(int index);
    Q_INVOKABLE void removePlace(int index);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool copyLog();
    // Swipe: +1 next place, -1 previous place (wraps around).
    Q_INVOKABLE void stepPlace(int dir);
    Q_INVOKABLE QString shareText() const;

Q_SIGNALS:
    void busyChanged();
    void statusChanged();
    void placesChanged();
    void searchChanged();
    void forecastChanged();
    void logChanged();
    void unitsChanged();
    void locationNoteChanged();
    // The selected place, for the warnings. timezone is empty until a forecast or search told it.
    void placeShown(double lat, double lon, const QString &timezone, const QString &name); // no name for My location
    void placeUnknown(); // no place, or My location without a position

public Q_SLOTS:
    void log(const QString &line);
    void announcePlace(); // emits placeShown or placeUnknown

private Q_SLOTS:
    void onNetworkPosition();
    void onWifiRetry();
    void onSearchDone();
    void onForecastDone();
    void onPosition(const QGeoPositionInfo &info);
    void onPositionTimeout();

private:
    struct Job {
        std::string host, path, body; // a body makes it a POST
        TlsHttpResult result;
        int seq;
    };
    static void runJob(Job *job);
    Job *startJob(const QString &host, const QString &path, QFutureWatcher<void> *watcher);

    void setStatus(const QString &s);
    void savePlaces();
    void handOverPlaces(); // to the background program
    bool parseForecast(const QByteArray &json, QString *error);
    bool isGps(int index) const;
    void startForecast();
    void locate();
    void locateByWifi();
    bool knownWifiPosition(double *lat, double *lon);
    void rememberWifi(double lat, double lon);
    bool allowNetworkPosition();
    void gotPosition(double lat, double lon, int accuracy);
    void noPosition();
    void setLocationNote(const QString &note);
    void clearForecast();

    QSettings m_settings;
    QString m_watchLine; // last logged
    QVariantList m_places;          // { name, detail, lat, lon }
    int m_currentPlace;
    QVariantList m_results;         // { name, detail, lat, lon }
    QVariantMap m_current;
    QVariantList m_hourly;
    QVariantList m_daily;
    QString m_status;
    QStringList m_log;
    Job *m_searchJob;
    Job *m_forecastJob;
    int m_seq;
    QFutureWatcher<void> m_searchWatcher;
    QFutureWatcher<void> m_forecastWatcher;
    QTimer m_autoRefresh;
    QGeoPositionInfoSource *m_gps;
    bool m_locating, m_waitGps, m_waitNet; // m_locating = at least one source may still answer
    Job *m_posJob;
    QFutureWatcher<void> m_posWatcher;
    bool m_gpsLong;      // the 5-minute GPS request after the first 45 seconds is running
    QTimer m_wifiRetry;  // re-reads the Wi-Fi list while locating
    int m_wifiTries;
    int m_wifiSeen;      // networks in the last list, for the log
    int m_wifiSent;      // networks in the last lookup of this attempt, 0 = none yet
    bool m_forecastAgain; // the position changed while a forecast was loading
    QString m_locationNote, m_gpsReason, m_wifiReason;
    QDateTime m_lastFix;
    bool m_imperial;
};

#endif
