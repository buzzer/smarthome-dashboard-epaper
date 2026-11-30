# E-paper home dashboard 7.5″

ESPHome firmware for a Waveshare 7.5″ e-paper display (V2, 800 × 480) on the Waveshare ESP32 driver board.
The display wakes up from deep sleep on a schedule, receives one JSON document from Node-RED via MQTT
(`esphome/display`) and redraws only when something relevant changed, using 4 gray levels.

<img src="docs/layout-a-gray.svg" alt="Layout A: daily overview with 4 gray levels" width="800">

*Layout A, the daily overview: date, today's weather, power and energy, forecast, a hint bar for open
windows and doors, a cross-section of the house with temperature and humidity per room and the
living room shutters, and a column for the cars to the right of the house: car symbol, odometer
(rounded to 100 km), range, parking place with the time since the car stands there, and the odometer of
a second car. An inspection due soon is shown in the hint line. Design mockup with example values.*

<img src="docs/layout-b-away.svg" alt="Layout B: checklist while away, 4 gray levels" width="800">

*Layout B, shown while away or on holiday: a checklist (open contacts, alarm, garage doors, car,
humidity) and a summary of house, car and devices. Problems stay black, everything that is fine
recedes into gray. Design mockup with example values.*

While a 3D print is running, the washing machine is on or a scene is active, a context tile replaces power and energy in the
middle column, so the forecast stays visible. Battery devices that need attention replace the forecast:

<img src="docs/tile-print.svg" alt="Tile: 3D print" width="244"> <img src="docs/tile-wash.svg" alt="Tile: washing machine" width="244"> <img src="docs/tile-wash-done.svg" alt="Tile: washing machine finished" width="244"> <img src="docs/tile-scene.svg" alt="Tile: active scene" width="244"> <img src="docs/tile-maintenance.svg" alt="Tile: maintenance" width="244">

