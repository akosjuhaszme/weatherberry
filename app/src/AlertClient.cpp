// SPDX-License-Identifier: MIT
#include "AlertClient.h"
#include "AlertAreas.inc"
#include "TlsHttp.h"

#include <QDate>
#include <QStringList>
#include <QUrl>
#include <QTextCodec>
#include <QVariantMap>
#include <QtCore/QtConcurrentRun>
#include <bb/data/JsonDataAccess>
#include <set>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *kHost = "odp.met.hu";
static const char *kDir = "/weather/warnings/";
static const char *kCaFile = "app/native/assets/cacert.pem";
static const double kNearTownKm = 8; // used only while the time zone of a place is unknown
static const int kCheckMinutes = 10;  // alarms are issued for the next 0-3 hours
static const int kStaleMinutes = 45;  // older than this counts as "could not be checked"

static const char *kFeedHost = "feeds.meteoalarm.org";
static const char *kFeedPath = "/feeds/meteoalarm-legacy-atom-";
static const char *kGeoHost = "geocoding-api.open-meteo.com";
// MeteoAlarm's terms: under five minutes on average, never over ten.
static const int kFeedSeconds = 240;
static const int kFeedStaleSeconds = 600;
static const size_t kMaxDownload = 6 * 1024 * 1024;
static const size_t kLargeFeed = 100 * 1024; // from here on, stop reading when nothing changed
static const int kCapsPerCheck = 30;         // the rest follows with the next check, a minute later

static const char *kFeedDirs[] = { "wahx/", "wbhx/", "wchx/", "iRhh/txt/" };
static const char *kFeedPrefix[] = { "wahx", "wbhx", "wchx", "iRhh" };
static const char *kFeedSuffix[] = { ".xml.zip", ".xml.zip", ".xml.zip", ".txt.zip" };

static std::string toStd(const QString &s) { return std::string(s.toLatin1().constData()); }
static QString fromStd(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }

// Index of the nearest point; prefix > 0 keeps only districts of that county.
template <int N>
static int nearest(const AreaPoint (&points)[N], double lat, double lon, int county)
{
    int best = -1;
    double bestD = 0;
    const double k = cos(lat * 3.14159265358979 / 180.0);
    for (int i = 0; i < N; ++i) {
        if (county > 0 && points[i].code / 100 != county)
            continue;
        const double y = points[i].lat - lat, x = (points[i].lon - lon) * k;
        const double d = x * x + y * y;
        if (best < 0 || d < bestD) {
            best = i;
            bestD = d;
        }
    }
    return best;
}

static QString latin2(const std::string &s)
{
    QTextCodec *codec = QTextCodec::codecForName("ISO 8859-2");
    QString t = codec ? codec->toUnicode(s.data(), int(s.size())) : QString::fromLatin1(s.data(), int(s.size()));
    if (!codec) // the only Hungarian letters where Latin-1 differs
        t.replace(QChar(0xf5), QChar(0x151)).replace(QChar(0xfb), QChar(0x171))
            .replace(QChar(0xd5), QChar(0x150)).replace(QChar(0xdb), QChar(0x170));
    return t.replace("\r\n", "\n").trimmed();
}

static QString levelName(int level)
{
    switch (level) {
    case 1: return QObject::tr("yellow");
    case 2: return QObject::tr("orange");
    case 3: return QObject::tr("red");
    default: return QObject::tr("level unknown");
    }
}

