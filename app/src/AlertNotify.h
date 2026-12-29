// SPDX-License-Identifier: MIT
// Decides which warnings are new, so that each one is notified once. Plain C++, tested on a PC.
#ifndef ALERTNOTIFY_H
#define ALERTNOTIFY_H

#include "AlertParser.h"

#include <map>
#include <string>
#include <vector>

// "<scope>|<event>" -> highest level already notified.
// scope: "now" for the alarm of the moment, else the day the outlook is for ("20261226"). Tomorrow's
// warning is thus not repeated when the same one is in the next day's "today" file.
typedef std::map<std::string, int> SeenWarnings;

// The items of one area that are new, or have a higher level than before; adds them to *seen.
// An alarm that is no longer in the "now" file is forgotten: if it comes back, it is new.
std::vector<AlertItem> newWarnings(const std::string &scope, const std::vector<AlertItem> &items, SeenWarnings *seen);

// Orange or red: worth a pop-up over whatever is on the screen.
bool isSevere(const AlertItem &item);

// Drops the days before today ("yyyyMMdd").
void forgetOldDays(const std::string &today, SeenWarnings *seen);

#endif
