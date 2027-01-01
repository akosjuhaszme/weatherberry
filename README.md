# WeatherBerry

Native BlackBerry 10 (Cascades) weather app. Small and keyless: forecasts come from [Open-Meteo.com](https://open-meteo.com/) (free for non-commercial use, data under CC BY 4.0), no account or API key.

<p>
  <img src="docs/screenshots/current.png" width="270" alt="Current weather">
  <img src="docs/screenshots/hourly.png" width="270" alt="Hourly forecast">
  <img src="docs/screenshots/7-days.png" width="270" alt="7-day forecast">
</p>

Status: **0.8.0 alpha**
- Search a city or town and save several places; tap one to show it, hold to remove.
- Current conditions (temperature, feels like, wind, humidity, precipitation), the next 24 hours and 7 days.
- The last forecast is shown at once on start (also offline) and refreshed every 30 minutes while the app runs.
- HTTPS through a bundled Mbed TLS (TLS 1.2/1.3), because BB10's own TLS stack is too old for many servers.
- Official weather warnings for places in Hungary (HungaroMet open data): a coloured bar on the Current tab, and a page with the alarm for the district, the county outlook for today and tomorrow, and HungaroMet's own text. Checked every 10 minutes while the app is open.
- Official warnings for places in the other European countries of [MeteoAlarm](https://www.meteoalarm.org): the same bar, and a page with the issuing service's own text (the English version where there is one, which was so for every country checked; Spain's descriptions are in Spanish). Checked every 4 minutes while the app is open. A place is matched to a warning by the published outline or by the name of its administrative area; where neither works, the app says so and lists all the areas that have a warning.
- Warning notifications in the Hub, also while the app is closed: a small background program looks for new HungaroMet warnings for the chosen place every hour (or every 30 minutes, or not at all) and reports each one once. Orange and red warnings also open a pop-up with "Open" and "Close" over whatever is on the screen (can be turned off; not tested on a phone yet). Only for places in Hungary; if the chosen place has no position or is abroad, the first saved place in Hungary is watched.
- My location: GPS, or indoors a Wi-Fi lookup through [beaconDB](https://beacondb.net/) (sends the addresses of nearby Wi-Fi networks; only when My location is on). BB10 apps cannot start a Wi-Fi scan, so the lookup depends on the list the phone happens to have. After a GPS fix on a Wi-Fi network, the app remembers where that network is, on the phone only.
- Active Frame: the minimised app shows the place, temperature and conditions on the home screen, with a coloured strip when there is a warning.
- Keys: N next place, P previous place, A add a place, D 7 days, W warnings, R refresh.
- Log page (swipe down > Settings > Open the log) with Copy, for problem reports.

Known limit: HungaroMet does not document how an active warning is written in its XML. The reader follows the first real one (dense fog, 2026-12-25, a county outlook) and shows a neutral "cannot read" bar for a layout it does not know, never "no warning". A district alarm has not been seen yet (the log keeps a sample).

Tests: `bash tests/run.sh`.

Requires a rooted BlackBerry 10 phone with Development Mode to sideload the unsigned `.bar` from [Releases](https://github.com/akosjuhaszme/weatherberry/releases) (every CI run also has it as the artifact `weatherberry-dev-bar`).

Third-party: Mbed TLS (Apache-2.0, license bundled in the .bar), Mozilla CA root list (MPL-2.0). Warnings: Database: Meteorological Database, HungaroMet Nonprofit Zrt. ([terms](https://odp.met.hu/ODP_General_Term_of_Use.pdf)); EUMETNET – MeteoAlarm ([terms](https://www.meteoalarm.org/en/live/page/terms-and-conditions), equivalent to CC BY 4.0 with extra requirements). Town and district coordinates: GeoNames (CC BY 4.0). Weather icons are drawn for this project.

License: MIT.

## Feedback

Swipe down from the top > *About* > *Bug report / feedback* is a short form that opens the phone's mail composer with your text and the app and phone version filled in. The app's log goes in only if you tick it, with names and links hidden, and nothing is sent until you press Send. You can also use the [form on GitHub](https://github.com/akosjuhaszme/weatherberry/issues/new/choose).
