// SPDX-License-Identifier: MIT
#include "MeteoAlarm.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace {

const MaCountry kCountries[] = {
    { "Europe/Andorra", "andorra", "Andorra", "en", 0, 0, true },
    { "Europe/Vienna", "austria", "Austria", "de", 2, 0, false },
    { "Europe/Brussels", "belgium", "Belgium", "en", 2, 0, false },
    { "Europe/Sarajevo", "bosnia-herzegovina", "Bosnia and Herzegovina", "en", 0, 0, false },
    { "Europe/Sofia", "bulgaria", "Bulgaria", "en", 1, 0, false },
    { "Europe/Zagreb", "croatia", "Croatia", "en", 0, 0, false },
    { "Asia/Nicosia", "cyprus", "Cyprus", "en", 0, 0, false },
    { "Europe/Nicosia", "cyprus", "Cyprus", "en", 0, 0, false },
    { "Europe/Prague", "czechia", "Czechia", "en", 0, 0, false },
    { "Europe/Copenhagen", "denmark", "Denmark", "en", 0, 0, false },
    { "Europe/Tallinn", "estonia", "Estonia", "en", 0, 0, true },
    { "Europe/Helsinki", "finland", "Finland", "en", 0, 0, false },
    { "Europe/Mariehamn", "finland", "Finland", "en", 0, 0, false },
    { "Europe/Paris", "france", "France", "fr", 2, 0, false },
    { "Europe/Berlin", "germany", "Germany", "de", 3, 1, false },
    { "Europe/Busingen", "germany", "Germany", "de", 3, 1, false },
    { "Europe/Athens", "greece", "Greece", "en", 0, 0, false },
    { "Atlantic/Reykjavik", "iceland", "Iceland", "en", 0, 0, true },
    { "Europe/Dublin", "ireland", "Ireland", "en", 0, 0, false },
    { "Asia/Jerusalem", "israel", "Israel", "en", 0, 0, true },
    { "Asia/Tel_Aviv", "israel", "Israel", "en", 0, 0, true },
    { "Europe/Rome", "italy", "Italy", "it", 1, 0, false },
    { "Europe/Riga", "latvia", "Latvia", "en", 1, 0, false },
    { "Europe/Vaduz", "switzerland", "Switzerland and Liechtenstein", "en", 0, 0, true },
    { "Europe/Vilnius", "lithuania", "Lithuania", "en", 1, 0, false },
    { "Europe/Luxembourg", "luxembourg", "Luxembourg", "en", 0, 0, false },
    { "Europe/Malta", "malta", "Malta", "en", 0, 0, false },
    { "Europe/Chisinau", "moldova", "Moldova", "en", 1, 0, false },
    { "Europe/Podgorica", "montenegro", "Montenegro", "en", 0, 0, false },
    { "Europe/Amsterdam", "netherlands", "Netherlands", "en", 1, 0, false },
    { "Europe/Skopje", "republic-of-north-macedonia", "North Macedonia", "en", 0, 0, false },
    { "Europe/Oslo", "norway", "Norway", "en", 0, 0, true },
    { "Arctic/Longyearbyen", "norway", "Norway", "en", 0, 0, true },
    { "Europe/Warsaw", "poland", "Poland", "en", 0, 0, false },
    { "Europe/Lisbon", "portugal", "Portugal", "pt", 1, 0, false },
    { "Atlantic/Azores", "portugal", "Portugal", "pt", 0, 0, false },
    { "Atlantic/Madeira", "portugal", "Portugal", "pt", 0, 0, false },
    { "Europe/Bucharest", "romania", "Romania", "en", 1, 0, false },
    { "Europe/Belgrade", "serbia", "Serbia", "en", 0, 0, false },
    { "Europe/Bratislava", "slovakia", "Slovakia", "en", 2, 0, false },
    { "Europe/Ljubljana", "slovenia", "Slovenia", "en", 0, 0, true },
    { "Europe/Madrid", "spain", "Spain", "es", 0, 0, false },
    { "Africa/Ceuta", "spain", "Spain", "es", 0, 0, false },
    { "Atlantic/Canary", "spain", "Spain", "es", 0, 0, false },
    { "Europe/Stockholm", "sweden", "Sweden", "en", 0, 0, true },
    { "Europe/Zurich", "switzerland", "Switzerland and Liechtenstein", "en", 0, 0, true },
    { "Europe/Kyiv", "ukraine", "Ukraine", "en", 0, 0, true },
    { "Europe/Kiev", "ukraine", "Ukraine", "en", 0, 0, true },
    { "Europe/Uzhgorod", "ukraine", "Ukraine", "en", 0, 0, true },
    { "Europe/Zaporozhye", "ukraine", "Ukraine", "en", 0, 0, true },
    { "Europe/London", "united-kingdom", "United Kingdom", "en", 0, 0, true }
};

