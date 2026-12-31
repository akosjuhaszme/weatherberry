// SPDX-License-Identifier: MIT
#include "WeatherClient.h"
#include "WatchList.h"

#include <QRegExp>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QTime>
#include <QUrl>
#include <QtCore/QtConcurrentRun>
#include <bb/data/JsonDataAccess>
#include <bb/system/Clipboard>
#include <string.h>
#include <wifi/wifi_service.h>

static const char *kForecastHost = "api.open-meteo.com";
static const char *kGeoHost = "geocoding-api.open-meteo.com";
static const char *kPositionHost = "api.beacondb.net";
static const char *kCaFile = "app/native/assets/cacert.pem";

static std::string toStd(const QByteArray &b) { return std::string(b.constData(), b.size()); }
static QByteArray toQ(const std::string &s) { return QByteArray(s.data(), int(s.size())); }

// WMO weather interpretation codes (Open-Meteo docs) -> text and icon name.
static QString codeText(int c)
{
    switch (c) {
    case 0: return QObject::tr("Clear sky");
    case 1: return QObject::tr("Mainly clear");
    case 2: return QObject::tr("Partly cloudy");
    case 3: return QObject::tr("Overcast");
    case 45: return QObject::tr("Fog");
    case 48: return QObject::tr("Freezing fog");
    case 51: return QObject::tr("Light drizzle");
    case 53: return QObject::tr("Drizzle");
    case 55: return QObject::tr("Dense drizzle");
    case 56: case 57: return QObject::tr("Freezing drizzle");
    case 61: return QObject::tr("Light rain");
    case 63: return QObject::tr("Rain");
    case 65: return QObject::tr("Heavy rain");
    case 66: case 67: return QObject::tr("Freezing rain");
    case 71: return QObject::tr("Light snow");
    case 73: return QObject::tr("Snow");
    case 75: return QObject::tr("Heavy snow");
    case 77: return QObject::tr("Snow grains");
    case 80: return QObject::tr("Light showers");
    case 81: return QObject::tr("Showers");
    case 82: return QObject::tr("Violent showers");
    case 85: case 86: return QObject::tr("Snow showers");
    case 95: return QObject::tr("Thunderstorm");
    case 96: case 99: return QObject::tr("Thunderstorm with hail");
    default: return QObject::tr("Unknown (%1)").arg(c);
    }
}

static QString codeIcon(int c, bool day)
{
    if (c == 0 || c == 1)
        return day ? "sun" : "moon";
    if (c == 2)
        return day ? "partly" : "partly_night";
    if (c == 3)
        return "cloud";
    if (c == 45 || c == 48)
        return "fog";
    if ((c >= 71 && c <= 77) || c == 85 || c == 86)
        return "snow";
    if (c >= 95)
        return "storm";
    if (c >= 51)
        return "rain";
    return "cloud";
}

