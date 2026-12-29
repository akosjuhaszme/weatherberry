// SPDX-License-Identifier: MIT
#include "../app/src/AlertNotify.h"
#include <iostream>

static int fails = 0;
#define CHECK(x) do { if (!(x)) { ++fails; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

static std::vector<AlertItem> one(const char *event, int level)
{
    AlertItem i;
    i.event = event;
    i.level = level;
    return std::vector<AlertItem>(1, i);
}

int main()
{
    const std::vector<AlertItem> none;
    SeenWarnings seen;
    // Tomorrow's outlook, then the same day as "today".
    CHECK(newWarnings("20261226", one("fog", 1), &seen).size() == 1);
    CHECK(newWarnings("20261226", one("fog", 1), &seen).empty());
    CHECK(newWarnings("20261226", none, &seen).empty() && newWarnings("20261226", one("fog", 1), &seen).empty());
    CHECK(newWarnings("20261226", one("fog", 2), &seen).size() == 1); // raised
    CHECK(newWarnings("20261226", one("fog", 1), &seen).empty());     // lowered
    CHECK(newWarnings("20261226", one("fog", 2), &seen).empty());
    CHECK(newWarnings("20261226", one("wind", 1), &seen).size() == 1);
    CHECK(newWarnings("20261227", one("fog", 1), &seen).size() == 1);
    // The alarm of the moment: new again once it was over; it leaves the days alone.
    CHECK(newWarnings("now", one("fog", 1), &seen).size() == 1);
    CHECK(newWarnings("now", one("fog", 1), &seen).empty());
    CHECK(newWarnings("now", none, &seen).empty());
    CHECK(newWarnings("now", one("fog", 1), &seen).size() == 1);
    CHECK(newWarnings("20261226", one("fog", 2), &seen).empty());
    // Level unknown.
    CHECK(newWarnings("now", one("", 0), &seen).size() == 1 && newWarnings("now", one("", 0), &seen).empty());
    forgetOldDays("20261227", &seen);
    CHECK(seen.count("20261227|fog") && !seen.count("20261226|fog") && !seen.count("20261226|wind") && seen.count("now|"));
    CHECK(!isSevere(one("wind", 0)[0]) && !isSevere(one("wind", 1)[0]));
    CHECK(isSevere(one("wind", 2)[0]) && isSevere(one("wind", 3)[0]));
    std::cout << (fails ? "AlertNotify: FAILED\n" : "AlertNotify: ok\n");
    return fails ? 1 : 0;
}