std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

void addUtf8(unsigned long c, std::string *out)
{
    if (c < 0x80) {
        *out += char(c);
    } else if (c < 0x800) {
        *out += char(0xc0 | (c >> 6));
        *out += char(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        *out += char(0xe0 | (c >> 12));
        *out += char(0x80 | ((c >> 6) & 0x3f));
        *out += char(0x80 | (c & 0x3f));
    } else {
        *out += char(0xf0 | (c >> 18));
        *out += char(0x80 | ((c >> 12) & 0x3f));
        *out += char(0x80 | ((c >> 6) & 0x3f));
        *out += char(0x80 | (c & 0x3f));
    }
}

std::string unescape(const std::string &s)
{
    static const char *from[] = { "&lt;", "&gt;", "&quot;", "&apos;", "&amp;" };
    static const char to[] = { '<', '>', '"', '\'', '&' };
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '&') {
            int k = 0;
            while (k < 5 && s.compare(i, strlen(from[k]), from[k]) != 0) ++k;
            if (k < 5) {
                out += to[k];
                i += strlen(from[k]);
                continue;
            }
            const size_t semi = s.find(';', i);
            if (s.compare(i, 2, "&#") == 0 && semi != std::string::npos && semi - i < 11) {
                const bool hex = s[i + 2] == 'x' || s[i + 2] == 'X';
                const unsigned long c = strtoul(s.c_str() + i + (hex ? 3 : 2), 0, hex ? 16 : 10);
                if (c > 0 && c < 0x110000) {
                    addUtf8(c, &out);
                    i = semi + 1;
                    continue;
                }
            }
        }
        out += s[i++];
    }
    return out;
}

// Finds the next <name ...>...</name>, with or without a namespace prefix, from *pos on, and
// moves *pos behind it. The elements asked for here never contain one of the same name.
bool nextElement(const std::string &x, const char *name, size_t *pos, std::string *inner, std::string *tag = 0)
{
    const size_t len = strlen(name);
    for (size_t p = x.find('<', *pos); p != std::string::npos; p = x.find('<', p + 1)) {
        if (x.compare(p, 4, "<!--") == 0) {
            p = x.find("-->", p);
            if (p == std::string::npos) return false;
            continue;
        }
        size_t e = p + 1;
        while (e < x.size() && !isspace((unsigned char)x[e]) && x[e] != '>' && x[e] != '/') ++e;
        size_t n = p + 1;
        const size_t colon = x.find(':', n);
        if (colon < e) n = colon + 1;
        if (e - n != len || x.compare(n, len, name) != 0) continue;
        const size_t gt = x.find('>', e);
        if (gt == std::string::npos) return false;
        if (tag) *tag = x.substr(p, gt - p + 1);
        if (x[gt - 1] == '/') {
            inner->clear();
            *pos = gt + 1;
            return true;
        }
        const std::string close = "</" + x.substr(p + 1, e - p - 1) + ">";
        const size_t end = x.find(close, gt + 1);
        if (end == std::string::npos) return false;
        *inner = x.substr(gt + 1, end - gt - 1);
        *pos = end + close.size();
        return true;
    }
    return false;
}

std::string textOf(const std::string &x, const char *name)
{
    size_t pos = 0;
    std::string s;
    if (!nextElement(x, name, &pos, &s)) return std::string();
    s = trim(s);
    if (s.compare(0, 9, "<![CDATA[") == 0 && s.size() >= 12 && s.compare(s.size() - 3, 3, "]]>") == 0)
        return trim(s.substr(9, s.size() - 12));
    return trim(unescape(s));
}