static QString compass(double deg)
{
    static const char *dirs[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    int i = int((deg + 22.5) / 45.0) % 8;
    if (i < 0)
        i += 8;
    return QString::fromLatin1(dirs[i]);
}

static QString num(const QVariant &v, int decimals = 0)
{
    const QString s = QString::number(v.toDouble(), 'f', decimals);
    // -0.4 rounds to "-0": drop the sign when only zeros are left.
    return s.startsWith('-') && s.toDouble() == 0 ? s.mid(1) : s;
}

WeatherClient::WeatherClient(QObject *parent)
    : QObject(parent)
    , m_currentPlace(-1)
    , m_searchJob(0)
    , m_forecastJob(0)
    , m_seq(0)
    , m_gps(0)
    , m_locating(false)
    , m_waitGps(false)
    , m_waitNet(false)
    , m_posJob(0)
    , m_gpsLong(false)
    , m_wifiTries(0)
    , m_wifiSeen(-1)
    , m_wifiSent(0)
    , m_forecastAgain(false)
    , m_imperial(false)
{
    connect(&m_searchWatcher, SIGNAL(finished()), this, SLOT(onSearchDone()));
    connect(&m_forecastWatcher, SIGNAL(finished()), this, SLOT(onForecastDone()));
    connect(&m_posWatcher, SIGNAL(finished()), this, SLOT(onNetworkPosition()));
    connect(&m_wifiRetry, SIGNAL(timeout()), this, SLOT(onWifiRetry()));
    connect(this, SIGNAL(placesChanged()), this, SLOT(announcePlace()));
    connect(&m_autoRefresh, SIGNAL(timeout()), this, SLOT(refresh()));
    m_autoRefresh.start(30 * 60 * 1000);

    log(QString("WeatherBerry %1 started").arg(QCoreApplication::applicationVersion()));
    m_places = m_settings.value("places").toList();
    m_imperial = m_settings.value("units/imperial", false).toBool();
    m_currentPlace = m_settings.value("currentPlace", m_places.isEmpty() ? -1 : 0).toInt();
    if (m_currentPlace >= m_places.size())
        m_currentPlace = m_places.isEmpty() ? -1 : 0;
    // Last time My location had no position and the next place was shown instead: try again.
    if (m_settings.value("gpsFallback").toBool() && isGps(0))
        m_currentPlace = 0;

    handOverPlaces();

    // Show the last forecast at once (also offline), then refresh.
    const QByteArray cached = m_settings.value("cache/json").toByteArray();
    if (!cached.isEmpty() && m_settings.value("cache/place").toInt() == m_currentPlace) {
        QString err;
        parseForecast(cached, &err);
    }
    if (hasPlace())
        refresh();
}

void WeatherClient::log(const QString &line)
{
    m_log.prepend(QTime::currentTime().toString("hh:mm:ss") + " " + line);
    while (m_log.size() > 300)
        m_log.removeLast();
    emit logChanged();
}

bool WeatherClient::copyLog()
{
    bb::system::Clipboard clipboard;
    clipboard.clear();
    return clipboard.insert("text/plain", logText().toUtf8());
}

void WeatherClient::setStatus(const QString &s)
{
    if (!s.isEmpty() && s != m_status)
        log("status: " + s);
    m_status = s;
    emit statusChanged();
}

QString WeatherClient::placeName() const
{
    if (!hasPlace())
        return tr("WeatherBerry");
    return m_places.at(m_currentPlace).toMap().value("name").toString();
}

QVariantList WeatherClient::places() const
{
    QVariantList out;
    for (int i = 0; i < m_places.size(); ++i) {
        const QVariantMap p = m_places.at(i).toMap();
        QVariantMap item;
        item["name"] = p.value("name");
        item["detail"] = p.value("detail");
        item["current"] = i == m_currentPlace;
        out << item;
    }
    return out;
}

QVariantList WeatherClient::searchResults() const
{
    QVariantList out;
    for (int i = 0; i < m_results.size(); ++i) {
        const QVariantMap p = m_results.at(i).toMap();
        QVariantMap item;
        item["name"] = p.value("name");
        item["detail"] = p.value("detail");
        out << item;
    }
    return out;
}

void WeatherClient::runJob(Job *job)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.4 (BlackBerry 10)");
    headers.push_back("Accept: application/json");
    if (!job->body.empty())
        headers.push_back("Content-Type: application/json");
    job->result = tlsHttpRequest(job->body.empty() ? "GET" : "POST", job->host, std::string(), job->path, headers, job->body,
                                 kCaFile, std::string(), std::string(), std::string(), 30000);
}

WeatherClient::Job *WeatherClient::startJob(const QString &host, const QString &path, QFutureWatcher<void> *watcher)
{
    Job *job = new Job;
    job->host = toStd(host.toLatin1());
    job->path = toStd(path.toLatin1());
    job->seq = ++m_seq;
    // The log is made to be sent to others: no coordinates in it.
    QString shown = path;
    shown.replace(QRegExp("(latitude|longitude)=[-0-9.]+"), "\\1=...");
    shown.replace(QRegExp("name=[^&]*"), "name=..."); // what was searched for
    log(QString("GET %1%2").arg(host, shown.left(160)));
    watcher->setFuture(QtConcurrent::run(&WeatherClient::runJob, job));
    emit busyChanged();
    return job;
}

void WeatherClient::search(const QString &name)
{
    const QString q = name.trimmed();
    if (q.size() < 2 || m_searchJob)
        return;
    const QString path = "/v1/search?count=10&format=json&language=en&name="
        + QString::fromLatin1(QUrl::toPercentEncoding(q));
    setStatus(tr("Searching…"));
    m_searchJob = startJob(kGeoHost, path, &m_searchWatcher);
}

