// SPDX-License-Identifier: MIT
#include "AlertClient.h"
#include "AlertAreas.inc"
#include "TlsHttp.h"

#include <QDate>
#include <QStringList>
#include <QTextCodec>
#include <QVariantMap>
#include <QtCore/QtConcurrentRun>
#include <math.h>
#include <stdlib.h>

static const char *kHost = "odp.met.hu";
static const char *kDir = "/weather/warnings/";
static const char *kCaFile = "app/native/assets/cacert.pem";
static const double kNearTownKm = 8; // used only while the time zone of a place is unknown
static const int kCheckMinutes = 10;  // alarms are issued for the next 0-3 hours
static const int kStaleMinutes = 45;  // older than this counts as "could not be checked"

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

static QString itemsText(const AlertArea &area)
{
    QStringList parts;
    for (size_t i = 0; i < area.items.size(); ++i) {
        const AlertItem &it = area.items[i];
        const QString event = it.event.empty() ? QObject::tr("Warning") : fromStd(it.event);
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
    , m_job(0)
{
    m_reason = tr("No place is shown yet. Add a place, or wait until My location is found.");
    connect(&m_watcher, SIGNAL(finished()), this, SLOT(onDone()));
    connect(&m_timer, SIGNAL(timeout()), this, SLOT(onTimer()));
    m_timer.start(60 * 1000);
}

void AlertClient::setPlace(double lat, double lon, const QString &timezone)
{
    int district = 0, county = 0;
    const AreaPoint &town = kTowns[nearest(kTowns, lat, lon, 0)];
    // Open-Meteo's own time zone for the point tells the country; until it is known, the distance does.
    const double y = (town.lat - lat) * 111.2, x = (town.lon - lon) * 111.2 * cos(lat * 3.14159265358979 / 180.0);
    if (timezone == "Europe/Budapest" || (timezone.isEmpty() && x * x + y * y < kNearTownKm * kNearTownKm)) {
        county = town.code;
        district = kDistrictSeats[nearest(kDistrictSeats, lat, lon, county)].code;
    }
    if (district != m_district || !m_reason.isEmpty())
        emit logLine(QString("warnings: time zone %1, area %2").arg(timezone.isEmpty() ? "unknown" : timezone).arg(district));
    m_reason = district > 0 ? QString()
                            : tr("Warnings are only available for places in Hungary (source: HungaroMet). This place is outside Hungary.");
    m_district = district;
    m_county = county == 1 ? 13 : county; // the county files list Budapest under Pest
    if (m_job || !available())
        evaluate();
    else
        onTimer(); // checks now if it is due, else evaluates
}

void AlertClient::clearPlace()
{
    m_district = m_county = 0;
    m_reason = tr("No place is shown yet. Add a place, or wait until My location is found.");
    evaluate();
}

void AlertClient::onTimer()
{
    if (!available() || m_job)
        return;
    if (!m_lastTry.isValid() || m_lastTry.secsTo(QDateTime::currentDateTime()) >= kCheckMinutes * 60)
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
    for (int i = 0; i < FeedCount; ++i)
        m_job->feeds[i].file = m_files[i];
    m_watcher.setFuture(QtConcurrent::run(&AlertClient::runJob, m_job));
    evaluate();
}

void AlertClient::runJob(Job *job)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.3 (BlackBerry 10)");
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
                // The layout of active warnings is undocumented: keep a sample in the log.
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
    evaluate();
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
        body << fromStd(doc.note);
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
    t["title"] = tr("Outlook for Hungary (original text)");
    t["level"] = -1;
    const bool haveText = m_lastOk[Text].isValid() && !m_text.isEmpty();
    t["body"] = haveText ? m_text : (m_job ? tr("Checking…") : tr("Could not be checked."));
    m_sections << t;
    if (!haveText || m_lastOk[Text].secsTo(clock) >= kStaleMinutes * 60)
        failed = failed || !m_job;
    const bool quietText = m_text.contains(QString::fromUtf8("Kritériumokat elérő veszélyes időjárási jelenség nem "));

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