std::string lower(std::string s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if ((unsigned char)s[i] < 128) s[i] = char(tolower((unsigned char)s[i]));
    return s;
}

bool startsWith(const std::string &s, const char *p) { return s.compare(0, strlen(p), p) == 0; }

// The title starts with the colour ("Orange Snow-ice Warning issued for ..."); severity is the fallback.
int entryLevel(const std::string &title, const std::string &severity)
{
    const std::string t = lower(title), s = lower(severity);
    if (startsWith(t, "green")) return -1;
    if (startsWith(t, "yellow")) return 1;
    if (startsWith(t, "orange")) return 2;
    if (startsWith(t, "red")) return 3;
    return s == "moderate" ? 1 : (s == "severe" ? 2 : (s == "extreme" ? 3 : 0));
}

// awareness_level is "2; yellow; Moderate": 1 green to 4 red.
int infoLevel(const std::string &info)
{
    size_t pos = 0;
    std::string p;
    while (nextElement(info, "parameter", &pos, &p))
        if (textOf(p, "valueName") == "awareness_level") {
            const int n = atoi(textOf(p, "value").c_str());
            if (n == 1) return -1;
            if (n >= 2 && n <= 4) return n - 1;
        }
    return entryLevel(std::string(), textOf(info, "severity"));
}

MaOutline readOutline(const std::string &s)
{
    MaOutline o;
    const char *p = s.c_str();
    while (*p) {
        char *e;
        const double lat = strtod(p, &e);
        if (e == p || *e != ',') break;
        p = e + 1;
        const double lon = strtod(p, &e);
        if (e == p) break;
        o.push_back(std::make_pair(lat, lon));
        p = e;
        while (isspace((unsigned char)*p)) ++p;
    }
    return o;
}

bool inside(const MaOutline &o, double lat, double lon)
{
    bool in = false;
    for (size_t i = 0, k = o.size() - 1; i < o.size(); k = i++)
        if ((o[i].first > lat) != (o[k].first > lat)
            && lon < (o[k].second - o[i].second) * (lat - o[i].first) / (o[k].first - o[i].first) + o[i].second)
            in = !in;
    return in;
}

bool digits(const std::string &s, size_t at, size_t n, int *out)
{
    if (at + n > s.size()) return false;
    *out = 0;
    for (size_t i = at; i < at + n; ++i) {
        if (!isdigit((unsigned char)s[i])) return false;
        *out = *out * 10 + (s[i] - '0');
    }
    return true;
}

// Lower case without accents: enough for the Latin letters U+00C0 to U+021B in the area names.
std::string fold(const std::string &s)
{
    static const char *latin1 = // U+00C0 to U+00FF
        "aaaaaaaceeeeiiiidnooooo ouuuuytsaaaaaaaceeeeiiiidnooooo ouuuuyty";
    static const char *latinA = // U+0100 to U+017F
        "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllll"
        "lllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (c < 128) {
            out += char(tolower(c));
        } else if (c >= 0xc3 && c <= 0xc8 && i + 1 < s.size()) {
            const unsigned u = ((c & 0x1fu) << 6) | ((unsigned char)s[++i] & 0x3fu);
            if (u >= 0xc0 && u <= 0xff) out += latin1[u - 0xc0];
            else if (u >= 0x100 && u <= 0x17f) out += latinA[u - 0x100];
            else if (u == 0x218 || u == 0x219) out += 's';
            else if (u == 0x21a || u == 0x21b) out += 't';
            else out += '?';
        } else {
            out += ' '; // e.g. a typographic apostrophe
            while (i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xc0) == 0x80) ++i;
        }
    }
    return out;
}

struct AreaKey {
    std::string name;
    bool city, land; // "Stadt Karlsruhe" and "Kreis Karlsruhe" are two areas
};

