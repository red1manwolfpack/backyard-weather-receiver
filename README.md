# Backyard Weather Receiver

Free software that turns a $27 LilyGO radio board into a receiver for your **Davis Vantage Pro2** outdoor unit. Your weather shows up on any tablet at home, like an old iPad, and goes to **Weather Underground**, so you can check your own backyard on your phone from anywhere.

No subscription, no Davis WeatherLink, no programming, and no soldering unless you choose the soldered indoor-sensor option.

![The weather display on an iPad](docs/display.jpg)

## What it does

- **Listens to your outdoor unit directly**, using the same radio signal your Davis console receives. You can keep your console running next to it, and it still works if your console has died.
- **A color weather display for any tablet** on your home Wi-Fi: temperature, humidity, a wind compass, rain totals, a 24-hour chart and the National Weather Service 7-day forecast. The background sky follows the time of day and the clouds, and shows rain or snow when it's falling.
- **A plain-English description** at the top left, like "Light Rain · Windy" or "Partly Cloudy". It's built from your own rain gauge and wind, plus the nearest airport's cloud and visibility report.
- **Rain radar (lower 48 states):** swipe left to see the last hour of National Weather Service radar around your station, and swipe right to go back. Zoom with **+** and **−** or by pinching. A **Radar** button appears on the Rain card when it's raining or snowing. Needs receiver version 1.2.0 or later.
- **Weather alerts (US):** an orange banner appears when the National Weather Service issues a warning or advisory for your location. One for another part of your county shows as "Nearby" in a quieter color. It checks every 5 minutes, so don't rely on it as your only source of warnings.
- **Wind you can read at a glance:** the current wind and 10-minute average, the strongest gust in the last 10 minutes, today's peak gust, and a 24-hour chart of average wind and gusts.
- **Today's rain and today's peak gust turn amber** when something happened (any rain, or gusts of 25 mph or more).
- **Night mode:** from 10 pm until sunrise the screen switches to a dim amber clock and temperature, so it can sit by your bed. Tap it to see everything.
- **Weather Underground uploads every 5 seconds**, so the free Weather Underground app on your phone shows your own station.
- **Optional indoor sensor** for indoor temperature, humidity and the barometer (see [Indoor sensor](#indoor-sensor)).

## Will it work with my station?

- **Yes, if you have a Davis Vantage Pro2 wireless station sold in the United States** (915 MHz). The age of the station doesn't matter: Davis has used the same radio signal since the Vantage Pro2 came out in 2004.
- **Not yet:** Vantage Pro2 stations sold outside the US use different radio frequencies, and the Vantage Vue hasn't been tested.
- It reads temperature, humidity, wind and rain. **UV and solar sensors aren't shown yet.**
- **Indoor temperature, indoor humidity and the barometer** are measured inside the Davis console, not the outdoor unit, so the receiver doesn't get them from your station. Add the optional [indoor sensor](#indoor-sensor) for those.

## What you need

| Item | About | Notes |
|---|---|---|
| **LilyGO T3 LoRa32 V1.6.1, 915 MHz**, with antenna | $27 | Sold on Amazon and AliExpress. Choose the **915 MHz** option, not 868 or 433. |
| **Micro-USB data cable** | $5 | Some cables only charge. A cable that came with a phone usually works. |
| **USB phone charger** | — | Powers the board once it's set up. Any charger works. |
| **A tablet for the display** | free | An old iPad works well. See [Displays](#displays) for what has been tested. |
| **A Windows or Mac computer with Chrome or Edge** | — | Needed once, to install the software. |

## Setting it up

**1. Find your transmitter ID.** On your Davis console, hold **DONE** and press the **–** button. The bottom line shows "RECEIVING FROM… STATION NO." followed by your number. Hold **DONE** to go back. Davis ships stations set to **1**. If your console no longer works, open the outdoor unit's transmitter box: DIP switches 1–3 set the ID, and all three off means ID 1.

**2. Screw the antenna onto the board.** Do this before the board ever gets power, and never run it without the antenna.

> **New in this version:** the one-click install and the Weather-Setup step below have not been tried by many people yet. If anything doesn't go as described, please open an issue on this page and it will be fixed.

**3. Install the software.**
1. Plug the board into your computer with the Micro-USB data cable.
2. Open the **[install page](https://red1manwolfpack.github.io/backyard-weather-receiver/)** in Chrome or Edge.
3. Click **Install on my board**, pick the device that mentions USB, and click **Connect**, then **Install**. The first time, tick **Erase device**.
4. Wait 1–2 minutes until it says the installation is complete.

**4. Connect it to your Wi-Fi.**
1. The board's small screen says **Setup needed**. You can now move it to a USB phone charger if you like.
2. On your phone, go to **Settings → Wi-Fi** and join the network **Weather-Setup**. The settings page should open by itself. If it doesn't, open your phone's web browser and go to **192.168.4.1**.
3. Fill in your home Wi-Fi name and password (2.4 GHz), your transmitter ID, and your location as latitude and longitude to two decimal places. In Google Maps, press and hold near your home to see the numbers. Weather Underground is optional.
4. Tap **Save and restart**, and put your phone back on your home Wi-Fi.
5. Within about 3 minutes, the board's screen shows your outdoor temperature and wind.

**5. Open the display.** On a tablet on the same home Wi-Fi, open the web browser and go to **weather.local**. If that doesn't open, type the number shown on the board's screen (it looks like `192.168.1.23`). On an iPad or iPhone, tap **Share → Add to Home Screen** to get a Weather icon that opens full-screen.

To change any setting later, tap **Settings** at the bottom of the display.

## Displays

The display is a web page served by the receiver, so any device with a modern web browser on your home Wi-Fi can open it. It was designed for a tablet in **landscape** (sideways).

| Device | Status |
|---|---|
| **iPad (5th generation, 9.7"), iPadOS 16, landscape, added to the Home Screen** | **Tested daily.** This is what the screenshot shows. |
| Other iPads with a 9.7"–11" screen, landscape | Should look the same; not tested. |
| Larger iPads (12.9") and 10" Android tablets | Should work, with more space around the cards; not tested. |
| Smaller tablets (7"–8"), Kindle Fire, phones | Not tested. Text may wrap or the layout may need adjusting. |
| Portrait (upright) | Not designed for it. |

**Fine-tuning it for your screen.** If something doesn't fit, you can ask an AI assistant such as Claude to adjust `web/index.html` for you, then build and install your own copy (see [For tinkerers](#for-tinkerers)). Say exactly which screen you have. Some prompts to start from:

- "Here is `web/index.html` from the Backyard Weather Receiver. It was designed for a 1024×768 iPad in landscape. Adjust the layout so everything fits on a **[your device and size, e.g. 8-inch Amazon Fire HD 8, 1280×800]** in landscape without scrolling, and keep the same look."
- "On my **[device]**, the **[card name]** text wraps onto two lines. Make it fit on one line without changing the rest of the layout."
- "Make all the small text about 20% larger so I can read it from across the room, without anything overlapping."

Send a screenshot along with the prompt if you can: it helps the assistant see the problem.

### Tips for a full-time iPad display
- **Settings → Display & Brightness → Auto-Lock → Never**, and keep the iPad plugged in.
- **Settings → Accessibility → Display & Text Size → Auto-Brightness** on, so it dims in a dark room.
- Optional: **Guided Access** (Settings → Accessibility) keeps the iPad on the weather screen.
- To hide the iPad's own time and battery at the top: **Settings → Accessibility → Per-App Settings → Add App → Home Screen**, then turn on **Smart Invert**, with the iPad in Light mode.

## Indoor sensor

The Davis outdoor unit doesn't measure indoors. For indoor temperature, indoor humidity and the barometer, add one of these. Both use the same Adafruit BME280 sensor, and the receiver also sends the readings to Weather Underground.

### Option A: no soldering (Wi-Fi sensor)

A tiny Wi-Fi board with the sensor plugged into it. Put it anywhere in the house on a USB charger.

| Item | About |
|---|---|
| Adafruit **QT Py ESP32-S2** (product 5325) | $12.50 |
| Adafruit **BME280** temperature/humidity/pressure sensor, **STEMMA QT** (product 2652) | $15 |
| **STEMMA QT cable**, 300 mm (product 5384) | $1.25 |
| **USB-C data cable** and a USB charger | — |

1. Plug one end of the cable into the QT Py (the socket opposite its USB-C port) and the other into either socket on the BME280. The plugs only fit one way.
2. Install the software from the **[install page](https://red1manwolfpack.github.io/backyard-weather-receiver/)** with **Install on my indoor sensor**.
3. Move it to a USB charger, join the **Indoor-Sensor-Setup** Wi-Fi network from your phone, and enter your home Wi-Fi. It finds the receiver by itself.
4. Its light blinks **green** once a minute when a reading arrives. **Red** means it can't reach the receiver; **purple** means the sensor cable isn't connected; **blue** means it's waiting in setup.

Let the sensor hang a few inches from the QT Py and the charger, which are slightly warm, and keep it away from sunny windows, vents and the kitchen.

### Option B: with soldering (sensor wired to the receiver)

Cheaper, with no second board or charger, but the sensor sits next to the receiver. **This option hasn't been tested with real hardware yet.**

| Item | About |
|---|---|
| Adafruit **BME280**, STEMMA QT (product 2652) | $15 |
| **STEMMA QT to female jumper sockets** cable (Adafruit product 4397) | $1 |

1. Solder the header pins that come with the LilyGO onto the board.
2. Connect the cable's plug to the BME280 and its four wires to the LilyGO: **red → 3V3**, **black → GND**, **blue → 21** (SDA), **yellow → 22** (SCL).
3. Restart the receiver. Nothing else to install: the receiver looks for the sensor every time it starts.

If you use both options at once, the wired sensor wins.

## Weather Underground

1. Sign in at wunderground.com and go to **My Devices → Add New Device**. Register a personal weather station; choose Davis Vantage Pro2, or Other.
2. Save the **Station ID** and **Station Key** it gives you. Keep the key private.
3. Enter both on the receiver's Settings page.
4. In the Weather Underground app on your phone, search for your Station ID and add it as a favorite. A new station can take up to an hour to show up in search.

## Your weather on your phone, from anywhere

The tablet display only works on your home Wi-Fi. For your phone, or to share your weather with family, there's a phone version that reads your station from Weather Underground:

**https://red1manwolfpack.github.io/backyard-weather-receiver/phone/**

1. **Get a free Weather Underground API key:** sign in at wunderground.com and go to **wunderground.com/member/api-keys** (or open your profile menu, top right, and choose **API Keys**). Tap **Generate New Key**. The API key is the **long** one, 32 letters and numbers. It's read-only, and it's not the short 8-character Station Key on My Devices that your receiver uploads with.
2. **Open the link above on your phone**, type your station ID (like KNCCITY123) and the API key, and, if you like, a name for the page (like "Smith Family Weather"). Tap **Show my weather**. The name shows when you share the link.
3. **Tap Share → Add to Home Screen** for a weather icon.
4. **To share it,** tap **Share link** at the bottom of the page and send it by text. Whoever opens it sees your station with nothing to type.

Your station ID and key are saved only on your phone, and in the link you share. They're never stored on GitHub. The key can only read weather that's already public; if you ever want to stop a shared link working, delete the key on Weather Underground and make a new one.

**Rain radar (lower 48 states):** swipe left to see the last hour of radar around your station, and swipe right or tap **Back** to return. Zoom with **+** and **−** or by pinching. When it's raining or snowing, a **Radar** button also appears on the Rain card. The radar comes from the National Weather Service. If you don't see it, close the page completely and open it again.

What's different from the tablet: readings update every couple of minutes instead of every few seconds, there's no indoor card, no yearly rain total, and no bedside night view. It works with any Weather Underground station, not just this receiver.

**Outside the US:** choose **Metric** under Units on the setup screen for °C, km/h, mm, hPa and a 24-hour clock. The 7-day forecast and sky description come from Open-Meteo, a free worldwide forecast service, instead of the US National Weather Service. Weather alerts are US only. (The receiver itself is for US 915 MHz stations; the phone page works with any Weather Underground station in the world.)

## Troubleshooting

- **The install page doesn't list the board:** try a different USB cable first, because charge-only cables are the most common cause. Use Chrome or Edge. On Windows, you may need the board's USB driver (search for "WCH CH9102 driver").
- **The board's screen says "Looking for station":** that's normal for up to 3 minutes after it starts. If it lasts longer, check the transmitter ID on the Settings page, and try the board closer to the outdoor unit.
- **The board's screen says "BATT LOW":** the battery in the **outdoor unit** (a 3-volt CR123A) is low.
- **weather.local doesn't open:** type the number shown on the board's screen instead, and check the tablet is on the same Wi-Fi as the board. Some Android phones and older Windows computers can't open `.local` names at all, so the number is the way to go there.
- **The board loses power:** that's fine. Settings, rain totals, today's peak wind and the 24-hour chart are saved, and it finds your station again within about 3 minutes.
- **You changed your Wi-Fi:** after about 3 minutes without Wi-Fi, the board turns the Weather-Setup network back on, so you can enter the new details. The indoor sensor does the same after 2 minutes, with its Indoor-Sensor-Setup network.
- **Wind direction looks wrong:** the anemometer arm must point **true north**, as the Davis manual says. If yours points another way, every wind direction is off by the same amount. Wind speed and direction can also read oddly when wind comes over your roof toward the anemometer.
- **Indoor cards say "Indoor sensor not connected yet":** check the indoor sensor's light. If it blinks red, make sure it's on the same Wi-Fi as the receiver.

## Updating

Open the install page again and click **Install on my board** (or **Install on my indoor sensor**). **Leave Erase unticked** to keep your settings and rain totals.

## For tinkerers

The firmware is a [PlatformIO](https://platformio.org) project: `src/main.cpp` is the receiver and `web/index.html` is the display, compressed into the firmware when you build. To build your own: `pio run -e t3 -t upload`. The indoor sensor is its own project in `indoor-sensor/`: `cd indoor-sensor && pio run -t upload`. `CHANGELOG.md` lists what changed in each version. You can put your own defaults in `private.ini` and `src/secrets.h`; both are kept out of git.

## License and disclaimer

Free and open source under the **GNU General Public License v3** (see `LICENSE`). You can use, share and change it, and anyone who shares a changed version must share their code too.

This is a hobby project. It is **not made, endorsed or supported by Davis Instruments**. "Davis" and "Vantage Pro2" are trademarks of Davis Instruments, used here only to say what this works with.
