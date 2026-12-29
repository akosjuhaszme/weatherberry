// SPDX-License-Identifier: MIT
#include "AlertNotify.h"

std::vector<AlertItem> newWarnings(const std::string &scope, const std::vector<AlertItem> &items, SeenWarnings *seen)
{
    std::vector<AlertItem> fresh;
    SeenWarnings current;
    for (size_t i = 0; i < items.size(); ++i) {
        const std::string key = scope + "|" + items[i].event;
        const int level = items[i].level > 0 ? items[i].level : 1; // level unknown: still a warning
        const SeenWarnings::const_iterator old = seen->find(key);
        int highest = old == seen->end() ? 0 : old->second;
        if (level > highest) {
            fresh.push_back(items[i]);
            highest = level;
        }
        (*seen)[key] = highest;
        current[key] = highest;
    }
    if (scope == "now")
        for (SeenWarnings::iterator it = seen->begin(); it != seen->end();) {
            if (it->first.compare(0, 4, "now|") == 0 && !current.count(it->first))
                seen->erase(it++);
            else
                ++it;
        }
    return fresh;
}

void forgetOldDays(const std::string &today, SeenWarnings *seen)
{
    for (SeenWarnings::iterator it = seen->begin(); it != seen->end();) {
        const std::string scope = it->first.substr(0, it->first.find('|'));
        if (scope != "now" && scope < today)
            seen->erase(it++);
        else
            ++it;
    }
}

bool isSevere(const AlertItem &item)
{
    return item.level >= 2;
}
