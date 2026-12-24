// SPDX-License-Identifier: MIT
// Reads MeteoAlarm's open feeds (feeds.meteoalarm.org): one Atom list per country and one CAP
// file per warning. Plain C++, no Qt, no exceptions, so tests/ can run it on a PC.
//
// The feeds do not say in general which area a point belongs to. Some services publish the area's
// outline, the others only its name. So a warning is "here", "not here" or "cannot tell", and
// "cannot tell" is always shown to the user.
#ifndef METEOALARM_H
#define METEOALARM_H

#include <string>
#include <utility>
#include <vector>

struct MaCountry {
    const char *zone;     // IANA time zone, which Open-Meteo returns for a place
    const char *slug;     // end of the feed's address
    const char *name;     // shown
    const char *language; // geocoding language whose names come closest to the feed's area names
    int admin;            // administrative level (1-4) whose names the feed uses, 0 = none does
    int adminElse;        // used where the place has no name on that level, 0 = none
    bool outlines;        // the warnings usually carry outlines
};
const MaCountry *maCountryForZone(const std::string &zone); // 0 = not in MeteoAlarm

// Levels: 1 yellow, 2 orange, 3 red, 0 = there is something, but the level is unknown, -1 green.
struct MaEntry {
    std::string id, area, event, sent, onset, expires, url;
    int level;
    MaEntry() : level(0) {}
};
struct MaFeed {
    bool ok;
    std::string error;
    std::string updated;
    std::vector<MaEntry> entries; // real warnings only: no tests, no cancellations, no green
    MaFeed() : ok(false) {}
};
MaFeed maParseFeed(const std::string &xml);
// The feed's own <updated> value, as soon as the start of the file has it; else "".
std::string maFeedUpdated(const std::string &start);

typedef std::vector<std::pair<double, double> > MaOutline; // lat, lon
struct MaArea {
    std::string name;
    std::vector<MaOutline> outlines;
};
struct MaInfo {
    std::string language, event, headline, description, instruction, sender, onset, expires;
    int level;
    std::vector<MaArea> areas;
    MaInfo() : level(0) {}
};
struct MaCap {
    bool ok;
    std::string error, sent;
    std::vector<MaInfo> infos; // one language only: English when there is one, else the first
    MaCap() : ok(false) {}
};
MaCap maParseCap(const std::string &xml);

enum MaCover { MaNotHere, MaHere, MaCannotTell };
MaCover maCovers(const MaInfo &info, double lat, double lon); // by outline only
bool maSameArea(const std::string &areaName, const std::string &adminName);

// "2026-12-24T11:22:48+01:00" to seconds since 1970 (UTC); -1 = not a time.
long long maTime(const std::string &iso);
// The published wall clock time, "2026-12-24 11:22 (UTC+01:00)".
std::string maTimeText(const std::string &iso);

#endif
