// SPDX-License-Identifier: MIT
#include "HungaroMet.h"
#include "AlertAreas.inc"
#include "AlertParser.h"
#include "TlsHttp.h"

#include <QObject>
#include <math.h>
#include <vector>

static const char *kHost = "odp.met.hu";
static const char *kDir = "/weather/warnings/";
static const char *kCaFile = "app/native/assets/cacert.pem";
static const double kNearTownKm = 8; // used only while the time zone of a place is unknown

static const char *kFeedDirs[] = { "wahx/", "wbhx/", "wchx/", "iRhh/txt/" };
static const char *kFeedPrefix[] = { "wahx", "wbhx", "wchx", "iRhh" };
static const char *kFeedSuffix[] = { ".xml.zip", ".xml.zip", ".xml.zip", ".txt.zip" };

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

bool hungarianArea(double lat, double lon, const QString &timezone, int *district, int *county)
{
    *district = *county = 0;
    const AreaPoint &town = kTowns[nearest(kTowns, lat, lon, 0)];
    // Open-Meteo's own time zone for the point tells the country; until it is known, the distance does.
    const double y = (town.lat - lat) * 111.2, x = (town.lon - lon) * 111.2 * cos(lat * 3.14159265358979 / 180.0);
    if (timezone != "Europe/Budapest" && !(timezone.isEmpty() && x * x + y * y < kNearTownKm * kNearTownKm))
        return false;
    *district = kDistrictSeats[nearest(kDistrictSeats, lat, lon, town.code)].code;
    *county = town.code == 1 ? 13 : town.code; // the county files list Budapest under Pest
    return true;
}

const char *metPrefix(MetFeed feed)
{
    return kFeedPrefix[feed];
}

bool fetchMetFile(MetFeed feed, MetFile *file)
{
    std::vector<std::string> headers;
    headers.push_back("User-Agent: WeatherBerry/0.5 (BlackBerry 10)");
    const std::string dir = std::string(kDir) + kFeedDirs[feed];
    TlsHttpResult r = tlsHttpRequest("GET", kHost, std::string(), dir, headers, std::string(),
                                     kCaFile, std::string(), std::string(), std::string(), 20000);
    if (!r.error.empty() || r.status != 200) {
        file->error = r.error.empty() ? "directory listing failed" : r.error;
        return r.status != 0;
    }
    const std::string name = newestFile(r.body, kFeedPrefix[feed], kFeedSuffix[feed]);
    if (name.empty()) {
        file->error = "no file in the directory";
        return true;
    }
    if (name == file->name)
        return true;
    r = tlsHttpRequest("GET", kHost, std::string(), dir + name, headers, std::string(),
                       kCaFile, std::string(), std::string(), std::string(), 20000);
    if (!r.error.empty() || r.status != 200)
        file->error = r.error.empty() ? "download failed" : r.error;
    else if (!unzipFirst(r.body, &file->body) || file->body.empty())
        file->error = "damaged zip";
    else
        file->name = name;
    return true;
}

QString levelName(int level)
{
    switch (level) {
    case 1: return QObject::tr("yellow");
    case 2: return QObject::tr("orange");
    case 3: return QObject::tr("red");
    default: return QObject::tr("level unknown");
    }
}

QString englishEvent(const std::string &event)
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
    return QString::fromUtf8(event.data(), int(event.size())); // a new kind: better its own name than none
}
