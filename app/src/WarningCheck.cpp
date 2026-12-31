// SPDX-License-Identifier: MIT
#include "WarningCheck.h"
#include "AlertNotify.h"
#include "AlertParser.h"
#include "HungaroMet.h"

#include <QDate>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

static std::string toStd(const QString &s) { return std::string(s.toUtf8().constData()); }
static QString fromStd(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }

// The place to watch: the one on the screen, else the first saved one in Hungary. The one on the
// screen can be "My location" without a position (the phone found none), or be abroad.
static bool findPlace(const QSettings &app, QString *name, int *district, int *county)
{
    QVariantList places = app.value("places").toList();
    const int current = app.value("currentPlace", 0).toInt();
    if (current > 0 && current < places.size())
        places.prepend(places.at(current));
    for (int i = 0; i < places.size(); ++i) {
        const QVariantMap p = places.at(i).toMap();
        if (p.contains("lat") && hungarianArea(p.value("lat").toDouble(), p.value("lon").toDouble(),
                                               p.value("tz").toString(), district, county)) {
            *name = p.value("name").toString();
            return true;
        }
    }
    return false;
}

WarningResult checkWarnings(const QSettings &app, QSettings *state, const volatile int *cancel)
{
    WarningResult result;
    QString place;
    int district = 0, county = 0;
    if (!findPlace(app, &place, &district, &county)) {
        result.summary = QObject::tr("no saved place in Hungary, nothing was checked");
        return result;
    }

    SeenWarnings seen;
    const bool sameArea = state->value("area").toInt() == district;
    if (sameArea) {
        const QVariantMap saved = state->value("seen").toMap();
        for (QVariantMap::const_iterator it = saved.begin(); it != saved.end(); ++it)
            seen[toStd(it.key())] = it.value().toInt();
    }
    const QDate date = QDate::currentDate();
    const std::string today = toStd(date.toString("yyyyMMdd"));
    forgetOldDays(today, &seen);

    QStringList lines, severe;
    QString firstEvent;
    QStringList errors;
    int files = 0;
    QVariantMap names; // of the files read; empty = read it again next time
    for (int i = MetNow; i <= MetTomorrow; ++i) {
        const MetFeed feed = MetFeed(i);
        const QString key = QString("file/") + metPrefix(feed);
        MetFile file;
        if (sameArea)
            file.name = toStd(state->value(key).toString());
        const bool online = fetchMetFile(feed, &file);
        if (file.error.empty() && !file.body.empty()) {
            const AlertDoc doc = parseAlertXml(file.body);
            const AlertArea *area = doc.area(toStd(QString::number(feed == MetNow ? district : county)));
            if (!doc.ok)
                file.error = doc.error;
            else if (doc.unreadable || !area)
                file.error = "a warning this app cannot read";
            else if (feed == MetNow || (doc.expires.size() == 8 && doc.expires >= today)) {
                const std::vector<AlertItem> fresh = newWarnings(feed == MetNow ? "now" : doc.expires, area->items, &seen);
                const QString when = feed == MetNow ? QObject::tr("Now")
                                   : doc.expires == today ? QObject::tr("Today") : QObject::tr("Tomorrow");
                for (size_t k = 0; k < fresh.size(); ++k) {
                    const QString event = fresh[k].event.empty() ? QObject::tr("Warning") : englishEvent(fresh[k].event);
                    const QString text = QString("%1 (%2)").arg(event, levelName(fresh[k].level));
                    if (firstEvent.isEmpty())
                        firstEvent = text;
                    lines << QString("%1: %2, %3").arg(when, text,
                        (feed == MetNow ? QObject::tr("%1 district") : QObject::tr("%1 county")).arg(fromStd(area->name)));
                    if (isSevere(fresh[k]))
                        severe << lines.last();
                }
            }
        }
        if (file.error.empty()) {
            ++files;
            names[key] = fromStd(file.name);
        } else {
            errors << fromStd(file.error);
            names[key] = QString();
        }
        if (cancel && *cancel)
            return result;
        if (!online)
            break;
    }

    for (int i = MetNow; i <= MetTomorrow; ++i) {
        const QString key = QString("file/") + metPrefix(MetFeed(i));
        if (names.contains(key) || !sameArea) // not reached, but of another area: read it next time
            state->setValue(key, names.value(key).toString());
    }
    QVariantMap saved;
    for (SeenWarnings::const_iterator it = seen.begin(); it != seen.end(); ++it)
        saved[fromStd(it->first)] = it->second;
    state->setValue("seen", saved);
    state->setValue("area", district);

    if (!lines.isEmpty()) {
        result.title = QObject::tr("Weather warning: %1").arg(firstEvent);
        result.body = lines.join("\n") + "\n" + QObject::tr("Source: HungaroMet. Open WeatherBerry for the original text.");
        result.severe = severe.join("\n");
    }
    result.failed = !errors.isEmpty();
    if (result.failed)
        result.summary = QObject::tr("%1 of 3 files read, %2").arg(files).arg(errors.first());
    else
        result.summary = lines.isEmpty() ? QObject::tr("no new warning") : QObject::tr("notified: %1").arg(lines.join("; "));
    result.summary = place + ": " + result.summary;
    return result;
}