// HungaroMet's names for the kinds of warning (the list in its own files), in English.
static QString englishEvent(const std::string &event)
{
    static const char *names[][2] = {
        { "Zivatar", "Thunderstorm" }, { "Széllökés", "Wind gusts" }, { "Felhőszakadás", "Cloudburst" },
        { "Ónos eső", "Freezing rain" }, { "Hófúvás", "Blowing snow" }, { "Eső", "Rain" }, { "Havazás", "Snowfall" },
        { "Tartós, sűrű köd", "Persistent dense fog" }, { "Extrém hideg", "Extreme cold" },
        { "Magas középhőmérséklet", "High mean temperature" }
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (event == names[i][0])
            return QString::fromUtf8(names[i][1]);
    return fromStd(event); // a new kind: better its own name than none
}

// The names as published, for the page: their terms ask for the original.
static QString originalEvents(const AlertArea &area)
{
    QStringList parts;
    for (size_t i = 0; i < area.items.size(); ++i)
        if (!area.items[i].event.empty() && !parts.contains(fromStd(area.items[i].event)))
            parts << fromStd(area.items[i].event);
    return parts.join(", ");
}

static QString originalText(const AlertArea &area)
{
    QStringList parts;
    for (size_t i = 0; i < area.items.size(); ++i)
        if (!area.items[i].description.empty() && !parts.contains(fromStd(area.items[i].description)))
            parts << fromStd(area.items[i].description);
    return parts.join("\n");
}

static QString itemsText(const AlertArea &area)
{
    QStringList parts;
    for (size_t i = 0; i < area.items.size(); ++i) {
        const AlertItem &it = area.items[i];
        const QString event = it.event.empty() ? QObject::tr("Warning") : englishEvent(it.event);
        parts << QString("%1 (%2)").arg(event, levelName(it.level));
    }
    return parts.join(", ");
}

static int maxLevel(const AlertArea &area)
{
    int level = -1;
    for (size_t i = 0; i < area.items.size(); ++i)
        level = qMax(level, area.items[i].level);
    return level;
}

AlertClient::AlertClient(QObject *parent)
    : QObject(parent)
    , m_district(0)
    , m_county(0)
    , m_level(-1)
    , m_country(0)
    , m_lat(0)
    , m_lon(0)
    , m_haveAdmins(false)
    , m_feedSize(0)
    , m_more(false)
    , m_job(0)
{
    m_reason = tr("No place is shown yet. Add a place, or wait until My location is found.");
    connect(&m_watcher, SIGNAL(finished()), this, SLOT(onDone()));
    connect(&m_timer, SIGNAL(timeout()), this, SLOT(onTimer()));
    m_timer.start(60 * 1000);
}

void AlertClient::setPlace(double lat, double lon, const QString &timezone, const QString &name)
{
    int district = 0, county = 0;
    const AreaPoint &town = kTowns[nearest(kTowns, lat, lon, 0)];
    // Open-Meteo's own time zone for the point tells the country; until it is known, the distance does.
    const double y = (town.lat - lat) * 111.2, x = (town.lon - lon) * 111.2 * cos(lat * 3.14159265358979 / 180.0);
    if (timezone == "Europe/Budapest" || (timezone.isEmpty() && x * x + y * y < kNearTownKm * kNearTownKm)) {
        county = town.code;
        district = kDistrictSeats[nearest(kDistrictSeats, lat, lon, county)].code;
    }
    const MaCountry *country = district > 0 ? 0 : maCountryForZone(toStd(timezone));
    if (district != m_district || country != m_country || !m_reason.isEmpty())
        emit logLine(QString("warnings: time zone %1, %2").arg(timezone.isEmpty() ? "unknown" : timezone,
            district > 0 ? QString("area %1").arg(district) : (country ? QString("MeteoAlarm ") + country->slug : QString("no source"))));
    if (district > 0 || country)
        m_reason.clear();
    else if (timezone.isEmpty())
        m_reason = tr("The country of this place is not known yet. Its warnings appear once the forecast has loaded.");
    else
        m_reason = tr("Warnings are available for Hungary (HungaroMet) and for the European countries in MeteoAlarm. This place is in neither.");
    m_district = district;
    m_county = county == 1 ? 13 : county; // the county files list Budapest under Pest

    if (!country || !m_country || strcmp(country->slug, m_country->slug) != 0) {
        m_feed = MaFeed();
        m_feedSize = 0;
        m_feedOk = QDateTime();
        m_caps.clear();
    }
    const bool moved = !country || !m_country || lat != m_lat || lon != m_lon || name != m_name;
    if (moved) {
        m_haveAdmins = false;
        m_admins.clear();
        m_more = false;
    }
    if (moved || (country == 0) != (m_country == 0))
        m_lastTry = country || m_country ? QDateTime() : m_lastTry;
    m_country = country;
    m_lat = lat;
    m_lon = lon;
    m_name = name;
    if (m_job || !available())
        evaluate(); // a running check for another place is followed by one for this place
    else
        onTimer(); // checks now if it is due, else evaluates
}

void AlertClient::clearPlace()
{
    m_district = m_county = 0;
    m_country = 0;
    m_lastTry = QDateTime();
    m_reason = tr("No place is shown yet. Add a place, or wait until My location is found.");
    evaluate();
}

void AlertClient::onTimer()
{
    if (!available() || m_job)
        return;
    const int seconds = m_country ? (m_more ? 0 : kFeedSeconds) : kCheckMinutes * 60;
    // The timer runs once a minute, so half a minute early is on time.
    if (!m_lastTry.isValid() || m_lastTry.secsTo(QDateTime::currentDateTime()) >= seconds - 30)
        refresh();
    else
        evaluate(); // "today" and "too old" change with the clock
}

void AlertClient::refresh()
{
    if (!available() || m_job)
        return;
    m_lastTry = QDateTime::currentDateTime();
    m_job = new Job;
    m_job->started = m_lastTry;
    if (m_country) {
        m_job->country = m_country;
        m_job->lat = m_lat;
        m_job->lon = m_lon;
        m_job->name = m_name;
        m_job->haveAdmins = m_haveAdmins;
        m_job->admins = m_admins;
        m_job->feed = m_feed;
        m_job->feedSize = m_feedSize;
        m_job->caps = m_caps;
    }
    for (int i = 0; i < FeedCount; ++i)
        m_job->feeds[i].file = m_files[i];
    m_watcher.setFuture(QtConcurrent::run(m_country ? &AlertClient::runMeteoAlarm : &AlertClient::runJob, m_job));
    evaluate();
}

void AlertClient::runJob(Job *job)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.4 (BlackBerry 10)");
    for (int i = 0; i < FeedCount; ++i) {
        Feed &f = job->feeds[i];
        const std::string dir = std::string(kDir) + kFeedDirs[i];
        TlsHttpResult r = tlsHttpRequest("GET", kHost, std::string(), dir, headers, std::string(),
                                         kCaFile, std::string(), std::string(), std::string(), 20000);
        if (!r.error.empty() || r.status != 200) {
            f.error = r.error.empty() ? "directory listing failed" : r.error;
            if (r.status == 0)
                for (int k = i + 1; k < FeedCount; ++k) // no connection: don't wait for four timeouts
                    job->feeds[k].error = f.error;
            if (r.status == 0)
                return;
            continue;
        }
        const std::string name = newestFile(r.body, kFeedPrefix[i], kFeedSuffix[i]);
        if (name.empty()) {
            f.error = "no file in the directory";
            continue;
        }
        if (name == f.file)
            continue;
        r = tlsHttpRequest("GET", kHost, std::string(), dir + name, headers, std::string(),
                           kCaFile, std::string(), std::string(), std::string(), 20000);
        if (!r.error.empty() || r.status != 200)
            f.error = r.error.empty() ? "download failed" : r.error;
        else if (!unzipFirst(r.body, &f.body) || f.body.empty())
            f.error = "damaged zip";
        else
            f.file = name;
    }
}

