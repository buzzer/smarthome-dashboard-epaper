# Plan: battery watchdog for the e-paper display in Node-RED

Instructions for Claude (Sonnet) working in this repository. The display warns about a weak battery
itself ("Akku schwach" from failed wake-ups, see README "Warning from failed wake-ups"). Node-RED adds two
checks from the outside that the display cannot do: it notices when the display stops sending entirely,
and it reminds to charge after about 7 weeks (measured battery life: about 2 months, see README).

Talk to the user in German; write flow names, node names, comments and code in English. Notification texts
sent to the user's phone are German.

## Environment

- Node-RED and Mosquitto run on the Odroid `192.168.66.99`, reachable via `ssh 192.168.66.99`
  (key login works, use `-o BatchMode=yes`). The machine running this chat must be in the home network;
  if the host is unreachable, the user is probably in the guest WiFi: ask them to switch, do not work around it.
- Node-RED runs as user `node-red` (there is no `nodered.service`; how it is started is unknown); its user directory is
  `/home/node-red/.node-red/` with `flows_odroid.json` and `settings.js`. A `projects/` directory exists:
  check in `settings.js` whether projects are enabled, the active flow file may then live there.
- Node-RED editor and admin API: `http://192.168.66.99:1880`. Port 1880 is not reachable from WSL directly;
  use `ssh 192.168.66.99 'curl -s http://localhost:1880/…'`.
- MQTT: `mosquitto_sub`/`mosquitto_pub` on the Odroid (`-h localhost`); port 1883 is not reachable from WSL.
- Never edit the flow file on disk while Node-RED runs, never restart Node-RED or Mosquitto, never publish
  to `esphome/display` or `esphome/maintenance`. Ask before every deploy.

## MQTT topics of the display (`home-dashboard-1`)

| Topic | Retained | Sent |
|---|---|---|
| `esphome/home-dashboard-1/battery` | yes | every successful wake-up (ADC value, saturated at ~3.129 without divider, useless as a level) |
| `esphome/home-dashboard-1/wake_health` | yes | every successful wake-up, JSON: `recent_fails`, `window`, `wifi_fails`, `brownouts`, `ok_streak`, `warn`, `reset` (`poweron` = battery inserted, `brownout`, `deepsleep`, `other`) |
| `esphome/home-dashboard-1/firmware` | yes | after every cold boot (also OTA), not usable as a charge date |
| `esphome/maintenance` | yes | `on`/`off` from Node-RED; while `on` the display stays awake |

Wake schedule: every 10 minutes at home, every 30 minutes while away or on holiday (`mode.away` /
`mode.holiday` in the display model Node-RED builds itself), night pause from 23:00 to 06:00
(no pause while a 3D print runs). `wake_health` only exists with firmware from branch
`feature/wake-health` on; until that is flashed, use `battery` alone.

## Steps

1. **Look around, change nothing.** Read the active flows (`GET /flows` via the admin API, or the flow
   file read-only) and find:
   - the flow that builds the display model ("Display-Modell", publishes `esphome/display`);
   - how Node-RED notifies the user today (search for Telegram, Pushover, ntfy, e-mail, Home Assistant
     notify, …). Use that same channel. If there is none or several, ask the user.
   - whether `settings.js` configures a persistent context store (`contextStorage` with `localfilesystem`).
     The charge date must survive a Node-RED restart; if there is no persistent store, ask the user before
     changing `settings.js` (that needs a restart), or keep the date in a retained MQTT topic instead, e.g.
     `home/display/battery_charged` (preferred: no restart needed).
   Report the findings to the user and agree on the channel before building anything.

2. **Back up.** Save the current flows (`GET /flows`) to a dated file on the Odroid, e.g.
   `/home/node-red/flows-backup-YYYY-MM-DD.json` (ask if the directory is not writable), and tell the user
   where it is.

3. **Build one new flow tab "Display battery"**, nothing in existing tabs:
   - *Heartbeat*: `mqtt in` on `esphome/home-dashboard-1/battery` (and `wake_health` once available),
     stores the arrival time in flow context. Ignore the retained message delivered at deploy time for
     the timestamp (or set the timestamp to "now" at start), so a deploy does not raise a false alarm.
   - *Watchdog*: an `inject` every 5 minutes into a `function` node that alerts when nothing arrived for
     more than 45 minutes (75 minutes while away or on holiday: take the mode from where the display model
     gets it) — but only between 06:45 and 23:00, and not while `esphome/maintenance` is `on`. One message
     when it goes missing, one when it is back ("Display meldet sich wieder"); no repeats in between except
     one reminder per day at 18:00.
   - *Warning from the display*: on `wake_health`, notify once when `warn` changes from false to true and
     when `brownouts` increases, with the counters in the text.
   - *Charge reminder*: when `wake_health` arrives with `reset: "poweron"`, store the date as "charged on"
     (only on the change, the retained message repeats). Daily at 18:00: if more than 49 days have passed,
     notify "Display-Akku laden (geladen am …)". Until the first `poweron` after flashing, take
     2026-11-30 as the charge date (cell charged that day).
   - Texts (German, short), e.g. "Display meldet sich seit 45 min nicht (letzte Meldung 14:32)",
     "Display: Akku schwach (3 von 12 Aufwachvorgängen ohne WLAN)", "Display-Akku laden, geladen am 30.11.".

4. **Test before going live**, without touching the real topics: point the `mqtt in` nodes temporarily at
   test topics (e.g. `test/home-dashboard-1/...`), publish test messages with `mosquitto_pub`, and shorten
   the timeouts; or test the function code with a `node` script on the Odroid. Show the user the
   notifications that would be sent, then switch to the real topics.

5. **Deploy** after the user agreed, with `POST /flows` and header `Node-RED-Deployment-Type: flows`
   containing the full flow set (existing flows unchanged plus the new tab), or let the user import the
   new tab in the editor (Menu → Import). Check afterwards with `GET /flows` that only the new tab was added.

6. **Document**: export the new tab as JSON to `docs/node-red-display-battery.json` in this repository
   (no credentials, no tokens: remove credential fields and check the file), and describe the checks in
   the README under "Warning from failed wake-ups" in a few lines. Commit on a branch and open a pull
   request; follow the commit rules in the user's CLAUDE.md.

## Done when

- A notification arrives when the display has not sent anything for 45 minutes during the day (tested
  with test topics), and none at night or in maintenance mode.
- `warn: true` in `wake_health` leads to one notification.
- The charge reminder fires 49 days after the last `poweron` and the date survives a Node-RED restart
  (or lives in a retained topic).
- The existing flows are unchanged, a backup exists, the new tab is in the repository.