void WeatherClient::onSearchDone()
{
    Job *job = m_searchJob;
    m_searchJob = 0;
    emit busyChanged();
    if (!job)
        return;
    const TlsHttpResult r = job->result;
    delete job;
    m_results.clear();
    if (!r.error.empty() || r.status != 200) {
        setStatus(r.error.empty() ? tr("Search failed (HTTP %1).").arg(r.status) : QString::fromUtf8(r.error.c_str()));
        emit searchChanged();
        return;
    }
    bb::data::JsonDataAccess jda;
    const QVariantMap root = jda.loadFromBuffer(toQ(r.body)).toMap();
    const QVariantList list = root.value("results").toList();
    for (int i = 0; i < list.size(); ++i) {
        const QVariantMap m = list.at(i).toMap();
        // Villages can share a city's local name ("München" lists the city as "Munich"), so say which is which.
        const int people = m.value("population").toInt();
        const QString admin1 = m.value("admin1").toString();
        const QString district = m.value("admin3").toString().isEmpty() ? m.value("admin2").toString() : m.value("admin3").toString();
        QStringList detail;
        if (people < 100000 && !district.isEmpty() && district != admin1 && district != m.value("name").toString())
            detail << district;
        if (!m.value("admin1").toString().isEmpty())
            detail << m.value("admin1").toString();
        if (!m.value("country").toString().isEmpty())
            detail << m.value("country").toString();
        QVariantMap p;
        p["name"] = m.value("name").toString();
        p["detail"] = detail.join(", ");
        p["people"] = people >= 1000 ? tr("%1 people").arg(QLocale(QLocale::English).toString(people)) : tr("small place");
        p["lat"] = m.value("latitude").toDouble();
        p["lon"] = m.value("longitude").toDouble();
        p["tz"] = m.value("timezone").toString();
        m_results << p;
    }
    log(QString("search: %1 results").arg(m_results.size()));
    setStatus(m_results.isEmpty() ? tr("No place found.") : QString());
    emit searchChanged();
}

void WeatherClient::savePlaces()
{
    m_settings.setValue("places", m_places);
    m_settings.setValue("currentPlace", m_currentPlace);
    m_settings.sync();
    handOverPlaces();
}

// Reads the file back like the background program does, so that the log shows what that will see.
void WeatherClient::handOverPlaces()
{
    saveWatchList(m_places, m_currentPlace);
    const WatchedPlace place = watchedPlace();
    const QString line = place.district ? tr("background check watches: \"%1\"").arg(place.name)
                                        : tr("background check watches nothing: %1").arg(place.why);
    if (line != m_watchLine)
        log(line);
    m_watchLine = line;
}

void WeatherClient::addSearchResult(int index)
{
    if (index < 0 || index >= m_results.size())
        return;
    m_places << m_results.at(index);
    m_currentPlace = m_places.size() - 1;
    savePlaces();
    m_results.clear();
    emit searchChanged();
    emit placesChanged();
    m_current.clear();
    m_hourly.clear();
    m_daily.clear();
    emit forecastChanged();
    refresh();
}

void WeatherClient::selectPlace(int index)
{
    if (index < 0 || index >= m_places.size())
        return;
    m_settings.setValue("gpsFallback", false);
    if (index != m_currentPlace) {
        m_currentPlace = index;
        savePlaces();
        m_current.clear();
        m_hourly.clear();
        m_daily.clear();
        emit forecastChanged();
        emit placesChanged();
    }
    refresh();
}

void WeatherClient::removePlace(int index)
{
    if (index < 0 || index >= m_places.size())
        return;
    m_places.removeAt(index);
    if (m_currentPlace == index) {
        m_currentPlace = m_places.isEmpty() ? -1 : 0;
        m_current.clear();
        m_hourly.clear();
        m_daily.clear();
        emit forecastChanged();
        if (hasPlace())
            refresh();
    } else if (m_currentPlace > index) {
        --m_currentPlace;
    }
    savePlaces();
    emit placesChanged();
}

void WeatherClient::refresh()
{
    if (!hasPlace() || m_forecastJob)
        return;
    if (isGps(m_currentPlace)) {
        if (m_locating) { // back on My location while it is still being looked for
            if (m_places.at(m_currentPlace).toMap().contains("lat"))
                startForecast();
            setStatus(tr("Finding your position…"));
            return;
        }
        const bool fresh = m_lastFix.isValid() && m_lastFix.secsTo(QDateTime::currentDateTime()) < 10 * 60;
        if (!fresh) {
            locate();
            return;
        }
    }
    startForecast();
}

void WeatherClient::startForecast()
{
    if (!hasPlace() || m_forecastJob)
        return;
    const QVariantMap p = m_places.at(m_currentPlace).toMap();
    if (isGps(m_currentPlace) && !p.contains("lat")) {
        setStatus(tr("No position yet. Swipe to a saved place or try Refresh outdoors."));
        return;
    }
    QString path = QString("/v1/forecast?latitude=%1&longitude=%2"
                                 "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,"
                                 "precipitation,weather_code,wind_speed_10m,wind_direction_10m"
                                 "&hourly=temperature_2m,apparent_temperature,weather_code,precipitation_probability,is_day"
                                 "&daily=weather_code,temperature_2m_max,temperature_2m_min,"
                                 "precipitation_probability_max,precipitation_sum,sunrise,sunset,wind_speed_10m_max"
                                 "&timezone=auto&forecast_days=7")
                             .arg(p.value("lat").toDouble(), 0, 'f', 4)
                             .arg(p.value("lon").toDouble(), 0, 'f', 4);
    if (m_imperial)
        path += "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch";
    setStatus(m_current.isEmpty() ? tr("Loading the forecast…") : QString());
    m_forecastJob = startJob(kForecastHost, path, &m_forecastWatcher);
    m_forecastJob->seq = m_currentPlace;
}