void AlertClient::onDone()
{
    Job *job = m_job;
    m_job = 0;
    if (!job)
        return;
    if (job->country) {
        doneMeteoAlarm(*job);
        delete job;
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    for (int i = 0; i < FeedCount; ++i) {
        const Feed &f = job->feeds[i];
        std::string error = f.error;
        if (error.empty() && !f.body.empty()) {
            if (i == Text) {
                m_text = latin2(f.body);
            } else {
                const AlertDoc doc = parseAlertXml(f.body);
                if (doc.ok)
                    m_docs[i] = doc;
                else
                    error = doc.error;
                // HungaroMet does not document the layout of warnings: keep a sample in the log.
                if (doc.ok && !doc.sample.empty())
                    emit logLine(QString("warnings: %1%2: %3").arg(fromStd(f.file), doc.unreadable ? " (not readable)" : "",
                                                                 fromStd(doc.sample).simplified()));
            }
            if (error.empty())
                emit logLine("warnings: " + fromStd(f.file));
        }
        if (error.empty()) {
            m_files[i] = f.file;
            m_lastOk[i] = now;
        } else {
            emit logLine(QString("warnings: %1 failed: %2").arg(kFeedPrefix[i], fromStd(error)));
        }
    }
    delete job;
    onTimer(); // evaluates, or checks for the place that was chosen meanwhile
}

void AlertClient::evaluate()
{
    m_level = -1;
    m_barText.clear();
    m_areaText.clear();
    m_checkedText.clear();
    m_sections.clear();
    if (!available()) {
        emit changed();
        return;
    }
    if (m_country) {
        evaluateMeteoAlarm();
        emit changed();
        return;
    }

    const QDateTime clock = QDateTime::currentDateTime();
    const std::string today = toStd(clock.date().toString("yyyyMMdd"));
    const std::string code[Text] = { toStd(QString::number(m_district)), toStd(QString::number(m_county)),
                                     toStd(QString::number(m_county)) };
    const QString heading[Text] = { tr("Now"), tr("Today"), tr("Tomorrow") };
    QStringList bar;
    bool failed = false, unreadable = false;
    QDateTime oldest;

    for (int i = 0; i < Text; ++i) {
        const AlertDoc &doc = m_docs[i];
        QVariantMap s;
        s["title"] = heading[i];
        s["level"] = -1;
        const bool fresh = m_lastOk[i].isValid() && m_lastOk[i].secsTo(clock) < kStaleMinutes * 60;
        // A day file's <expires> is the day it is for ("20261224"); after midnight it is yesterday's.
        const bool dayFile = i != Now && doc.expires.size() == 8;
        const bool over = dayFile && (i == Today ? doc.expires != today : doc.expires <= today);
        if (!m_lastOk[i].isValid() || !doc.ok || over) {
            s["body"] = m_job ? tr("Checking…") : tr("Could not be checked.");
            failed = failed || !m_job;
            m_sections << s;
            continue;
        }
        if (!fresh)
            failed = failed || !m_job;
        if (!oldest.isValid() || m_lastOk[i] < oldest)
            oldest = m_lastOk[i];

        QStringList body;
        // The usual title only says what the heading says; anything else is news.
        const QString note = fromStd(doc.note);
        if (!note.isEmpty() && !note.startsWith(QString::fromUtf8("Riasztás az aktuális"))
            && !note.startsWith(QString::fromUtf8("Figyelmeztető előrejelzés")))
            body << tr("Original text (Hungarian): %1").arg(note);
        const AlertArea *area = doc.area(code[i]);
        const QString areaName = area ? fromStd(area->name) : QString();
        if (doc.unreadable || !area) {
            unreadable = true;
            s["level"] = 0;
            body << tr("There is a warning this app cannot read. See the text below or met.hu.");
        } else {
            const QString label = i == Now ? (m_district == 101 ? areaName : tr("%1 district").arg(areaName))
                                           : (m_district == 101 ? tr("%1 county and Budapest").arg(areaName) : tr("%1 county").arg(areaName));
            if (area->items.empty()) {
                body << tr("%1: no warning.").arg(label);
            } else {
                const int level = maxLevel(*area);
                s["level"] = level;
                m_level = qMax(m_level, level);
                body << label + ": " + itemsText(*area);
                if (!originalEvents(*area).isEmpty())
                    body << tr("Original name (Hungarian): %1").arg(originalEvents(*area));
                if (!originalText(*area).isEmpty())
                    body << tr("Original text (Hungarian): %1").arg(originalText(*area));
                bar << heading[i] + ": " + itemsText(*area);
            }
            if (i == Now) {
                // The district is a guess from the nearest town, so name the neighbours too.
                QStringList others;
                for (size_t k = 0; k < doc.areas.size(); ++k) {
                    const AlertArea &a = doc.areas[k];
                    if (&a != area && !a.items.empty() && a.code.size() > 2
                        && atoi(a.code.c_str()) / 100 == (m_district == 101 ? 13 : m_district / 100))
                        others << fromStd(a.name) + ": " + itemsText(a);
                }
                if (!others.isEmpty()) {
                    body << tr("Other districts in the county: %1").arg(others.join("; "));
                    if (area->items.empty()) {
                        m_level = qMax(m_level, 0);
                        bar << tr("Now: warnings elsewhere in the county");
                    }
                }
            }
        }
        body << tr("Issued: %1").arg(fromStd(doc.issued));
        s["body"] = body.join("\n");
        m_sections << s;
    }

    // HungaroMet's own national text, word for word.
    QVariantMap t;
    t["title"] = tr("Outlook for Hungary: original text (Hungarian)");
    t["level"] = -1;
    const bool haveText = m_lastOk[Text].isValid() && !m_text.isEmpty();
    t["body"] = haveText ? m_text : (m_job ? tr("Checking…") : tr("Could not be checked."));
    m_sections << t;
    if (!haveText || m_lastOk[Text].secsTo(clock) >= kStaleMinutes * 60)
        failed = failed || !m_job;
    // "... is not expected" or "... has a low probability"
    const bool quietText = m_text.contains(QString::fromUtf8("Kritériumokat elérő veszélyes időjárási jelenség nem "))
        || m_text.contains(QString::fromUtf8("Kritériumokat elérő veszélyes időjárási jelenség valószínűsége alacsony"));

    if (unreadable) {
        m_level = qMax(m_level, 0);
        bar << tr("HungaroMet has a warning this app cannot read. Tap for the text.");
    } else if (bar.isEmpty() && haveText && !quietText) {
        m_level = 0;
        bar << tr("HungaroMet expects dangerous weather somewhere in Hungary. Tap for the text.");
    }
    if (failed) {
        m_level = qMax(m_level, 0);
        bar << tr("Warnings could not be checked just now.");
    }
    m_barText = bar.join("\n");
    m_checkedText = oldest.isValid() ? tr("Last checked: %1").arg(oldest.toString("yyyy-MM-dd hh:mm")) : QString();
    m_areaText = tr("Area chosen by the nearest town; near a border check the neighbouring area too.");
    emit changed();
}

// --- MeteoAlarm ---

namespace {
struct Download {
    std::string body, known; // known: stop when the feed still has this <updated> value
    bool same, tooLarge;
    Download() : same(false), tooLarge(false) {}
};

bool onData(const char *data, size_t len, void *ctx)
{
    Download *d = static_cast<Download *>(ctx);
    if (d->body.size() + len > kMaxDownload) {
        d->tooLarge = true;
        return false;
    }
    d->body.append(data, len);
    if (!d->known.empty()) {
        const std::string updated = maFeedUpdated(d->body);
        if (updated == d->known) {
            d->same = true;
            return false;
        }
        if (!updated.empty())
            d->known.clear(); // changed: read all of it
    }
    return true;
}

// Error text, or "" with the file in d->body (or d->same).
std::string download(const std::string &path, Download *d, int *status)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.4 (BlackBerry 10)");
    const TlsHttpResult r = tlsHttpRequest("GET", kFeedHost, std::string(), path, headers, std::string(), kCaFile,
                                           std::string(), std::string(), std::string(), 25000, onData, d);
    *status = r.status;
    if (d->same)
        return std::string();
    if (d->tooLarge)
        return "file too large";
    if (r.status != 200)
        return r.error.empty() ? "download failed" : r.error;
    return r.error;
}
}