The washing machine tile (an LG washer-dryer via the [ThinQ bridge](https://github.com/buzzer/lg-washer-bridge)) shows a donut with the
progress, the time left, the expected end and the phase (Waschen, Spülen, Schleudern). When the program has ended it shows
"Fertig" with the end time for 30 minutes. In the daily overview it sits in the middle column:

<img src="docs/layout-a-wash.svg" alt="Layout A with the washing machine tile, 4 gray levels" width="800">

*Layout A while the washing machine runs (design mockup with example values; the tile itself was checked on the display with a real
wash cycle).*

- `HomeDashboard1.yaml`: main file with the settings (substitutions)
- `packages/`: board, display driver, network/MQTT, fonts, battery, wake and sleep cycle
- `display/`: data model, JSON parser, rendering (layout A daily overview, layout B away), change detection
- `components/epaper_gray/`: driver extension for 4 gray levels (GPL-3.0, see `NOTICE.md` there)
- `test/`: PC tests for rendering and change detection, using a mock of the ESPHome display API

## Display variants

`HomeDashboard1.yaml` selects the display package:

- `packages/display_gray.yaml` (default): 4 gray levels. Values in black, labels, units and lines in
  gray. Uses `components/epaper_gray/` (GPL-3.0). Setting the substitution `grayscale: "false"`
  draws black and white with the same driver.
- `packages/display_bw.yaml`: black and white with ESPHome's standard `waveshare_epaper` driver.
  Gray elements are drawn in black; no GPL-licensed file from this project is used.

<img src="docs/layout-a-bw.svg" alt="Layout A in black and white" width="400">

## Low-power modification

On the Waveshare driver board (Rev 3) the display supply (Q31, Q32, regulator RT9193) is switched on
permanently through R19. The board already has a footprint to let the ESP32 switch it instead, which
lowered the deep-sleep current from 511 µA to 216 µA (measured at 3.25 V on the 3.3 V pin, PWR LED
already disabled):

1. Remove R19 (10 kΩ, on the back next to Q31/Q32).
2. Solder it onto the empty pads of R35 directly below. R35 is the base resistor between IO4 and Q32;
   do not bridge it with solder, the GPIO would then drive the transistor base without current limit.

The firmware drives IO4 (`epd_power` in `packages/board_waveshare.yaml`): on at boot before the display
is set up, off right before deep sleep. On an unmodified board IO4 is not connected, so the same
firmware runs on both. Flash it before doing the modification, otherwise the display gets no power.
Removing the PWR LED (or cutting its trace) saves another 0.5–1 mA.

Estimated battery life with the 10-minute wake interval and the night pause (awake idle with WiFi
25 mA measured, refresh 5 s at about 33 mA on roughly every second wake-up, 90 % usable capacity):

| | before (511 µA) | after (216 µA) |
|---|---|---|
| Consumption per day | ~18 mAh | ~11 mAh |
| LiFePO4 700 mAh | ~5 weeks | ~8 weeks |
| LiFePO4 1800 mAh | ~3 months | ~5 months |
| LiFePO4 2000 mAh | ~3.5 months | ~5.5 months |

Measured in practice: the 2000 mAh cell lasted **about 2 months** (October and November 2026, until the
failure on 2026-11-29 described under "Where the cell gives up"). It was charged to more than 80 % at
the start of October, and the low-power modification was already done. That is roughly 24–32 mAh per
day, more than twice the ~11 mAh estimated for the modified board, so plan with about 2 months per
charge for now. Where the extra consumption comes from is still open.

## Battery monitoring

`packages/battery.yaml` measures the supply voltage on GPIO33, which is wired directly to the 3.3 V pin
fed by a LiFePO4 cell. The measurement runs once per wake-up before WiFi starts:

- The voltage is published retained on `esphome/<name>/battery`; in maintenance mode it is measured again
  before every redraw.
- Below 3.05 V the display shows "Akku schwach" in the hint bar (off again above 3.10 V).
- Below 2.90 V it draws "Akku leer – bitte laden" once and then sleeps for 6 hours without WiFi, to
  protect the cell from deep discharge; it checks again after each period.

GPIO33 needs a 1:2 voltage divider (for example 2 × 470 kΩ plus 100 nF to GND at the pin): wired
directly to the supply it runs from, the ADC saturates at ~3.13 and reads ~0.4 V too high below ~2.9 V.
Until the divider is fitted, `HomeDashboard1.yaml` overrides the thresholds with values measured on this
board (3.12 ≈ 2.86 V, 3.07 ≈ 2.75 V). Readings below 2.5 V (pin not connected, powered via USB) are
ignored. Remove the package if GPIO33 is not wired.

### Where the cell gives up

Observed on 2026-11-29 (2000 mAh cell, firmware since 2026-11-09, no divider fitted): the display
normally connects to the broker about 100 times a day (6 per hour from 6 to 23 o'clock). From noon on
it reached MQTT only 3 times an hour, then once at 15:48, and the next day only sporadically; between
these there was not even a connection attempt in the Mosquitto log, so the wake-ups failed before MQTT,
most likely in a brownout during the WiFi current peaks. The image simply stayed as it was. The cell
measured **3.13 V at rest** with a multimeter afterwards, nearly empty for LiFePO4 (full ≈ 3.35 V at
rest, flat plateau 3.2–3.3 V).

| | ADC reading (`esphome/<name>/battery`) | cell at rest (multimeter) |
|---|---|---|
| connections failing (2026-11-29) | 3.129 | 3.133 V |
| full (2026-11-30, charged to 3.6 V / 75 mA) | 3.129 | 3.368 V |

The ADC reads 3.129 for a full and a nearly empty cell alike: without the divider it is saturated over
the whole usable range of a LiFePO4 cell. So the interim thresholds in `HomeDashboard1.yaml` (on this
measured, shifted scale) cannot warn before the device fails, and no threshold on that scale can. The
sign of the cell running down is failed wake-ups instead: in the Mosquitto log
(`grep 'New client connected from <display IP>' mosquitto.log`) the 6 connections per hour first dropped
to 2 on 2026-11-28 between 8 and 10 o'clock, about 1.5 days before the image stopped updating.

### Warning from failed wake-ups

The firmware counts these failures itself (`display/wake_health.h`, state in RTC memory):

- A wake-up counts as failed when WiFi has not connected by the time the device goes back to sleep. A
  wake-up with WiFi but without the broker does not count; that is not the battery.
- 2 failures among the last 12 wake-ups, or a single brownout reset, show "Akku schwach" in the hint bar,
  the same hint as the voltage thresholds.
- Inserting the charged battery (power-on reset) clears the warning. So do 300 successful wake-ups in a
  row (about 3 days at home), for a warning caused by a WiFi or router outage. Deep sleep and OTA updates
  keep it.
- Each successful wake-up publishes the counters retained on `esphome/<name>/wake_health`, e.g.
  `{"recent_fails":2,"window":12,"wifi_fails":5,"brownouts":0,"ok_streak":0,"warn":true,"reset":"deepsleep"}`;
  `reset` is the reason of the last boot (`poweron` after inserting the battery, `brownout`, `deepsleep`,
  `other`). The log line "Wake-ups: …" shows the same.

The warning only appears when a wake-up still gets through, so it helps while the cell is getting weak
(as on 2026-11-28), not once it has failed completely. The thresholds are a first guess; check them with
`wake_health` the next time the cell runs down. Node-RED watches the display from the outside as well
(missing messages, charge reminder), see `docs/node-red-battery-plan.md`.

### Charging the cell with a bench power supply

LiFePO4 is charged constant current / constant voltage:

1. Disconnect the cell from the board.
2. Set the voltage to 3.60 V (never above 3.65 V) and the current limit to 0.5 C at most; check the
   polarity before connecting. The 2000 mAh cell here is charged with 0.7 A: at 1 A the bench supply
   gave off a high-pitched chirp.
3. Charge until the current has dropped to about C/20 (100 mA for 2000 mAh), then disconnect. Do not
   leave the cell on the supply afterwards, and do not charge below 0 °C.

The cell then rests at about 3.35 V.

## Language

Code, comments and logs are in English. The texts shown on the display are German on purpose
(weekdays, labels such as "Heute", "Vorhersage", "Stand"); they live in `display/render.h`.
Room abbreviations (`DB`, `KZ`, `WZ`, …) follow the German room names and are explained in
`display/model.h`.

## Setup

1. Create `secrets.yaml` with `wifi_ssid`, `wifi_password` and `home_dashboard_ota_password`.
2. Fonts: `Fonts/Verdana.ttf` and `Fonts/VerdanaBold.ttf` are not included (Microsoft, redistribution
   not permitted). Copy them from your own Windows or macOS installation into `Fonts/`.
   `Fonts/materialdesignicons.ttf` is from Pictogrammers (Material Design Icons).
3. `esphome run HomeDashboard1.yaml`

The running firmware build (ESPHome version and build time) is published retained on
`esphome/<name>/firmware` after every cold boot (power-on, reset, update), not after deep sleep. Check it after an OTA update: if a new image hangs during boot, the task
watchdog resets the board and the bootloader silently falls back to the previous image.

After the first flash the device runs in deep sleep. For OTA updates, enable maintenance mode in
Node-RED (retained `esphome/maintenance` = `on`); the device then stays awake on its next wake-up.

## Data interface

The display reads a single JSON document from the MQTT topic `esphome/display`. Publish it with
`retain`, so the display finds it immediately after waking up, and republish whenever a value changes.
Any source can produce it (Node-RED, Home Assistant, a script); the parser is `display/parse.h`.

Every field except `v` is optional. A missing field or `null` means "unknown": values show as `–`,
optional parts (car, print tile, scene tile) are hidden. Unknown fields are ignored.

```json
{
  "v": 1,
  "power": 180,
  "energy": { "today": 1.7, "yesterday": 4.1 },
  "out": { "t": 14, "hi": 23, "lo": 14, "h": 72, "bft": 3, "gbft": 5, "pop": 60, "detail": "Klarer Himmel", "icon": 800 },
  "fc": [
    { "n": "Do", "i": 804, "hi": 21, "lo": 15, "gbft": 4, "pop": 20 },
    { "n": "Fr", "i": 500, "hi": 18, "lo": 11, "gbft": 7, "pop": 70 },
    { "n": "Sa", "i": 802, "hi": 17, "lo": 10, "gbft": 3, "pop": 0 }
  ],
  "rooms": { "db": [21, 64], "kz": [21, 68], "sz": [21, 64], "wz": [20, 63], "wk": [20, 68], "ga": [21, 62], "we": null },
  "contacts": { "open": 2, "names": ["SZ-Fen", "KZ-Fen"] },
  "attention": "",
  "mode": { "away": false, "holiday": false, "since": "" },
  "alarm": null,
  "scene": null,
  "devices": { "batt": [], "dead": [] },
  "cars": null,
  "roller": { "fenster": 100, "tuer": 40 },
  "print": null,
  "wash": null
}
```

| Field | Type and unit | Meaning |
|---|---|---|
| `v` | integer | Format version, must be `1`; other versions are ignored |
| `power` | W | Current power consumption; shown in kW from 1000 W |
| `energy.today`, `energy.yesterday` | kWh | Energy used today and yesterday |
| `out.t` | °C | Outdoor temperature; whole degrees keep the large number narrow |
| `out.hi`, `out.lo` | °C, integer | Today's high and low |
| `out.h` | % | Outdoor humidity |
| `out.bft` | Beaufort 0–12 | Mean wind, shown as "Wind N" |
| `out.gbft` | Beaufort 0–12 | Gusts; from 7 the dry-weather icon turns windy (off again below 6) |
| `out.pop` | % 0–100 or null | Probability of precipitation for the rest of today (OpenWeatherMap `pop`, rounded to 10); shown from 30 % |
| `out.sun` | `["hh:mm", "hh:mm"]` or null | Sunrise and sunset today (OpenWeatherMap, local time), shown right-aligned in the "HEUTE" header |
| `out.night` | `true` / `false` | After sunset (OpenWeatherMap icon ends in `n`): moon instead of sun for clear and partly cloudy sky; the icon then shows the current weather instead of the midday forecast. Sunset alone does not cause a redraw; the moon appears with the next one |
| `out.detail` | text | Weather description line |
| `out.icon` | OpenWeatherMap condition ID | Today's weather icon |
| `fc[]` | array, first 3 shown | Forecast days: `n` weekday label, `i` condition ID, `hi`/`lo` °C, `gbft` strongest gust of the day, `pop` highest probability of precipitation between 6 and 21 h in % (shown from 30 %) |
| `rooms.<key>` | `[°C, %]` or `null` | Temperature and humidity per room; keys `db kz sz wz wk ga we` (see `display/model.h`) |
| `vent` | list of room keys | Rooms to ventilate by hand, most urgent first (`kz sz wz wk ga we`). Without open contacts the hint bar shows "Lüften" with the rooms and their humidity; next to open contacts it shows "Lüften: KZ · WK" on the right. The humidity of these rooms is drawn white on black in the house. Node-RED decides (see below) |
| `shut` | list of room keys | Rooms with an open window or door where ventilating no longer helps. No longer drawn (the cells next to the car column have no room for the symbol) and ignored by change detection; still accepted |
| `contacts.open` | integer | Number of open windows and doors; 0 shows "all closed" |
| `contacts.names` | list of text | Short names of the open contacts, shown in the hint bar; `GA-Tor` and `WE-Tor` are the two garage doors in layout B |
| `attention` | text | Extra text for the hint bar, shown on the right |
| `mode.away`, `mode.holiday` | boolean | Either one switches to layout B |
| `mode.since` | text | Start of the absence, e.g. `"Mo 09:45"` |
| `alarm` | `{ "text", "at" }` or `null` | Alarm source and time, shown as a problem in layout B |
| `scene` | `{ "name", "since" }` or `null` | Active scene tile in place of power and energy; `Sauna` and `Kamin` also show the related room |
| `devices.batt`, `devices.dead` | list of text | Devices with an empty battery or without messages; any entry shows the maintenance tile |
| `cars` | list of one or two objects, or `null` | The cars. Car data never causes a redraw, it shows up with the next redraw caused by house data. `cars[0]`, the car with telematics: `name`, `online` (connection), `range` km, `open` (list of open doors, lids and hood; `[]` = all closed, `null` = unknown), `place` (parking place as text, broken after the first comma), `place_at` (`"dd.mm. hh:mm"`, standing there since), `at` (time of the last update, layout B), `odo` (odometer, rounded to 100 km by the sender), `odo_min` (lower bound, shown as "≥" instead of "≈"), `service` (text, only when an inspection is due soon, e.g. `"1.000 km · 25 Tage"`). `cars[1]`, an optional second car known only from outside: `name`, `odo`, `service`. The hint line shows `service` of both cars as "Inspektion Karl 1.000 km · Honda 25 Tage" (names only with two cars): inside the hint bar if the bar is drawn anyway, otherwise as plain text on the right. A message with the older single object `car` is still read as `cars[0]` |
| `roller.fenster`, `roller.tuer` | % open | Living room shutters (window and door); 100 = open, 0 = closed |
| `print` | object or `null` | Running 3D print: `p` progress %, `left` seconds, `tool` and `bed` °C; replaces power and energy. Node-RED sends it only while OctoPrint reports printing, progress is below 100 % and the nozzle has a target temperature |
| `wash` | object or `null` | Washing machine (LG ThinQ bridge, topic `washer/state/<deviceId>`): `p` progress %, `left` seconds, `end` expected end `"hh:mm"`, `ph` phase text; `done: true` once the cycle has ended, then `end` is the time it ended. Donut tile with time left and end time; replaces power and energy. Node-RED builds it from `runState.currentState` and `timer`: while a program runs `p = 1 − remain ÷ total`, `left = remain` in seconds, `end` = now + `left` (kept stable against the minute rounding) and `ph` the German name of the state (`RUNNING` → Waschen, `RINSING` → Spülen, `SPINNING` → Schleudern, …; without `ph` the display derives the phase from `left`). When the program ends, `done` stays for 30 minutes, then `wash` is `null` again; so is it for `POWER_OFF` without a program and when no message arrived for 15 minutes. A real cycle of the WTHT3 reported `RUNNING` → `RINSING` → `SPINNING` → `POWER_OFF` (no `END`). During the dry cycle of a washer-dryer the machine reports `DETECTING` with no timer: Node-RED then estimates 90 minutes and adds `est: true` (`ph` Trocknen, a pause stops the estimate, `p` at most 99 % until the cycle ends); the tile shows *NOCH ETWA* and *Ende ~hh:mm*, and *Gleich fertig* once the estimate has run out (`left` 0) |

Ventilation advice (`vent`) is calculated in Node-RED, not on the display: a room is listed when its
relative humidity reaches 70 % (laundry room 75 %), the outside air is drier in absolute terms
(at least 1.5 g/m³ less water per m³), none of the room's contacts is open, and nobody is away. It
turns off 4 percentage points below the threshold, 15 minutes after a window was closed it is
evaluated again, and from 22 to 6 o'clock there is no advice. The air pressure is not used. In the
house the humidity of rooms in `vent` is shown inverted (white on black).

Print, washer and scene tiles replace power and energy (priority: print, washer, scene; the scene moves to
the right column when print or washer is in the middle, and with print and washer together the washer takes the right column); the maintenance tile replaces the forecast. Change detection compares everything
visible; power, today's energy and humidities use tolerances (see `display/change.h`), so small
fluctuations do not cause a refresh. The car data (`cars`) is deliberately not compared: it never causes a
redraw. The scenarios in `test/scenarios/` are further examples.

## Tests

From `test/`, with ArduinoJson from the ESPHome build directory:

```
AJ=../.esphome/build/home-dashboard-1/managed_components/bblanchon__arduinojson/src
g++ -std=gnu++20 -I mock -I $AJ -o build/test_change test_change.cpp && ./build/test_change
g++ -std=gnu++20 -I mock -I $AJ -o build/test_wind test_wind.cpp && ./build/test_wind
g++ -std=gnu++20 -I mock -I $AJ -o build/test_battery test_battery.cpp && ./build/test_battery
g++ -std=gnu++20 -I mock -o build/test_wake_health test_wake_health.cpp && ./build/test_wake_health
g++ -std=gnu++20 -I mock -I $AJ -o build/dump_scenario dump_scenario.cpp && python3 check_glyphs.py scenarios/*.json
python3 build_compare.py <git-rev> scenarios
g++ -std=gnu++20 -I mock -I $AJ -o build/compare build/compare.cpp && ./build/compare scenarios/*.json
```

`check_glyphs.py` renders every scenario and fails if a printed character is missing from the glyph list of its font in
`packages/fonts.yaml` (it would show as an empty rectangle on the display). `build_compare.py` compares the drawing calls of an older YAML-lambda revision with the current C++
code for every scenario.

## License

- Own code and documentation: MIT, see `LICENSE`.
- `components/epaper_gray/`: GPL-3.0, because its grayscale waveforms come from GxEPD2
  (see `components/epaper_gray/NOTICE.md`). Only needed for the 4-gray-level variant; with
  `packages/display_bw.yaml` all project files in use are MIT.
- `Fonts/materialdesignicons.ttf`: Apache-2.0 (Pictogrammers Free License,
  https://github.com/Templarian/MaterialDesign-Webfont).
- Firmware built with ESPHome includes ESPHome's C++ runtime, which is GPL-3.0. This applies to any
  ESPHome firmware and only matters when distributing built firmware images.