// ---- Phone position ----

bool WeatherClient::isGps(int index) const
{
    return index >= 0 && index < m_places.size() && m_places.at(index).toMap().value("gps").toBool();
}

bool WeatherClient::useLocation() const
{
    return isGps(0);
}

void WeatherClient::setUseLocation(bool on)
{
    if (on == useLocation())
        return;
    if (on) {
        QVariantMap p;
        p["name"] = tr("My location");
        p["detail"] = tr("Phone position");
        p["gps"] = true;
        m_places.prepend(p);
        m_currentPlace = 0;
        m_lastFix = QDateTime();
        log("location: on");
    } else {
        m_places.removeAt(0);
        m_currentPlace = m_places.isEmpty() ? -1 : (m_currentPlace > 0 ? m_currentPlace - 1 : 0);
        log("location: off");
        setLocationNote(QString());
    }
    savePlaces();
    clearForecast();
    emit placesChanged();
    if (hasPlace())
        refresh();
}

void WeatherClient::locate()
{
    if (!m_gps) {
        m_gps = QGeoPositionInfoSource::createDefaultSource(this);
        if (m_gps) {
            m_gps->setPreferredPositioningMethods(QGeoPositionInfoSource::AllPositioningMethods);
            connect(m_gps, SIGNAL(positionUpdated(const QGeoPositionInfo &)), this, SLOT(onPosition(const QGeoPositionInfo &)));
            connect(m_gps, SIGNAL(updateTimeout()), this, SLOT(onPositionTimeout()));
        }
    }
    m_waitGps = m_gps != 0 && !m_gpsLong; // a long request is answered whenever it is ready
    m_gpsReason = tr("no GPS signal");
    m_wifiReason.clear();
    if (!m_gps) {
        log("location: no position source (permission?)");
        m_gpsReason = tr("WeatherBerry may not use the location (check the app permissions)");
    } else if (!m_gps->property("locationServicesEnabled").toBool()) {
        log("location: location services look disabled in the phone settings");
        m_gpsReason = tr("location services look switched off in the phone settings");
    }
    m_locating = true;
    double lat, lon;
    if (knownWifiPosition(&lat, &lon)) {
        log("location: this Wi-Fi is known from an earlier GPS fix");
        gotPosition(lat, lon, 300);
        if (m_gps && !m_gpsLong)
            m_gps->requestUpdate(45000); // in case the router has moved
        return;
    }
    m_wifiTries = 0;
    m_wifiSeen = -1;
    m_wifiSent = 0;
    m_waitNet = true;
    locateByWifi();
    m_wifiRetry.start(5000);
    // Meanwhile show the weather for the last known position.
    if (m_places.at(m_currentPlace).toMap().contains("lat"))
        startForecast();
    emit busyChanged();
    setStatus(tr("Finding your position…"));
    if (m_waitGps) {
        log("location: requesting a fix");
        m_gps->requestUpdate(45000);
    }
}

// BB10 has no call to start a Wi-Fi scan: apps can only read the system's latest list, and
// while connected the system scans rarely. So keep looking until the GPS gives up as well.
void WeatherClient::onWifiRetry()
{
    if (!m_locating) {
        m_wifiRetry.stop();
        return;
    }
    if (m_posJob)
        return;
    if (++m_wifiTries < 8) {
        locateByWifi();
        return;
    }
    m_wifiRetry.stop();
    m_waitNet = false;
    if (!m_waitGps)
        noPosition();
}

static QString connectedWifi()
{
    uint8_t mac[WIFI_BSSID_ADDR_LEN];
    memset(mac, 0, sizeof(mac));
    if (wifi_station_connection_get_bssid(mac) != WIFI_SUCCESS || (mac[0] & 0x02))
        return QString(); // a locally set address is often a phone hotspot, which moves
    const QString hex = QString::fromLatin1(QByteArray((const char *)mac, 6).toHex());
    return hex == "000000000000" ? QString() : hex;
}

// Where the connected Wi-Fi is, learned from a GPS fix made on it. Kept on the phone only.
bool WeatherClient::knownWifiPosition(double *lat, double *lon)
{
    const QString id = connectedWifi();
    const QStringList at = id.isEmpty() ? QStringList()
                                        : m_settings.value("knownWifi").toMap().value(id).toString().split(' ');
    if (at.size() != 2)
        return false;
    *lat = at.at(0).toDouble();
    *lon = at.at(1).toDouble();
    return true;
}