static bool isLive(const std::string &expires, const QDateTime &clock)
{
    const long long t = maTime(expires);
    return t < 0 || t > (long long)clock.toTime_t(); // an unreadable time stays visible
}

// Warnings come in UTC or in the sender's time; shown in the phone's own time.
static QString localTime(const std::string &iso)
{
    const long long t = maTime(iso);
    return t < 0 ? fromStd(iso) : QDateTime::fromTime_t(uint(t)).toString("ddd d MMM, hh:mm");
}

static bool sameCountry(const MaCountry *a, const MaCountry *b)
{
    return a && b && strcmp(a->slug, b->slug) == 0;
}

// The place's own area on the level the feed uses, or empty.
static QString adminOf(const MaCountry *c, const QStringList &admins)
{
    if (!c->admin || admins.size() < 4)
        return QString();
    const QString admin = admins.at(c->admin - 1);
    return admin.isEmpty() && c->adminElse ? admins.at(c->adminElse - 1) : admin;
}

// The feed names areas the way the country's own administration does.
static bool nameMatches(const std::string &area, const MaCountry *c, const QStringList &admins)
{
    const QString admin = adminOf(c, admins);
    return !admin.isEmpty() && maSameArea(area, std::string(admin.toUtf8().constData()));
}

void AlertClient::findAdmins(Job *job)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.4 (BlackBerry 10)");
    const std::string path = std::string("/v1/search?count=20&format=json&language=") + job->country->language + "&name="
                           + QUrl::toPercentEncoding(job->name).constData();
    const TlsHttpResult r = tlsHttpRequest("GET", kGeoHost, std::string(), path, headers, std::string(), kCaFile,
                                           std::string(), std::string(), std::string(), 20000);
    if (!r.error.empty() || r.status != 200) {
        job->detailError = "area lookup failed";
        return;
    }
    bb::data::JsonDataAccess jda;
    const QVariantList list = jda.loadFromBuffer(QByteArray(r.body.data(), int(r.body.size()))).toMap().value("results").toList();
    double best = 0.05 * 0.05; // the saved place came from this same list, so it is there exactly
    for (int i = 0; i < list.size(); ++i) {
        const QVariantMap m = list.at(i).toMap();
        const double y = m.value("latitude").toDouble() - job->lat, x = m.value("longitude").toDouble() - job->lon;
        if (x * x + y * y >= best)
            continue;
        best = x * x + y * y;
        job->admins.clear();
        for (int k = 1; k <= 4; ++k)
            job->admins << m.value(QString("admin%1").arg(k)).toString();
    }
    job->haveAdmins = true;
}

