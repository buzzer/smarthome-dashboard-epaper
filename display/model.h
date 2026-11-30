#pragma once
// Data model of the home display: everything the display shows, in one struct.
// Filled from esphome/display (Node-RED "Display-Modell", v1), read by render() and changes().
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace dash {

constexpr int NA_T = -128;    // temperature missing
constexpr int NA_H = 255;     // humidity or count missing
constexpr int NA_P = -32768;  // power missing

struct Room {
  const char *name;  // in the house cross-section
  const char *abbr;  // in layout B and tiles
  int t = NA_T;
  int h = NA_H;
};
// Rooms, abbreviated by their German names (also used as JSON keys and on the display):
// DB = attic (Dachboden), KZ = children's room (Kinderzimmer), SZ = bedroom (Schlafzimmer),
// WZ = living room (Wohnzimmer), WK = laundry room (Waschküche), GA = garage (Garage),
// WE = workshop (Werkstatt)
enum RoomIdx { DB, KZ, SZ, WZ, WK, GA, WE, ROOM_COUNT };
static const char *const ROOM_KEYS[ROOM_COUNT] = {"db", "kz", "sz", "wz", "wk", "ga", "we"};

// Short room name as in the JSON keys and the hint bar, e.g. "KZ"
inline std::string room_short(int r) {
  std::string k = ROOM_KEYS[r];
  for (auto &c : k) c = (char) toupper((unsigned char) c);
  return k;
}

// Probability of precipitation: shown from this value on (%)
constexpr int POP_SHOW_MIN = 30;
inline int pop_shown(int pop) { return pop >= POP_SHOW_MIN ? pop : -1; }

struct Day {
  std::string n;  // weekday, e.g. "Mi"
  int i = 0;      // OWM weather ID
  int hi = 0;
  int lo = 0;
  int gbft = -1;       // strongest gust of the day in Beaufort, -1 unknown
  int pop = -1;        // probability of precipitation in %, -1 unknown
  bool windy = false;  // set by apply_wind()
};

struct Model {
  bool valid = false;  // received in this wake cycle

  int power = NA_P;  // W
  float en_today = NAN, en_yesterday = NAN;  // kWh

  bool has_out = false;
  float t_out = NAN;  // °C
  int t_hi = NA_T, t_lo = NA_T;
  int h_out = NA_H;
  int bft = -1;   // Beaufort, -1 unknown
  int gbft = -1;  // gusts in Beaufort, -1 unknown
  int pop = -1;   // probability of precipitation for the rest of today in %, -1 unknown
  bool windy = false;  // set by apply_wind()
  bool night = false;  // after sunset: moon instead of sun
  std::string sunrise, sunset;  // "hh:mm", empty = unknown
  int icon = -1;  // OWM weather ID for "Heute" (today), -1 none
  std::string detail;
  std::vector<Day> fc;  // the next days (at most 3 are shown)

  Room rooms[ROOM_COUNT] = {
      {"Dachboden", "Dachb."}, {"Kinderz.", "Kinderz."}, {"Schlafz.", "Schlafz."}, {"Wohnzimmer", "Wohnz."},
      {"Waschk.", "Waschk."},  {"Garage", "Garage"},     {"Werkst.", "Werkst."},
  };

  std::vector<int> vent;               // rooms to ventilate by hand (RoomIdx), most urgent first
  std::vector<int> shut;               // rooms with an open window or door that can be closed again (RoomIdx)
  int ct_open = NA_H;                  // number of open contacts
  std::vector<std::string> ct_names;   // short names, e.g. "SZ-Fen"
  std::string attention;               // short text for the hint bar

  bool away = false, holiday = false;
  std::string since, alarm, alarm_at, scene, scene_since;
  std::vector<std::string> batt, dead;

  // Car data never causes a redraw (display/change.h): it only shows up with the next redraw caused by house data.
  bool car_valid = false;
  int car_online = -1, car_range = -1;  // -1 unknown
  bool car_open_known = false;          // false: open doors unknown
  std::vector<std::string> car_open;    // open doors, lids, hood
  std::string car_place, car_at;        // parking place, last update
  std::string car_name, car_place_at;   // short name; "dd.mm. hh:mm" the car has been standing there since
  int car_odo = -1;                     // odometer rounded to 100 km, -1 unknown
  bool car_odo_min = false;             // lower bound (trips before the recording are missing)
  std::string car_service;              // inspection due soon, e.g. "1.000 km · 25 Tage", empty = not due
  bool car2_valid = false;              // a second car (known from Spritmonitor only)
  std::string car2_name, car2_service;
  int car2_odo = -1;

  int roll_fe = -1, roll_tu = -1;  // living room shutters, % open

  float vbat = NAN;         // battery voltage (packages/battery.yaml), NAN without measurement
  bool batt_low = false;    // hint "Akku schwach" from the voltage
  bool wake_warn = false;   // hint "Akku schwach" from failed wake-ups (display/wake_health.h)
  bool batt_hint() const { return batt_low || wake_warn; }
  bool batt_empty = false;  // draw "Akku leer" and sleep without WiFi

  bool pr_active = false;
  int pr_progress = 0, pr_left = -1;
  float pr_tool = NAN, pr_bed = NAN;

  // Washing machine (LG ThinQ via MQTT, prepared by Node-RED)
  bool wa_active = false;  // a cycle is running or has just finished
  bool wa_done = false;    // cycle finished: wa_end is the time it ended
  int wa_progress = 0;     // %
  int wa_left = -1;        // seconds, -1 unknown
  std::string wa_phase;    // "Waschen", "Spülen", ... from the ThinQ state; empty = derive from the time left
  std::string wa_end;      // "hh:mm": expected end while running, end time when done
  bool wa_est = false;     // wa_left and wa_end are estimated (dry cycle, the washer reports no timer then)
};

// Called before every redraw in maintenance mode, if set (packages/battery.yaml measures the battery there)
inline void (*before_maintenance_draw)() = nullptr;

// The firmware's single model (RAM; refilled from MQTT after every deep sleep)
static Model M;

}  // namespace dash