void WeatherClient::rememberWifi(double lat, double lon)
{
    const QString id = connectedWifi();
    if (id.isEmpty()) {
        log("location: position not kept: no Wi-Fi connected, or its address is a changing one");
        return;
    }
    QVariantMap known = m_settings.value("knownWifi").toMap();
    if (known.size() >= 100 && !known.contains(id))
        known.erase(known.begin());
    known[id] = QString("%1 %2").arg(lat, 0, 'f', 4).arg(lon, 0, 'f', 4);
    m_settings.setValue("knownWifi", known);
    log("location: remembered the position of this Wi-Fi");
}

// Indoors there is no GPS, and BB10's own network positioning no longer works. beaconDB
// (free, no key) knows many Wi-Fi access points; a rough position is enough for weather.
void WeatherClient::locateByWifi()
{
    if (m_posJob)
        return; // still running from the last attempt
    QStringList points, local;
    wifi_scan_results_t *results = 0;
    wifi_scan_report_t report;
    int count = 0;
    const int rc = wifi_get_scan_results(&results, &report, &count);
    if (rc != WIFI_SUCCESS || !results) {
        if (m_wifiTries == 0)
            log(QString("location: Wi-Fi list not readable (code %1)").arg(rc));
        m_wifiReason = tr("the list of nearby Wi-Fi networks cannot be read (is Wi-Fi on, and allowed for WeatherBerry?)");
    } else {
        for (int i = 1; i <= count && points.size() < 15; ++i) {
            uint8_t mac[WIFI_BSSID_ADDR_LEN];
            char ssid[WIFI_MAX_SSID_BUFFER_LEN] = { 0 };
            int level = -100;
            if (wifi_get_scan_result_bssid(results, i, mac) != WIFI_SUCCESS)
                continue;
            if (wifi_get_scan_result_ssid(results, i, ssid) == WIFI_SUCCESS && QByteArray(ssid).endsWith("_nomap"))
                continue; // the owner opted out of positioning
            wifi_get_scan_result_signal_level(results, i, &level);
            QStringList hex;
            for (int b = 0; b < 6; ++b)
                hex << QString("%1").arg(int(mac[b]), 2, 16, QLatin1Char('0'));
            // Locally set addresses are phone hotspots, but also second networks of home routers:
            // use them only when there are too few others.
            (mac[0] & 0x02 ? local : points) << QString("{\"macAddress\":\"%1\",\"signalStrength\":%2}").arg(hex.join(":")).arg(level);
        }
        wifi_free_scan_results(results);
    }
    const int usable = points.size(), localCount = local.size();
    while (points.size() < 5 && !local.isEmpty())
        points << local.takeFirst();
    if (rc == WIFI_SUCCESS && points.size() != m_wifiSeen)
        log(QString("location: %1 Wi-Fi networks seen, %2 usable, %3 with a local address")
                .arg(count).arg(usable).arg(localCount));
    m_wifiSeen = points.size();
    if (points.size() < 2) { // beaconDB needs at least two
        if (rc == WIFI_SUCCESS && m_wifiSent == 0)
            m_wifiReason = tr("the phone lists too few Wi-Fi networks (%1, at least 2 needed)").arg(points.size());
        return;
    }
    if (points.size() <= m_wifiSent)
        return; // nothing new since the last lookup
    if (!allowNetworkPosition()) {
        log("location: daily limit of Wi-Fi lookups reached");
        m_wifiReason = tr("the daily limit of Wi-Fi lookups is reached");
        return;
    }
    const QString body = "{\"considerIp\":false,\"fallbacks\":{\"ipf\":false,\"lacf\":false},\"wifiAccessPoints\":["
        + points.join(",") + "]}";
    m_wifiSent = points.size();
    m_posJob = new Job;
    m_posJob->host = kPositionHost;
    m_posJob->path = "/v1/geolocate";
    m_posJob->body = toStd(body.toLatin1());
    m_posJob->seq = 0;
    m_posWatcher.setFuture(QtConcurrent::run(&WeatherClient::runJob, m_posJob));
}

// beaconDB is run by volunteers: at most 50 lookups a day.
bool WeatherClient::allowNetworkPosition()
{
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    const int used = m_settings.value("beacondb/day").toString() == today ? m_settings.value("beacondb/count").toInt() : 0;
    if (used >= 50)
        return false;
    m_settings.setValue("beacondb/day", today);
    m_settings.setValue("beacondb/count", used + 1);
    return true;
}