AreaKey areaKey(const std::string &text)
{
    static const char *cityWords[] = { "stadt", "stadtkreis", "kreisfreie", "hansestadt", "hanse", "universitatsstadt",
                                       "stadtgemeinde", 0 };
    static const char *landWords[] = { "kreis", "landkreis", "land", "umgebung", "okolie", 0 };
    static const char *otherWords[] = { "county", "province", "provincia", "region", "district", "distrito", "municipality",
                                        "municipiul", "mun", "departement", "politischer", "bezirk", "bundesland", "freie",
                                        "und", "de", "di", "do", "da", "la", "of", "the", "e", "a", "d", "l", "state", "city", 0 };
    AreaKey k;
    k.city = k.land = false;
    const std::string s = fold(text) + " ";
    std::string word;
    for (size_t i = 0; i < s.size(); ++i) {
        if (isalnum((unsigned char)s[i])) {
            word += s[i];
            continue;
        }
        if (word.empty()) continue;
        bool skip = false;
        for (int w = 0; cityWords[w]; ++w)
            if (word == cityWords[w]) skip = k.city = true;
        for (int w = 0; landWords[w]; ++w)
            if (word == landWords[w]) skip = k.land = true;
        for (int w = 0; otherWords[w]; ++w)
            if (word == otherWords[w]) skip = true;
        if (!skip) k.name += (k.name.empty() ? "" : " ") + word;
        word.clear();
    }
    if (k.city && k.land) k.city = k.land = false; // "Kreis und Stadt Karlsruhe" is both
    return k;
}

} // namespace

const MaCountry *maCountryForZone(const std::string &zone)
{
    for (size_t i = 0; i < sizeof(kCountries) / sizeof(kCountries[0]); ++i)
        if (zone == kCountries[i].zone) return &kCountries[i];
    return 0;
}

std::string maFeedUpdated(const std::string &start)
{
    const size_t entry = start.find("<entry");
    return textOf(start.substr(0, entry), "updated");
}

MaFeed maParseFeed(const std::string &xml)
{
    MaFeed f;
    if (xml.find("<feed") == std::string::npos) {
        f.error = "not a feed";
        return f;
    }
    if (xml.find("</feed>") == std::string::npos) {
        f.error = "file is cut off";
        return f;
    }
    f.updated = maFeedUpdated(xml);
    size_t pos = 0;
    std::string e;
    while (nextElement(xml, "entry", &pos, &e)) {
        const std::string status = lower(textOf(e, "status")), type = lower(textOf(e, "message_type"));
        if ((!status.empty() && status != "actual") || type == "cancel" || type == "ack" || type == "error")
            continue;
        MaEntry m;
        m.level = entryLevel(textOf(e, "title"), textOf(e, "severity"));
        if (m.level < 0)
            continue;
        m.id = textOf(e, "identifier");
        m.area = textOf(e, "areaDesc");
        m.event = textOf(e, "event");
        m.sent = textOf(e, "sent");
        m.onset = textOf(e, "onset");
        m.expires = textOf(e, "expires");
        size_t p = 0;
        std::string inner, tag;
        while (m.url.empty() && nextElement(e, "link", &p, &inner, &tag))
            if (tag.find("application/cap+xml") != std::string::npos) {
                const size_t h = tag.find("href=\"");
                if (h != std::string::npos) m.url = unescape(tag.substr(h + 6, tag.find('"', h + 6) - h - 6));
            }
        f.entries.push_back(m);
    }
    f.ok = true;
    return f;
}

MaCap maParseCap(const std::string &xml)
{
    MaCap c;
    if (xml.find("</") == std::string::npos || xml.find("alert>") == std::string::npos) {
        c.error = "not a complete CAP file";
        return c;
    }
    c.sent = textOf(xml.substr(0, xml.find("info>")), "sent");
    size_t pos = 0;
    std::string x;
    std::vector<std::string> infos, languages;
    std::string want;
    while (nextElement(xml, "info", &pos, &x)) {
        infos.push_back(x);
        languages.push_back(textOf(x, "language"));
        if (infos.size() == 1 || (startsWith(lower(languages.back()), "en") && !startsWith(lower(want), "en")))
            want = languages.back();
    }
    for (size_t i = 0; i < infos.size(); ++i) {
        if (languages[i] != want) continue;
        MaInfo m;
        m.language = languages[i];
        m.level = infoLevel(infos[i]);
        m.event = textOf(infos[i], "event");
        m.headline = textOf(infos[i], "headline");
        m.description = textOf(infos[i], "description");
        m.instruction = textOf(infos[i], "instruction");
        m.sender = textOf(infos[i], "senderName");
        m.onset = textOf(infos[i], "onset");
        if (m.onset.empty()) m.onset = textOf(infos[i], "effective");
        m.expires = textOf(infos[i], "expires");
        size_t p = 0;
        std::string a, o;
        while (nextElement(infos[i], "area", &p, &a)) {
            MaArea area;
            area.name = textOf(a, "areaDesc");
            size_t q = 0;
            while (nextElement(a, "polygon", &q, &o)) {
                const MaOutline line = readOutline(trim(o));
                if (line.size() >= 3) area.outlines.push_back(line);
            }
            m.areas.push_back(area);
        }
        c.infos.push_back(m);
    }
    c.ok = !c.infos.empty();
    if (!c.ok) c.error = "no information in the CAP file";
    return c;
}

