// SPDX-License-Identifier: MIT
// HungaroMet's open warning files: which area a place is in, and fetching the newest file.
// Shared by the app and its background program.
#ifndef HUNGAROMET_H
#define HUNGAROMET_H

#include <QString>
#include <string>

enum MetFeed { MetNow, MetToday, MetTomorrow, MetText, MetFeedCount };

struct MetFile {
    std::string name;  // in: the last one read; out: the newest on the server
    std::string body;  // its unpacked content; empty = not fetched again (file unchanged)
    std::string error;
};

// Codes used in the files, or false (and 0) outside Hungary.
bool hungarianArea(double lat, double lon, const QString &timezone, int *district, int *county);

// Blocking. False if there is no connection, so that the caller need not try the others.
bool fetchMetFile(MetFeed feed, MetFile *file);
const char *metPrefix(MetFeed feed);

QString levelName(int level);
// HungaroMet's names for the kinds of warning (the list in its own files), in English.
QString englishEvent(const std::string &event);

#endif
