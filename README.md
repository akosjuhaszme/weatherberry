# WeatherBerry

Native BlackBerry 10 (Cascades) weather app. Small and keyless: forecasts come from [Open-Meteo.com](https://open-meteo.com/) (free for non-commercial use, data under CC BY 4.0), no account or API key.

Status: **0.2.0 alpha**
- Search a city or town and save several places; tap one to show it, hold to remove.
- Current conditions (temperature, feels like, wind, humidity, precipitation), the next 24 hours and 7 days.
- The last forecast is shown at once on start (also offline) and refreshed every 30 minutes while the app runs.
- HTTPS through a bundled Mbed TLS (TLS 1.2/1.3), because BB10's own TLS stack is too old for many servers.
- Log page (swipe-down menu) with Copy, for problem reports.

Planned: current GPS location, an Active Frame on the home screen, °F option.

Requires a rooted BlackBerry 10 phone with Development Mode to sideload the unsigned `.bar` from the CI artifact `weatherberry-dev-bar`.

Third-party: Mbed TLS (Apache-2.0, license bundled in the .bar), Mozilla CA root list (MPL-2.0). Weather icons are drawn for this project.

License: MIT.
