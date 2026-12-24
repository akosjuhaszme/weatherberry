// SPDX-License-Identifier: MIT
// Host test: bash tests/run.sh. The meteoalarm_* files are real ones of 2026-12-24 (source:
// EUMETNET – MeteoAlarm, www.meteoalarm.org; GeoSphere Austria, MET Norway), the feed shortened.
#include "../app/src/MeteoAlarm.h"
#include <fstream>
#include <iostream>
#include <sstream>

static int fails = 0;
#define CHECK(x) do { if (!(x)) { ++fails; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

static std::string slurp(const std::string &f)
{
    std::ifstream in(f.c_str(), std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}
static std::string swap(std::string s, const std::string &a, const std::string &b)
{
    const size_t p = s.find(a);
    if (p == std::string::npos) { ++fails; std::cout << "FAIL: fixture has no " << a << "\n"; return s; }
    return s.replace(p, a.size(), b);
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "tests/data";
    const std::string feed = slurp(dir + "/meteoalarm_austria.xml");

    MaFeed f = maParseFeed(feed);
    CHECK(f.ok && f.entries.size() == 3 && f.updated == "2026-12-24T12:36:00.623673Z");
    CHECK(maFeedUpdated(feed.substr(0, 1200)) == f.updated && maFeedUpdated(feed.substr(0, 300)).empty());
    if (f.entries.size() == 3) {
        const MaEntry &e = f.entries[0];
        CHECK(e.area == "Schwaz" && e.level == 2 && e.event == "Snow-Icewarning");
        CHECK(e.url == "https://feeds.meteoalarm.org/api/v1/warnings/feeds-austria/6d09225e-ede6-4660-a8e3-154ae489807b");
        CHECK(maTime(e.expires) == 1798239600 && maTime(e.sent) == 1798107768);
    }
    // Not a warning: green, cancelled, a test. Unknown colour and severity: shown with level 0.
    CHECK(maParseFeed(swap(feed, "<title>Orange", "<title>Green")).entries.size() == 2);
    CHECK(maParseFeed(swap(feed, "<cap:message_type>Update", "<cap:message_type>Cancel")).entries.size() == 2);
    CHECK(maParseFeed(swap(feed, "<cap:status>Actual", "<cap:status>Test")).entries.size() == 2);
    f = maParseFeed(swap(swap(feed, "<title>Orange", "<title>Purple"), "<cap:severity>Severe", "<cap:severity>Unknown"));
    CHECK(f.entries.size() == 3 && f.entries[0].level == 0);
    // Anything that is not a whole feed is an error, not "no warnings".
    CHECK(!maParseFeed("").ok && !maParseFeed("<html></html>").ok && !maParseFeed(feed.substr(0, feed.size() / 2)).ok);

    MaCap c = maParseCap(slurp(dir + "/meteoalarm_cap_names.xml"));
    CHECK(c.ok && c.sent == "2026-12-24T11:22:48+01:00" && c.infos.size() == 1);
    if (!c.infos.empty()) {
        const MaInfo &i = c.infos[0];
        CHECK(i.language == "en-GB" && i.level == 2 && i.sender == "GeoSphere Austria");
        CHECK(i.description == "Fresh snow up to 60 cm is possible." && i.areas.size() == 1 && i.areas[0].name == "Schwaz");
        CHECK(maCovers(i, 47.35, 11.71) == MaCannotTell);
        CHECK(maTimeText(i.onset) == "2026-12-24 12:00 (UTC+01:00)");
    }
    c = maParseCap(slurp(dir + "/meteoalarm_cap_outline.xml"));
    CHECK(c.ok && !c.infos.empty());
    if (!c.infos.empty()) {
        CHECK(maCovers(c.infos[0], 59.913, 10.746) == MaNotHere); // Oslo
        CHECK(maCovers(c.infos[0], 65.5, 12.0) == MaHere);
        MaInfo part = c.infos[0];
        part.areas.push_back(MaArea()); // one area without an outline: not "not here" any more
        CHECK(maCovers(part, 59.913, 10.746) == MaCannotTell);
    }
    CHECK(!maParseCap("").ok && !maParseCap("<alert></alert>").ok);

    CHECK(maTime("2026-12-24T12:00:00+01:00") == maTime("2026-12-24T11:00:00Z"));
    CHECK(maTime("2024-02-29T23:30:00-02:30") == 1709258400 && maTime("1970-01-01T00:00:00+00:00") == 0);
    CHECK(maTime("") == -1 && maTime("tomorrow") == -1);
    CHECK(maTimeText("2026-12-24T11:00:00+00:00") == "2026-12-24 11:00 (UTC)" && maTimeText("soon") == "soon");

    CHECK(maSameArea("Schwaz", "Politischer Bezirk Schwaz"));
    CHECK(maSameArea("Innsbruck (Stadt)", "Stadt Innsbruck") && !maSameArea("Innsbruck (Land)", "Stadt Innsbruck"));
    CHECK(maSameArea("Alb-Donau-Kreis und Stadt Ulm", "Stadtkreis Ulm"));
    CHECK(maSameArea("Kreis und Stadt Karlsruhe", "Landkreis Karlsruhe"));
    CHECK(maSameArea("Kreis Aurich - Küste", "Landkreis Aurich"));
    CHECK(maSameArea("Hansestadt Hamburg", "Hamburg, Freie und Hansestadt"));
    CHECK(maSameArea("Côtes d'Armor", "Côtes-d'Armor") && maSameArea("Valle d'Aosta", "Valle d’Aosta"));
    CHECK(maSameArea("mun. Balti", "Municipiul Bălţi") && maSameArea("Šiauliai county", "Siauliai"));
    CHECK(!maSameArea("Savoie", "Haute-Savoie") && !maSameArea("Schwaz", "") && !maSameArea("", "Schwaz"));

    CHECK(maCountryForZone("Europe/Vienna") && std::string(maCountryForZone("Europe/Vienna")->slug) == "austria");
    CHECK(!maCountryForZone("Europe/Budapest") && !maCountryForZone("America/New_York") && !maCountryForZone(""));

    std::cout << (fails ? "FAILED\n" : "MeteoAlarm: ok\n");
    return fails != 0;
}