MaCover maCovers(const MaInfo &info, double lat, double lon)
{
    bool all = !info.areas.empty();
    for (size_t i = 0; i < info.areas.size(); ++i) {
        for (size_t k = 0; k < info.areas[i].outlines.size(); ++k)
            if (inside(info.areas[i].outlines[k], lat, lon)) return MaHere;
        all = all && !info.areas[i].outlines.empty();
    }
    return all ? MaNotHere : MaCannotTell;
}

bool maSameArea(const std::string &areaName, const std::string &adminName)
{
    const AreaKey want = areaKey(adminName);
    if (want.name.empty()) return false;
    // "Alb-Donau-Kreis und Stadt Ulm", "Kreis Aurich - Küste", "A, B, C", "A | B"
    static const char *seps[] = { " und ", " - ", ",", "|", ";", 0 };
    std::vector<std::string> parts(1, areaName);
    for (int s = 0; seps[s]; ++s)
        for (size_t i = 0; i < parts.size(); ++i) {
            const size_t p = parts[i].find(seps[s]);
            if (p == std::string::npos) continue;
            parts.push_back(parts[i].substr(p + strlen(seps[s])));
            parts[i] = parts[i].substr(0, p);
        }
    parts.push_back(areaName);
    for (size_t i = 0; i < parts.size(); ++i) {
        const AreaKey k = areaKey(parts[i]);
        if (k.name == want.name && !(k.city && want.land) && !(k.land && want.city)) return true;
    }
    return false;
}

long long maTime(const std::string &s)
{
    int y, mo, d, h, mi, sec = 0;
    if (!digits(s, 0, 4, &y) || !digits(s, 5, 2, &mo) || !digits(s, 8, 2, &d) || !digits(s, 11, 2, &h)
        || !digits(s, 14, 2, &mi) || mo < 1 || mo > 12)
        return -1;
    size_t p = 16;
    if (p < s.size() && s[p] == ':' && digits(s, 17, 2, &sec)) p = 19;
    if (p < s.size() && s[p] == '.')
        for (++p; p < s.size() && isdigit((unsigned char)s[p]);) ++p;
    int zh = 0, zm = 0, sign = 0;
    if (p < s.size() && (s[p] == '+' || s[p] == '-')) {
        sign = s[p] == '+' ? 1 : -1;
        if (!digits(s, p + 1, 2, &zh)) return -1;
        digits(s, p + (p + 3 < s.size() && s[p + 3] == ':' ? 4 : 3), 2, &zm);
    }
    // Days since 1970 in the Gregorian calendar, with the year starting in March.
    const long long yy = mo <= 2 ? y - 1 : y;
    const long long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long long days = yy * 365 + yy / 4 - yy / 100 + yy / 400 + doy - 719468;
    return days * 86400 + h * 3600 + mi * 60 + sec - sign * (zh * 3600 + zm * 60);
}

std::string maTimeText(const std::string &s)
{
    if (maTime(s) < 0) return s;
    const size_t p = s.find_first_of("+-", 16);
    std::string zone = p == std::string::npos ? "" : s.substr(p);
    if (zone.size() >= 3 && zone.find_first_not_of("+-0:") == std::string::npos) zone.clear();
    return s.substr(0, 10) + " " + s.substr(11, 5) + " (UTC" + zone + ")";
}
