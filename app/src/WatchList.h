// SPDX-License-Identifier: MIT
// What the app hands over to its background program: the saved places and the pop-up switch,
// as plain text in a file of their own. The background program did not find the places in the
// app's own settings on the phone, while small files like this one are read by both.
#ifndef WATCHLIST_H
#define WATCHLIST_H

#include <QString>
#include <QVariantList>

// The app calls these. places: maps with "name", and "lat", "lon", "tz" where known.
void saveWatchList(const QVariantList &places, int current);
void saveWatchPopup(bool on);

bool watchPopup();

struct WatchedPlace {
    QString name;
    int district, county; // 0 = there is no place to watch
    QString why;          // then the reason
    WatchedPlace() : district(0), county(0) {}
};

// The place on the screen, else the first saved one in Hungary. The one on the screen can be
// "My location" without a position (the phone found none), or be abroad.
WatchedPlace watchedPlace();

#endif
