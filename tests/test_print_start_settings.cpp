// Offline tests for src/print_start_settings.cpp (#37, 2026-12-07). Build/run:
//   make test-print-start-settings
//
// This file may be distributed under the terms of the GNU GPLv3 license.
#include "minitest.h"
#include "../src/print_start_settings.h"

TEST(PrintStartSettings, the_two_switches_in_order) {
  auto &s = print_start_switches();
  ASSERT_EQ(s.size(), (size_t)2);
  ASSERT_EQ(std::string(s[0].pin), std::string("Bed_Warp_Stabilisation"));
  ASSERT_EQ(std::string(s[1].pin), std::string("Precise_Bed_Mesh"));
}

TEST(PrintStartSettings, set_pin_like_mainsail) {
  ASSERT_EQ(print_start_set_pin("Precise_Bed_Mesh", true),
            std::string("SET_PIN PIN=Precise_Bed_Mesh VALUE=1"));
  ASSERT_EQ(print_start_set_pin("Bed_Warp_Stabilisation", false),
            std::string("SET_PIN PIN=Bed_Warp_Stabilisation VALUE=0"));
}

TEST(PrintStartSettings, live_value_and_ready) {
  json st = json::parse(R"({"output_pin Precise_Bed_Mesh": {"value": 1.0},
                            "webhooks": {"state": "ready"}})");
  auto v = print_start_switch_view(st, "Precise_Bed_Mesh");
  ASSERT_TRUE(v.present);
  ASSERT_TRUE(v.on);
  ASSERT_TRUE(v.enabled);
  st["output_pin Precise_Bed_Mesh"]["value"] = 0.0;
  ASSERT_FALSE(print_start_switch_view(st, "Precise_Bed_Mesh").on);
}

TEST(PrintStartSettings, greyed_out_while_klipper_is_not_ready) {
  json st = json::parse(R"({"output_pin Bed_Warp_Stabilisation": {"value": 1.0},
                            "webhooks": {"state": "startup"}})");
  auto v = print_start_switch_view(st, "Bed_Warp_Stabilisation");
  ASSERT_TRUE(v.present);
  ASSERT_TRUE(v.on);
  ASSERT_FALSE(v.enabled);
}

TEST(PrintStartSettings, missing_switch_is_off_and_disabled) {
  json st = json::parse(R"({"webhooks": {"state": "ready"}})");
  auto v = print_start_switch_view(st, "Precise_Bed_Mesh");
  ASSERT_FALSE(v.present);
  ASSERT_FALSE(v.on);
  ASSERT_FALSE(v.enabled);
  ASSERT_TRUE(v.absent);   // Klipper ready without it: older firmware, hidden
  ASSERT_FALSE(print_start_switch_view(json(), "Precise_Bed_Mesh").present);
  ASSERT_FALSE(print_start_switch_view(json(), "Precise_Bed_Mesh").absent);
  ASSERT_FALSE(print_start_switch_view(json::parse(R"({"output_pin Precise_Bed_Mesh": null})"),
                                       "Precise_Bed_Mesh").present);
}

TEST(PrintStartSettings, missing_while_klipper_starts_is_not_hidden) {
  // not ready yet, or state unknown: the switch may still come - keep it
  for (const char *s : {R"({"webhooks": {"state": "startup"}})", R"({"webhooks": {}})", "{}"}) {
    auto v = print_start_switch_view(json::parse(s), "Precise_Bed_Mesh");
    ASSERT_FALSE(v.absent);
    ASSERT_FALSE(v.enabled);
  }
}

TEST(PrintStartSettings, no_webhooks_counts_as_ready) {
  json st = json::parse(R"({"output_pin Precise_Bed_Mesh": {"value": 0}})");
  ASSERT_TRUE(print_start_switch_view(st, "Precise_Bed_Mesh").enabled);
}

int main() {
  return minitest::run_all("print_start_settings") > 0 ? 1 : 0;
}
