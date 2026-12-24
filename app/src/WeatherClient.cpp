// SPDX-License-Identifier: MIT
#include "WeatherClient.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QUrl>
#include <QtCore/QtConcurrentRun>
#include <bb/data/JsonDataAccess>
#include <bb/system/Clipboard>

static const char *kForecastHost = "api.open-meteo.com";
static const char *kGeoHost = "geocoding-api.open-meteo.com";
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
    return QString::number(v.toDouble(), 'f', decimals);
}

WeatherClient::WeatherClient(QObject *parent)
    : QObject(parent)
    , m_currentPlace(-1)
    , m_searchJob(0)
    , m_forecastJob(0)
    , m_seq(0)
{
    connect(&m_searchWatcher, SIGNAL(finished()), this, SLOT(onSearchDone()));
    connect(&m_forecastWatcher, SIGNAL(finished()), this, SLOT(onForecastDone()));
    connect(&m_autoRefresh, SIGNAL(timeout()), this, SLOT(refresh()));
    m_autoRefresh.start(30 * 60 * 1000);

    log(QString("WeatherBerry %1 started").arg(QCoreApplication::applicationVersion()));
    m_places = m_settings.value("places").toList();
    m_currentPlace = m_settings.value("currentPlace", m_places.isEmpty() ? -1 : 0).toInt();
    if (m_currentPlace >= m_places.size())
        m_currentPlace = m_places.isEmpty() ? -1 : 0;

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
    headers.push_back("User-Agent: WeatherBerry/0.1 (BlackBerry 10)");
    headers.push_back("Accept: application/json");
    job->result = tlsHttpRequest("GET", job->host, std::string(), job->path, headers, std::string(),
                                 kCaFile, std::string(), std::string(), std::string(), 30000);
}

WeatherClient::Job *WeatherClient::startJob(const QString &host, const QString &path, QFutureWatcher<void> *watcher)
{
    Job *job = new Job;
    job->host = toStd(host.toLatin1());
    job->path = toStd(path.toLatin1());
    job->seq = ++m_seq;
    log(QString("GET %1%2").arg(host, path.left(160)));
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
        QStringList detail;
        if (!m.value("admin1").toString().isEmpty())
            detail << m.value("admin1").toString();
        if (!m.value("country").toString().isEmpty())
            detail << m.value("country").toString();
        QVariantMap p;
        p["name"] = m.value("name").toString();
        p["detail"] = detail.join(", ");
        p["lat"] = m.value("latitude").toDouble();
        p["lon"] = m.value("longitude").toDouble();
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
    const QVariantMap p = m_places.at(m_currentPlace).toMap();
    const QString path = QString("/v1/forecast?latitude=%1&longitude=%2"
                                 "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,"
                                 "precipitation,weather_code,wind_speed_10m,wind_direction_10m"
                                 "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
                                 "&daily=weather_code,temperature_2m_max,temperature_2m_min,"
                                 "precipitation_probability_max,precipitation_sum,sunrise,sunset"
                                 "&timezone=auto&forecast_days=7")
                             .arg(p.value("lat").toDouble(), 0, 'f', 4)
                             .arg(p.value("lon").toDouble(), 0, 'f', 4);
    setStatus(m_current.isEmpty() ? tr("Loading the forecast…") : QString());
    m_forecastJob = startJob(kForecastHost, path, &m_forecastWatcher);
    m_forecastJob->seq = m_currentPlace;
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
        refresh(); // the place changed while loading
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
    setStatus(QString());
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
    m_current["icon"] = codeIcon(code, day);
    m_current["humidity"] = tr("Humidity %1%").arg(num(cur.value("relative_humidity_2m")));
    m_current["wind"] = tr("Wind %1 km/h %2").arg(num(cur.value("wind_speed_10m")))
                            .arg(compass(cur.value("wind_direction_10m").toDouble()));
    m_current["precip"] = tr("Precipitation %1 mm").arg(num(cur.value("precipitation"), 1));
    m_current["updated"] = tr("Updated %1 (local time there)").arg(nowText.mid(11, 5));

    const QVariantMap h = root.value("hourly").toMap();
    const QVariantList ht = h.value("time").toList();
    const QVariantList htemp = h.value("temperature_2m").toList();
    const QVariantList hcode = h.value("weather_code").toList();
    const QVariantList hprob = h.value("precipitation_probability").toList();
    const QVariantList hday = h.value("is_day").toList();
    const QString hourNow = nowText.left(13); // "yyyy-MM-ddThh"
    int start = 0;
    for (int i = 0; i < ht.size(); ++i)
        if (ht.at(i).toString().left(13) >= hourNow) {
            start = i;
            break;
        }
    m_hourly.clear();
    for (int i = start; i < ht.size() && i < start + 24; ++i) {
        QVariantMap item;
        item["time"] = i == start ? tr("Now") : ht.at(i).toString().mid(11, 5);
        item["temp"] = num(htemp.value(i)) + "°";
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
        item["precip"] = sum > 0.05 ? tr("%1% · %2 mm").arg(prob).arg(QString::number(sum, 'f', 1))
                                    : (prob > 0 ? QString("%1%").arg(prob) : QString());
        item["sun"] = tr("Sun %1–%2").arg(drise.value(i).toString().mid(11, 5), dset.value(i).toString().mid(11, 5));
        m_daily << item;
    }
    emit forecastChanged();
    return true;
}
