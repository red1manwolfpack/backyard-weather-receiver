# Changes

## After 1.2.2: phone page only
- The phone page no longer shows the station ID, so sharing a screenshot doesn't point to the station's place on the map.

## 1.2.2 (receiver), December 2026
Closes gaps in the weather alerts. The phone page has these too.
- County-wide alerts for the other half of a county show as "Nearby". Asking the Weather Service for a county returns both halves.
- Warnings come before watches, and watches before advisories. A nearby tornado warning is no longer hidden by a watch.
- "+1 more" shows when several alerts are active. Tap the alert to see the next one.
- The top alert also shows on the night view and over the radar.
- Alerts are checked every minute instead of every five. A failed check keeps the last known alerts, and after 15 minutes without a successful check the display says "Can't check for weather alerts".
- After a power cut, the forecast and alerts retry every minute until the internet is back.

## 1.2.1 (receiver), December 2026
Smarter alerts and a tidier top row. The phone page has these too.
- The status buttons sit in one row at the top, lined up with the cards below them. During a weather alert, the alert takes the wide middle spot, the station number is hidden, and the battery shows only when it is low. Long alerts shrink to fit.
- An open display reloads itself after the receiver is updated (`v` in `data.json` is the page's version).
- The strip some iPads leave below the page now matches the background.
- The left column is spaced evenly from the top of the cards to the bottom, so the moon stays clear of the chart box.
- The low-battery message now updates right away while an alert is showing.
- Alerts for the station's own location come first. Storm and flood warnings are checked against their drawn boundary (within a mile counts as inside). A warning elsewhere in the county shows as "Nearby" in a quieter color, and only when there is none for the station itself. A nearby tornado warning stays orange and outranks the station's own advisories. If the boundary can't be read, the alert shows in full.
- Alerts use the station's own county and forecast zone, even when its rounded location lands on the water.
- The barometer trend line is shorter, so it no longer gets cut off.
- Long alerts wrap on phones instead of touching the edge.

## 1.2.0 (receiver) and 1.0.1 (indoor sensor), December 2026
The rain radar is on the receiver's display and the phone page. Indoor sensor 1.0.1 works the same as 1.0.0; it was only rebuilt.
- Full-screen rain radar: swipe left on the main screen to open it, swipe right or tap Back to close. A one-hour loop from the National Weather Service, updated about every 2 minutes, on a map centered on your station. A Radar button appears on the Rain card while it is raining or snowing and for 30 minutes after. Zoom with the + and − buttons or by pinching (four levels, about 640 to 80 miles across on a 1024-pixel-wide screen), always centered on your station. It returns to the weather after 10 minutes untouched and never covers the night view. Lower 48 states only.
- Optional `custom_page_title` in `private.ini` (under `[env]`) sets your own browser-tab title when you build the receiver yourself. The standard title is unchanged.

## Phone page, December 2026
- New phone page at `docs/phone/` (https://red1manwolfpack.github.io/backyard-weather-receiver/phone/): the same dashboard, reading any station from the Weather Underground API with the owner's free read-only API key, so it works away from home. One-time setup screen; the station ID and key are saved on the device and carried in the page link (after the `#`, which is never sent to GitHub), so "Share link" lets family open it with nothing to type. 24-hour charts and today's high and low come from Weather Underground's 5-minute history.
- Optional page name on the setup screen, carried in the shared link, used for the page title and the share message. The link preview in Messages shows the page's fixed title, "Home Weather".
- Units choice on the setup screen: US (°F, mph, inches) or Metric (°C, km/h, mm, hPa, 24-hour clock), carried in the shared link.
- Works worldwide: outside the US (where the National Weather Service has no forecast) the 7-day forecast and current sky come from Open-Meteo. Weather alerts stay US only.
- Its own Home Screen icon (sky, sun and cloud), drawn by `tools/make_icon.py`. A short Station Key typed by mistake gets a clear warning, and is never saved or sent.
- Built from `web/index.html` by `tools/make_phone.py`, so both pages share one design. The receiver's own page is unchanged, apart from chart headings wrapping on narrow screens instead of being cut off.

## 1.1.0 (receiver) and 1.0.0 (indoor sensor), December 2026

**New: optional indoor sensor**
- No-soldering Wi-Fi indoor sensor (`indoor-sensor/`): Adafruit QT Py ESP32-S2 with a BME280 on its STEMMA QT socket. It joins Wi-Fi (setup network "Indoor-Sensor-Setup"), finds the receiver by itself over mDNS (`_weatherrx._tcp`) and sends temperature, humidity and pressure every minute to the receiver's `/indoor` address. The receiver clears indoor readings after 10 minutes without one.
- Status light: green = reading sent, red = receiver not reached, purple = sensor not found, blue = setup mode.
- Install button for the indoor sensor on the install page.

**Display**
- Weather description built from three parts: rain or snow (own rain gauge first, then the nearest airport), sky (from the airport's measured cloud layers; "Fog" only under 1 mile visibility, "Hazy" at 1–3 miles) and wind ("Breezy" at 15+ mph or 25+ mph gusts, "Windy" at 20+ or 30+, using the higher of the station and the airport). The background clouds follow the same sky reading, including at night.
- National Weather Service alert banner for warnings and advisories in your county (land zones only, not marine).
- Wind chart shows the 15-minute average (solid) and the strongest gust in each 15 minutes (dotted gold). Gusts are saved in the receiver's history.
- Today's rain total turns amber when it has rained; today's peak gust turns amber at 25 mph or more.
- Larger text throughout, for reading from across a room. Shorter chart headings and descriptions so they stay on one line.
- Indoors card label "Temperature · Humidity".

**Docs**
- README: displays that have been tested, prompts for fine-tuning the display for other screens, both indoor-sensor options (no soldering, or soldered to the receiver), wind-direction troubleshooting, and a tip for hiding the iPad's status bar.

## 1.0.0, December 2026
- First release: Davis Vantage Pro2 receiver for the LilyGO T3 LoRa32 V1.6.1 (915 MHz), tablet weather display, Weather Underground uploads, settings page and Weather-Setup hotspot, one-click install page.