void WeatherClient::onNetworkPosition()
{
    Job *job = m_posJob;
    m_posJob = 0;
    if (!job)
        return;
    const TlsHttpResult r = job->result;
    delete job;
    if (!m_locating)
        return; // the GPS was faster
    bb::data::JsonDataAccess jda;
    const QVariantMap root = jda.loadFromBuffer(toQ(r.body)).toMap();
    const QVariantMap at = root.value("location").toMap();
    if (r.error.empty() && r.status == 200 && at.contains("lat") && at.contains("lng")) {
        log("location: found by Wi-Fi (beaconDB)");
        gotPosition(at.value("lat").toDouble(), at.value("lng").toDouble(), int(root.value("accuracy").toDouble()));
        return;
    }
    log(r.error.empty() ? QString("location: beaconDB has no answer (HTTP %1)").arg(r.status)
                        : "location: beaconDB: " + QString::fromUtf8(r.error.c_str()));
    if (r.error.empty() && r.status == 404)
        m_wifiReason = tr("the Wi-Fi networks here are not in the free beaconDB database");
    else
        m_wifiReason = tr("the Wi-Fi lookup failed (%1)")
                           .arg(r.error.empty() ? QString("HTTP %1").arg(r.status) : QString::fromUtf8(r.error.c_str()));
    // onWifiRetry goes on: a later list may hold more networks.
}

void WeatherClient::onPosition(const QGeoPositionInfo &info)
{
    // Also taken after the search ended: a real fix is better than any guess.
    if (!info.coordinate().isValid()) {
        onPositionTimeout();
        return;
    }
    m_gpsLong = false;
    const int acc = info.hasAttribute(QGeoPositionInfo::HorizontalAccuracy)
        ? int(info.attribute(QGeoPositionInfo::HorizontalAccuracy)) : -1;
    if (acc > 0 && acc <= 500)
        rememberWifi(info.coordinate().latitude(), info.coordinate().longitude());
    gotPosition(info.coordinate().latitude(), info.coordinate().longitude(), acc);
}

void WeatherClient::gotPosition(double lat, double lon, int acc)
{
    if (!useLocation() && !m_locating)
        return;
    m_locating = false;
    m_waitGps = false;
    m_waitNet = false;
    m_wifiRetry.stop();
    emit busyChanged();
    log(QString("location: fix, accuracy %1 m").arg(acc)); // no coordinates in the log
    m_lastFix = QDateTime::currentDateTime();
    if (useLocation()) {
        QVariantMap p = m_places.at(0).toMap();
        p["lat"] = lat;
        p["lon"] = lon;
        p.remove("tz"); // it may be another country now; the forecast tells
        p["detail"] = acc > 0 ? tr("Phone position (±%1 m)").arg(acc) : tr("Phone position");
        m_places[0] = p;
        if (m_settings.value("gpsFallback").toBool()) { // another place was only standing in
            m_settings.setValue("gpsFallback", false);
            if (m_currentPlace != 0) {
                m_currentPlace = 0;
                clearForecast();
            }
        }
        savePlaces();
        emit placesChanged();
    }
    setLocationNote(QString());
    if (!isGps(m_currentPlace))
        return;
    setStatus(QString());
    if (m_forecastJob)
        m_forecastAgain = true; // it is loading for the old position
    else
        startForecast();
}

void WeatherClient::onPositionTimeout()
{
    if (m_gpsLong) {
        m_gpsLong = false;
        log("location: no GPS fix in 5 more minutes");
        if (!m_locating && !m_locationNote.isEmpty())
            setLocationNote(tr("My location not found: no GPS signal. Try Refresh outdoors, with this app open."));
        return;
    }
    if (!m_locating)
        return;
    log("location: no GPS fix, listening for 5 more minutes");
    m_waitGps = false;
    // Without a SIM the GPS gets no help from the network: a first fix can take minutes.
    m_gpsLong = true;
    m_gps->requestUpdate(5 * 60 * 1000);
    if (!m_waitNet)
        noPosition();
}

// Neither the GPS nor the Wi-Fi lookup gave a position.
void WeatherClient::noPosition()
{
    m_locating = false;
    m_wifiRetry.stop();
    emit busyChanged();
    if (!useLocation())
        return;
    const QString why = m_wifiReason.isEmpty() ? m_gpsReason : m_gpsReason + "; " + m_wifiReason;
    const QString more = m_gpsLong ? " " + tr("Still listening for the GPS for 5 minutes: keep the app open.") : QString();
    log("location: no position: " + why);
    const bool known = m_places.at(0).toMap().contains("lat");
    if (!isGps(m_currentPlace)) {
        setLocationNote(tr("My location not found: %1.").arg(why) + more);
    } else if (known) {
        setLocationNote(tr("My location not found: %1. Showing the last known position.").arg(why) + more);
        setStatus(QString());
        if (m_current.isEmpty())
            startForecast();
    } else if (m_places.size() > 1) {
        setLocationNote(tr("My location not found: %1. Showing your next saved place.").arg(why) + more);
        stepPlace(1);
        m_settings.setValue("gpsFallback", true);
    } else {
        setLocationNote(tr("My location not found: %1. Try Refresh, or add a place.").arg(why) + more);
        setStatus(QString());
    }
}