void AlertClient::runMeteoAlarm(Job *job)
{
    int status = 0;
    Download d;
    if (job->feed.ok && job->feedSize > kLargeFeed)
        d.known = job->feed.updated;
    job->error = download(std::string(kFeedPath) + job->country->slug, &d, &status);
    if (!job->error.empty())
        return;
    job->feedKept = d.same;
    if (!d.same) {
        const MaFeed feed = maParseFeed(d.body);
        if (!feed.ok) {
            job->error = feed.error;
            return;
        }
        job->feed = feed;
        job->feedSize = d.body.size();
    }
    if (!job->haveAdmins && job->country->admin && !job->name.isEmpty())
        findAdmins(job);

    // The full text of the warnings that match by name, and the outlines where the country has them.
    const QDateTime clock = QDateTime::currentDateTime();
    std::vector<std::string> wanted;
    std::set<std::string> live;
    for (size_t i = 0; i < job->feed.entries.size(); ++i) {
        const MaEntry &e = job->feed.entries[i];
        if (!e.url.empty() && isLive(e.expires, clock))
            live.insert(e.url);
    }
    std::set<std::string> asked;
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < job->feed.entries.size(); ++i) {
            const MaEntry &e = job->feed.entries[i];
            if (!live.count(e.url) || job->caps.count(e.url) || asked.count(e.url))
                continue;
            if (pass == 0 ? !nameMatches(e.area, job->country, job->admins) : !job->country->outlines)
                continue;
            asked.insert(e.url);
            wanted.push_back(e.url);
        }
    // One warning's file also names the service that issued it, which has to be shown.
    if (wanted.empty() && job->caps.empty() && !live.empty())
        wanted.push_back(*live.begin());
    for (Caps::iterator it = job->caps.begin(); it != job->caps.end();) {
        if (live.count(it->first))
            ++it;
        else
            job->caps.erase(it++);
    }
    const std::string base = std::string("https://") + kFeedHost;
    int read = 0;
    bool added = false;
    for (size_t i = 0; i < wanted.size(); ++i) {
        if (read >= kCapsPerCheck) {
            job->more = added; // not again and again when nothing could be read
            break;
        }
        if (wanted[i].compare(0, base.size() + 1, base + "/") != 0)
            continue; // only from this server
        Download file;
        std::string error = download(wanted[i].substr(base.size()), &file, &status);
        ++read;
        if (error.empty()) {
            const MaCap cap = maParseCap(file.body);
            if (cap.ok) {
                job->caps[wanted[i]] = cap;
                added = true;
            } else
                error = cap.error;
        }
        if (!error.empty()) {
            job->detailError = error;
            if (status == 0)
                break; // no connection: don't wait for more timeouts
        }
    }
}

