// SPDX-License-Identifier: MIT
// Host test: bash tests/run.sh. The *_quiet files are real HungaroMet files (2026-12-24);
// wchx_fog.xml is the first real file with a warning (2026-12-25); the other warning variants are made up.
#include "../app/src/AlertParser.h"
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
static int flagged(const AlertDoc &d)
{
    int n = 0;
    for (size_t i = 0; i < d.areas.size(); ++i) n += !d.areas[i].items.empty();
    return n;
}
// Exactly one item in the area, with this event and level, and no other area touched.
static bool only(const AlertDoc &d, const char *code, const char *event, int level)
{
    const AlertArea *a = d.area(code);
    return d.ok && !d.unreadable && flagged(d) == 1 && a && a->items.size() == 1
        && a->items[0].event == event && a->items[0].level == level;
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "tests/data";
    const std::string wa = slurp(dir + "/wahx_quiet.xml"), wb = slurp(dir + "/wbhx_quiet.xml");

    AlertDoc d = parseAlertXml(wa);
    CHECK(d.ok && !d.unreadable && d.areas.size() == 175 && flagged(d) == 0);
    CHECK(d.area("606") && d.area("606")->name == "Szegedi");
    CHECK(d.expires == "visszavonásig" && d.issuedCode == "2026-12-24 04:42:58");
    d = parseAlertXml(wb);
    CHECK(d.ok && !d.unreadable && d.areas.size() == 19 && flagged(d) == 0 && d.expires == "20261224");

    const std::string fog = slurp(dir + "/wchx_fog.xml");
    d = parseAlertXml(fog);
    CHECK(d.areas.size() == 19 && only(d, "12", "Tartós, sűrű köd", 1));
    CHECK(d.area("12") && d.area("12")->items[0].description == "Tartós (> 6 óra) sűrű köd (látástávolság pár száz méter) várható.");
    CHECK(d.area("13") && d.area("13")->items.empty());
    // Two kinds in one area, two areas in one warning, a missing level.
    d = parseAlertXml(swap(fog, "</info>", "</info><info><event code=\"b\"></event><level code=\"2\">2</level></info>"));
    CHECK(!d.unreadable && d.area("12")->items.size() == 2 && d.area("12")->items[1].event == "Széllökés" && d.area("12")->items[1].level == 2);
    d = parseAlertXml(swap(fog, "<info>", "<areadesc code=\"13\">Pest</areadesc><info>"));
    CHECK(!d.unreadable && flagged(d) == 2 && d.area("13")->items[0].level == 1);
    CHECK(only(parseAlertXml(swap(fog, "<level code=\"1\">1</level>", "")), "12", "Tartós, sűrű köd", 0));
    CHECK(parseAlertXml(swap(fog, "<areadesc code=\"12\">", "<areadesc code=\"99\">")).unreadable);
    CHECK(parseAlertXml(swap(fog, "<info>", "<other/><info>")).unreadable);

    const std::string pest = "<msgArea code=\"13\">Pest</msgArea>";
    // Other plausible layouts.
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<warning code=\"b\" level=\"2\"/></msgArea>")), "13", "Széllökés", 2));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<event name=\"wind\" level=\"3\">Széllökés</event></msgArea>")), "13", "Széllökés", 3));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<events><event><type>g</type><level>1</level></event></events></msgArea>")), "13", "Havazás", 1));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<level code=\"h\">1</level></msgArea>")), "13", "Tartós, sűrű köd", 1));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\" wind=\"2\" ts=\"0\">Pest</msgArea>")), "13", "Széllökés", 2));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<fzra>red</fzra></msgArea>")), "13", "Ónos eső", 3));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\" level=\"2\">Pest</msgArea>")), "13", "", 2));
    d = parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<w code=\"a\" level=\"1\"/><w code=\"b\" level=\"2\"/></msgArea>"));
    CHECK(d.area("13")->items.size() == 2 && d.area("13")->items[1].level == 2 && d.area("13")->items[0].event == "Zivatar");
    // Unknown layouts must never look quiet.
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\" foo=\"bar\">Pest</msgArea>")), "13", "", 0));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<x/></msgArea>")), "13", "", 0));
    CHECK(only(parseAlertXml(swap(wb, pest, "<msgArea code=\"13\">Pest<w id=\"0\" type=\"wind\"/></msgArea>")), "13", "Széllökés", 0));
    CHECK(parseAlertXml(swap(wb, "</msgAreas>", "</msgAreas><warnings><w area=\"13\"/></warnings>")).unreadable);
    CHECK(parseAlertXml(swap(wb, "<leveloverone>no", "<leveloverone>yes")).unreadable);
    CHECK(parseAlertXml(swap(wb, "name=\"wind\">Széllökés", "name=\"wind\">Széllökés<area>13</area>")).unreadable);
    // Damaged or non-live files are errors, not "quiet".
    CHECK(!parseAlertXml(wb.substr(0, wb.size() / 2)).ok);
    CHECK(!parseAlertXml("").ok && !parseAlertXml("<html></html>").ok);
    CHECK(!parseAlertXml(swap(wb, "<status>actual", "<status>test")).ok);

    std::string out;
    const std::string zip = slurp(dir + "/wbhx_quiet.xml.zip");
    CHECK(unzipFirst(zip, &out) && out == wb);
    CHECK(!unzipFirst(zip.substr(0, 400), &out) && !unzipFirst("", &out) && !unzipFirst(std::string(50, 'x'), &out));
    std::string bad = zip;
    bad[300] = char(bad[300] ^ 0x55);
    CHECK(!unzipFirst(bad, &out));

    const std::string list = "<a href=\"Leiras-w_hx.pdf\">x</a><a href=\"wbhx20261224_0849.xml.zip\">wbhx20261224_0849.xml.zip</a>"
                             "<a href=\"wbhx20261223_2005.xml.zip\">a</a> wbhx20261225_xxxx.xml.zip wbhx2026";
    CHECK(newestFile(list, "wbhx", ".xml.zip") == "wbhx20261224_0849.xml.zip");
    CHECK(newestFile(list, "wahx", ".xml.zip") == "");

    std::cout << (fails ? "FAILED\n" : "ok\n");
    return fails ? 1 : 0;
}