void WeatherClient::setLocationNote(const QString &note)
{
    m_locationNote = note;
    emit locationNoteChanged();
}

void WeatherClient::stepPlace(int dir)
{
    if (m_places.size() < 2)
        return;
    const int n = m_places.size();
    selectPlace(((m_currentPlace + dir) % n + n) % n);
}

void WeatherClient::clearForecast()
{
    m_current.clear();
    m_hourly.clear();
    m_daily.clear();
    emit forecastChanged();
}

void WeatherClient::setImperial(bool on)
{
    if (on == m_imperial)
        return;
    m_imperial = on;
    m_settings.setValue("units/imperial", on);
    m_settings.remove("cache/json");
    log(on ? "units: imperial" : "units: metric");
    emit unitsChanged();
    clearForecast();
    refresh();
}

void WeatherClient::onForecastDone()
{
    Job *job = m_forecastJob;
    m_forecastJob = 0;
    emit busyChanged();
    if (!job)
        return;
    const TlsHttpResult r = job->result;
    const int place = job->seq;
    delete job;
    if (place != m_currentPlace) {
        m_forecastAgain = false;
        refresh(); // the place changed while loading
        return;
    }
    if (m_forecastAgain) {
        m_forecastAgain = false;
        startForecast();
        return;
    }
    if (!r.error.empty() || r.status != 200) {
        const QString err = r.error.empty() ? tr("Forecast failed (HTTP %1).").arg(r.status) : QString::fromUtf8(r.error.c_str());
        setStatus(m_current.isEmpty() ? err : tr("Could not update: %1").arg(err));
        return;
    }
    QString err;
    const QByteArray body = toQ(r.body);
    if (!parseForecast(body, &err)) {
        setStatus(err);
        return;
    }
    m_settings.setValue("cache/json", body);
    m_settings.setValue("cache/place", m_currentPlace);
    log(QString("forecast: %1 hours, %2 days").arg(m_hourly.size()).arg(m_daily.size()));
    setStatus(m_locating && isGps(place) ? tr("Finding your position…") : QString());
}