void AlertClient::doneMeteoAlarm(const Job &job)
{
    if (sameCountry(job.country, m_country)) {
        if (job.error.empty()) {
            m_feedOk = job.started;
            if (!job.feedKept) {
                m_feed = job.feed;
                m_feedSize = job.feedSize;
                emit logLine(QString("warnings: MeteoAlarm %1, %2 entries, %3 KB").arg(job.country->slug)
                                 .arg(int(m_feed.entries.size())).arg(int(m_feedSize / 1024)));
            }
            m_caps = job.caps;
        } else {
            emit logLine(QString("warnings: MeteoAlarm %1 failed: %2").arg(job.country->slug, fromStd(job.error)));
        }
        if (!job.detailError.empty())
            emit logLine("warnings: MeteoAlarm details: " + fromStd(job.detailError));
        if (job.lat == m_lat && job.lon == m_lon && job.name == m_name) {
            m_haveAdmins = job.haveAdmins;
            m_admins = job.admins;
            m_more = job.more;
        }
    }
    onTimer(); // evaluates, or checks for the place that was chosen meanwhile
}

void AlertClient::evaluateMeteoAlarm()
{
    const QDateTime clock = QDateTime::currentDateTime();
    const QString country = QString::fromUtf8(m_country->name);
    const bool stale = !m_feedOk.isValid() || m_feedOk.secsTo(clock) >= kFeedStaleSeconds;
    if (!m_feedOk.isValid()) {
        QVariantMap s;
        s["title"] = tr("Warnings");
        s["level"] = -1;
        s["body"] = m_job ? tr("Checking…") : tr("Could not be checked.");
        m_sections << s;
        if (!m_job) {
            m_level = 0;
            m_barText = tr("Warnings could not be checked just now.");
        }
        return;
    }

    QStringList bar, sources, open;
    QVariantList here;
    std::set<std::string> shown;
    bool elsewhere = false;
    for (size_t i = 0; i < m_feed.entries.size(); ++i) {
        const MaEntry &e = m_feed.entries[i];
        if (!isLive(e.expires, clock))
            continue;
        const bool named = nameMatches(e.area, m_country, m_admins);
        const Caps::const_iterator found = m_caps.find(e.url);
        const MaCap *cap = found == m_caps.end() ? 0 : &found->second;
        bool hit = named, sure = named;
        std::vector<const MaInfo *> infos;
        if (cap) {
            bool allOutside = true;
            std::vector<const MaInfo *> live;
            for (size_t k = 0; k < cap->infos.size(); ++k) {
                const MaInfo &info = cap->infos[k];
                if (!sources.contains(fromStd(info.sender)) && !info.sender.empty())
                    sources << fromStd(info.sender);
                if (!isLive(info.expires, clock) || info.level < 0)
                    continue;
                const MaCover cover = maCovers(info, m_lat, m_lon);
                allOutside = allOutside && cover == MaNotHere;
                if (cover != MaNotHere)
                    live.push_back(&info);
                if (cover == MaHere)
                    infos.push_back(&info);
            }
            if (!infos.empty())
                hit = sure = true;
            else if (allOutside)
                hit = false, sure = true;
            else if (named)
                infos = live;
        }
        if (!hit) {
            if (sure) {
                elsewhere = true;
                continue;
            }
            const QString line = QString("%1: %2 (%3), %4").arg(fromStd(e.area), fromStd(e.event), levelName(e.level),
                                     tr("until %1, issued %2").arg(localTime(e.expires), localTime(e.sent)));
            open << line;
            continue;
        }
        // Some services publish the same warning twice under two addresses.
        if (!shown.insert(e.id.empty() ? e.url : e.id).second)
            continue;
        if (infos.empty()) { // the full text is not here (yet): what the list says
            QVariantMap s;
            s["title"] = fromStd(e.area);
            s["level"] = e.level;
            s["body"] = QString("%1 (%2)\n%3").arg(fromStd(e.event), levelName(e.level),
                            tr("From %1\nUntil %2\nIssued: %3").arg(localTime(e.onset), localTime(e.expires),
                                                                   localTime(e.sent)));
            here << s;
            m_level = qMax(m_level, e.level);
            const QString text = QString("%1 (%2)").arg(fromStd(e.event), levelName(e.level));
            if (!bar.contains(text))
                bar << text;
        }
        for (size_t k = 0; k < infos.size(); ++k) {
            const MaInfo &info = *infos[k];
            QStringList body;
            body << QString("%1 (%2)").arg(fromStd(info.event), levelName(info.level));
            body << tr("From %1\nUntil %2\nIssued: %3").arg(localTime(info.onset), localTime(info.expires),
                                                           localTime(cap->sent));
            // Nearly every service writes these in English; say so where they are not.
            if (info.language.compare(0, 2, "en") != 0)
                body << tr("Original text (%1):").arg(fromStd(info.language));
            else if (strcmp(m_country->slug, "spain") == 0) // marked as English, but the description is not
                body << tr("Original text (partly Spanish):");
            if (!info.headline.empty() && info.headline != info.event)
                body << fromStd(info.headline);
            if (!info.description.empty())
                body << fromStd(info.description);
            if (!info.instruction.empty())
                body << fromStd(info.instruction);
            if (!info.sender.empty())
                body << fromStd(info.sender);
            QVariantMap s;
            s["title"] = fromStd(e.area);
            s["level"] = info.level;
            s["body"] = body.join("\n");
            here << s;
            m_level = qMax(m_level, info.level);
            const QString text = QString("%1 (%2)").arg(fromStd(info.event), levelName(info.level));
            if (!bar.contains(text))
                bar << text;
        }
    }
    m_sections = here;

    const bool loading = m_job != 0 || m_more;
    const QString admin = adminOf(m_country, m_admins);
    if (here.isEmpty()) {
        QVariantMap s;
        s["title"] = country;
        s["level"] = open.isEmpty() ? -1 : 0;
        if (!open.isEmpty())
            s["body"] = loading ? tr("Checking whether a warning is for this place…")
                      : !admin.isEmpty()
                                ? tr("%1 has warnings, but none under the name of this place's area: %2. Names can differ, so look through the list below or see meteoalarm.org.").arg(country, admin)
                                : tr("%1 has warnings, but this app cannot tell whether one is for this place. Look for your area in the list below or on meteoalarm.org.").arg(country);
        else
            s["body"] = elsewhere ? tr("None of the current warnings covers this place.")
                                  : tr("No yellow, orange or red warning in the country for today or tomorrow.");
        m_sections << s;
        if (!open.isEmpty() && !loading) {
            m_level = 0;
            bar << (admin.isEmpty() ? tr("%1 has warnings. Tap to see if your area is among them.").arg(country)
                                    : tr("%1 has warnings, none named for %2. Tap for the list.").arg(country, admin));
        }
    }
    if (!open.isEmpty()) {
        QVariantMap s;
        s["title"] = here.isEmpty() ? tr("Areas with a warning") : tr("Other areas with a warning");
        s["level"] = -1;
        const int limit = 80;
        open.removeDuplicates();
        open.sort();
        const int count = open.size();
        QStringList part = open.mid(0, limit); // keeps the page scrollable on the phone
        if (count > limit)
            part << tr("… and %1 more, see meteoalarm.org").arg(count - limit);
        s["body"] = part.join("\n\n");
        m_sections << s;
    }
    if (stale && !m_job) {
        m_level = qMax(m_level, 0);
        bar << tr("Warnings could not be checked just now.");
    }
    m_barText = bar.join("\n");
    m_checkedText = tr("Last checked: %1. Times are in this phone's time zone.").arg(m_feedOk.toString("yyyy-MM-dd hh:mm"));
    m_areaText = sources.isEmpty() ? QString() : tr("Issued by: %1").arg(sources.join(", "));
}
