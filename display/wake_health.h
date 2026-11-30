#pragma once
// Battery warning from failed wake-ups. Without a voltage divider on GPIO33 the ADC reads the same value
// for a full and a nearly empty cell (README "Where the cell gives up"), but a weak cell shows up as
// wake-ups that no longer get WiFi (or end in a brownout reset). They are counted here; the state lives
// in RTC memory (display/rtc_state.h) and is reset when the battery is inserted (power-on reset).
#include <cstdint>
#include <cstdio>
#include <string>

namespace dash {

// Number of recent wake-ups looked at, failures among them that raise the warning, and successful
// wake-ups in a row that clear it again (about 3 days at home; after e.g. a router outage).
constexpr int WAKE_WINDOW = 12;
constexpr int WAKE_WARN_FAILS = 2;
constexpr int WAKE_CLEAR_OK = 300;
constexpr uint32_t WAKE_HEALTH_MAGIC = 0x57414B31;  // marks valid contents ("WAK1")

struct WakeHealth {
  uint32_t magic;
  uint16_t hist;        // one bit per wake-up, bit 0 = latest, 1 = WiFi not connected
  uint16_t ok_streak;   // successful wake-ups in a row
  uint16_t wifi_fails;  // wake-ups without WiFi since the battery was inserted
  uint16_t brownouts;   // brownout resets since the battery was inserted
  bool warn;            // show "Akku schwach"
};

enum class Boot { DEEP_SLEEP, POWER_ON, BROWNOUT, OTHER };

// Reset reason of this boot as text, for the status message.
inline const char *health_reset = "";

// At every boot. Power-on (battery inserted) starts from scratch, and so do contents without the magic
// (RTC memory is undefined after power-on and may not survive a brownout). A brownout reset alone is
// reason enough to warn: a healthy cell does not drop that far.
inline void health_boot(WakeHealth &h, Boot b) {
  if (h.magic != WAKE_HEALTH_MAGIC || b == Boot::POWER_ON) h = WakeHealth{WAKE_HEALTH_MAGIC, 0, 0, 0, 0, false};
  if (b == Boot::BROWNOUT) {
    if (h.brownouts < UINT16_MAX) h.brownouts++;
    h.ok_streak = 0;
    h.warn = true;
  }
}

// Failures among the last WAKE_WINDOW wake-ups.
inline int health_recent_fails(const WakeHealth &h) {
  return __builtin_popcount(h.hist & ((1u << WAKE_WINDOW) - 1));
}

// At the end of every wake-up, before deep sleep: did WiFi connect?
inline void health_record(WakeHealth &h, bool wifi_ok) {
  h.hist = (uint16_t) ((h.hist << 1) | (wifi_ok ? 0 : 1));
  if (wifi_ok) {
    if (h.ok_streak < UINT16_MAX) h.ok_streak++;
  } else {
    h.ok_streak = 0;
    if (h.wifi_fails < UINT16_MAX) h.wifi_fails++;
  }
  if (health_recent_fails(h) >= WAKE_WARN_FAILS) h.warn = true;
  if (h.ok_streak >= WAKE_CLEAR_OK) h.warn = false;
}

// Retained status for esphome/<name>/wake_health.
inline std::string health_json(const WakeHealth &h, const char *reset) {
  char b[160];
  snprintf(b, sizeof(b),
           "{\"recent_fails\":%d,\"window\":%d,\"wifi_fails\":%u,\"brownouts\":%u,\"ok_streak\":%u,"
           "\"warn\":%s,\"reset\":\"%s\"}",
           health_recent_fails(h), WAKE_WINDOW, (unsigned) h.wifi_fails, (unsigned) h.brownouts,
           (unsigned) h.ok_streak, h.warn ? "true" : "false", reset);
  return b;
}

}  // namespace dash