bool WeatherClient::parseForecast(const QByteArray &json, QString *error)
{
    bb::data::JsonDataAccess jda;
    const QVariantMap root = jda.loadFromBuffer(json).toMap();
    if (jda.hasError() || !root.contains("current")) {
        *error = root.value("reason").toString().isEmpty() ? tr("Unreadable answer from Open-Meteo.")
                                                           : root.value("reason").toString();
        return false;
    }
    const QVariantMap cur = root.value("current").toMap();
    const QString nowText = cur.value("time").toString(); // local time of the place, "yyyy-MM-ddThh:mm"
    const int code = cur.value("weather_code").toInt();
    const bool day = cur.value("is_day").toInt() != 0;
    m_current.clear();
    m_current["temp"] = num(cur.value("temperature_2m")) + "°";
    m_current["feels"] = tr("Feels like %1°").arg(num(cur.value("apparent_temperature")));
    m_current["text"] = codeText(code);
    m_current["tempValue"] = num(cur.value("temperature_2m"));
    m_current["unit"] = m_imperial ? "°F" : "°C";
    m_current["feelsValue"] = num(cur.value("apparent_temperature")) + "°";
    m_current["icon"] = codeIcon(code, day);
    m_current["humidity"] = tr("Humidity %1%").arg(num(cur.value("relative_humidity_2m")));
    m_current["wind"] = tr("Wind %1 %2 %3").arg(num(cur.value("wind_speed_10m")), m_imperial ? "mph" : "km/h")
                            .arg(compass(cur.value("wind_direction_10m").toDouble()));
    m_current["precip"] = m_imperial ? tr("Precipitation %1 in").arg(num(cur.value("precipitation"), 2))
                                     : tr("Precipitation %1 mm").arg(num(cur.value("precipitation"), 1));
    m_current["updated"] = tr("Updated %1 (local time there)").arg(nowText.mid(11, 5));

    const QVariantMap h = root.value("hourly").toMap();
    const QVariantList ht = h.value("time").toList();
    const QVariantList htemp = h.value("temperature_2m").toList();
    const QVariantList hcode = h.value("weather_code").toList();
    const QVariantList hprob = h.value("precipitation_probability").toList();
    const QVariantList hday = h.value("is_day").toList();
    const QVariantList hfeel = h.value("apparent_temperature").toList();
    const QString hourNow = nowText.left(13); // "yyyy-MM-ddThh"
    int start = 0;
    for (int i = 0; i < ht.size(); ++i)
        if (ht.at(i).toString().left(13) >= hourNow) {
            start = i;
            break;
        }
    m_hourly.clear();
    for (int i = start; i < ht.size() && i < start + 48; ++i) {
        QVariantMap item;
        item["time"] = i == start ? tr("Now") : ht.at(i).toString().mid(11, 5);
        item["temp"] = num(htemp.value(i)) + "°";
        item["feels"] = num(hfeel.value(i)) + "°";
        item["date"] = QDate::fromString(ht.at(i).toString().left(10), "yyyy-MM-dd").toString("ddd d");
        item["text"] = codeText(hcode.value(i).toInt());
        item["icon"] = codeIcon(hcode.value(i).toInt(), hday.value(i).toInt() != 0);
        const int prob = hprob.value(i).toInt();
        item["precip"] = prob > 0 ? QString("%1%").arg(prob) : QString();
        m_hourly << item;
    }

    const QVariantMap d = root.value("daily").toMap();
    const QVariantList dt = d.value("time").toList();
    const QVariantList dcode = d.value("weather_code").toList();
    const QVariantList dmax = d.value("temperature_2m_max").toList();
    const QVariantList dmin = d.value("temperature_2m_min").toList();
    const QVariantList dprob = d.value("precipitation_probability_max").toList();
    const QVariantList dsum = d.value("precipitation_sum").toList();
    const QVariantList drise = d.value("sunrise").toList();
    const QVariantList dset = d.value("sunset").toList();
    const QVariantList dwind = d.value("wind_speed_10m_max").toList();
    m_daily.clear();
    for (int i = 0; i < dt.size(); ++i) {
        const QDate date = QDate::fromString(dt.at(i).toString(), "yyyy-MM-dd");
        QVariantMap item;
        item["day"] = i == 0 ? tr("Today") : (i == 1 ? tr("Tomorrow") : date.toString("ddd d MMM"));
        item["max"] = num(dmax.value(i)) + "°";
        item["min"] = num(dmin.value(i)) + "°";
        item["icon"] = codeIcon(dcode.value(i).toInt(), true);
        item["text"] = codeText(dcode.value(i).toInt());
        const int prob = dprob.value(i).toInt();
        const double sum = dsum.value(i).toDouble();
        item["short"] = i == 0 ? tr("Today") : date.toString("ddd");
        item["rise"] = drise.value(i).toString().mid(11, 5);
        item["set"] = dset.value(i).toString().mid(11, 5);
        item["wind"] = tr("Wind up to %1 %2").arg(num(dwind.value(i)), m_imperial ? "mph" : "km/h");
        item["precip"] = sum > 0.05 ? tr("%1% · %2 %3").arg(prob).arg(QString::number(sum, 'f', m_imperial ? 2 : 1)).arg(m_imperial ? "in" : "mm")
                                    : (prob > 0 ? QString("%1%").arg(prob) : QString());
        item["sun"] = tr("Sun %1–%2").arg(drise.value(i).toString().mid(11, 5), dset.value(i).toString().mid(11, 5));
        m_daily << item;
    }
    const QString tz = root.value("timezone").toString();
    if (hasPlace() && !tz.isEmpty()) {
        QVariantMap p = m_places.at(m_currentPlace).toMap();
        if (p.value("tz").toString() != tz) {
            p["tz"] = tz;
            m_places[m_currentPlace] = p;
            savePlaces();
            announcePlace();
        }
    }
    emit forecastChanged();
    return true;
}

void WeatherClient::announcePlace()
{
    const QVariantMap p = hasPlace() ? m_places.at(m_currentPlace).toMap() : QVariantMap();
    if (p.contains("lat"))
        emit placeShown(p.value("lat").toDouble(), p.value("lon").toDouble(), p.value("tz").toString(),
                        p.value("gps").toBool() ? QString() : p.value("name").toString());
    else
        emit placeUnknown();
}

QString WeatherClient::shareText() const
{
    if (!hasPlace() || m_current.isEmpty())
        return QString();
    QString t = QString("%1: %2%3, %4. %5. %6.")
                    .arg(placeName(), m_current.value("tempValue").toString(), m_current.value("unit").toString(),
                         m_current.value("text").toString(), m_current.value("feels").toString(),
                         m_current.value("wind").toString());
    if (!m_daily.isEmpty()) {
        const QVariantMap d = m_daily.at(0).toMap();
        t += " " + tr("Today %1 / %2.").arg(d.value("max").toString(), d.value("min").toString());
    }
    return t + " (WeatherBerry, data: Open-Meteo.com)";
}
