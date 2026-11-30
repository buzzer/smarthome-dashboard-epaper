// Test of the battery warning from failed wake-ups (display/wake_health.h)
#include <cstring>
#include <iostream>
#include "../display/wake_health.h"

int main() {
  int fails = 0;
  auto check = [&](const char *what, bool got, bool expect) {
    const bool ok = got == expect;
    if (!ok) fails++;
    std::cout << (ok ? "OK    " : "FAIL  ") << " " << what << std::endl;
  };
  using dash::Boot;
  dash::WakeHealth h;
  std::memset(&h, 0xA5, sizeof(h));  // RTC memory after power-on: undefined
  dash::health_boot(h, Boot::POWER_ON);
  check("power-on: clean state", h.magic == dash::WAKE_HEALTH_MAGIC && !h.warn && h.hist == 0, true);

  for (int i = 0; i < 20; i++) dash::health_record(h, true);
  check("20 good wake-ups: no warning", h.warn, false);
  dash::health_record(h, false);
  check("one wake-up without WiFi: no warning yet", h.warn, false);
  for (int i = 0; i < dash::WAKE_WINDOW; i++) dash::health_record(h, true);
  dash::health_record(h, false);
  check("second failure outside the window: no warning", h.warn, false);
  for (int i = 0; i < 5; i++) dash::health_record(h, true);
  dash::health_record(h, false);
  check("second failure within the window: warning", h.warn, true);
  check("failures counted", h.wifi_fails == 3 && dash::health_recent_fails(h) == 2, true);

  dash::health_boot(h, Boot::DEEP_SLEEP);
  check("deep sleep keeps the warning", h.warn, true);
  dash::health_boot(h, Boot::OTHER);
  check("other reset (OTA) keeps the warning", h.warn, true);
  for (int i = 0; i < dash::WAKE_CLEAR_OK - 1; i++) dash::health_record(h, true);
  check("almost enough good wake-ups: still warning", h.warn, true);
  dash::health_record(h, true);
  check("enough good wake-ups in a row: warning cleared", h.warn, false);

  dash::health_boot(h, Boot::BROWNOUT);
  check("brownout reset: warning right away", h.warn && h.brownouts == 1, true);
  std::memset(&h, 0, sizeof(h));
  dash::health_boot(h, Boot::BROWNOUT);
  check("brownout with RTC memory lost: still warning", h.warn && h.brownouts == 1, true);
  dash::health_boot(h, Boot::POWER_ON);
  check("battery inserted (power-on): warning cleared", !h.warn && h.brownouts == 0 && h.wifi_fails == 0, true);

  dash::health_record(h, false);
  dash::health_record(h, false);
  const std::string j = dash::health_json(h, "deepsleep");
  check("status JSON", j == "{\"recent_fails\":2,\"window\":12,\"wifi_fails\":2,\"brownouts\":0,\"ok_streak\":0,"
                           "\"warn\":true,\"reset\":\"deepsleep\"}", true);

  std::cout << (fails ? "FAILED" : "all cases passed") << std::endl;
  return fails ? 1 : 0;
}
