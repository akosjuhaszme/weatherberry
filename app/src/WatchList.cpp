// SPDX-License-Identifier: MIT
#include "WatchList.h"
#include "HungaroMet.h"

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QVariantMap>

static const char *kApp = "WeatherBerry";
static const char *kFile = "WeatherBerryWatch"; // only written by the app

void saveWatchList(const QVariantList &places, int current)
{
    QSettings s(kApp, kFile);
    s.remove("place");
    s.setValue("count", places.size());
    s.setValue("current", current);
    for (int i = 0; i < places.size(); ++i) {
        const QVariantMap p = places.at(i).toMap();
        const QString key = QString("place/%1/").arg(i);
        s.setValue(key + "name", p.value("name").toString());
        if (p.contains("lat") && p.contains("lon")) {
            s.setValue(key + "lat", QString::number(p.value("lat").toDouble(), 'f', 6));
            s.setValue(key + "lon", QString::number(p.value("lon").toDouble(), 'f', 6));
        }
        s.setValue(key + "tz", p.value("tz").toString());
    }
    s.sync();
}

void saveWatchPopup(bool on)
{
    QSettings s(kApp, kFile);
    s.setValue("popup", on ? 1 : 0);
    s.sync();
}

bool watchPopup()
{
    return QSettings(kApp, kFile).value("popup", 1).toInt() != 0;
}

WatchedPlace watchedPlace()
{
    WatchedPlace result;
    const QSettings s(kApp, kFile);
    if (!s.contains("count")) {
        result.why = QObject::tr("open WeatherBerry once so that it hands over your places");
        return result;
    }
    const int count = s.value("count").toInt(), current = s.value("current").toInt();
    int located = 0;
    for (int n = -1; n < count; ++n) {
        const int i = n < 0 ? current : n;
        const QString key = QString("place/%1/").arg(i);
        if (i < 0 || i >= count || !s.contains(key + "lat"))
            continue;
        if (n >= 0)
            ++located;
        if (hungarianArea(s.value(key + "lat").toString().toDouble(), s.value(key + "lon").toString().toDouble(),
                          s.value(key + "tz").toString(), &result.district, &result.county)) {
            result.name = s.value(key + "name").toString();
            return result;
        }
    }
    result.district = result.county = 0;
    result.why = QObject::tr("no saved place in Hungary (%1 places, %2 with a position)").arg(count).arg(located);
    return result;
}
