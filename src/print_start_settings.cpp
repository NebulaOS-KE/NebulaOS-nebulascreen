#include "print_start_settings.h"

// #37 (2026-12-07): see print_start_settings.h.
//
// This file may be distributed under the terms of the GNU GPLv3 license.

const std::vector<PrintStartSwitch> &print_start_switches() {
  static const std::vector<PrintStartSwitch> s = {
    {"Bed_Warp_Stabilisation", "Bed soak before printing",
     "Waits for the bed to stop warping after heating. For ABS/ASA and large prints."},
    {"Precise_Bed_Mesh", "Precise bed mesh",
     "Taps every point twice. Better first layer, bed measuring takes about twice as long."},
  };
  return s;
}

std::string print_start_set_pin(const std::string &pin, bool on) {
  return "SET_PIN PIN=" + pin + " VALUE=" + (on ? "1" : "0");
}

PrintStartSwitchView print_start_switch_view(const json &printer_state, const std::string &pin) {
  PrintStartSwitchView v;
  if (!printer_state.is_object()) {
    return v;
  }
  bool ready = false;   // only a known "ready" proves a switch is missing
  bool known = false;
  auto wh = printer_state.find("webhooks");
  if (wh != printer_state.end() && wh->is_object()) {
    auto st = wh->find("state");
    if (st != wh->end() && st->is_string()) {
      known = true;
      ready = st->get<std::string>() == "ready";
    }
  }
  auto p = printer_state.find("output_pin " + pin);
  if (p == printer_state.end() || !p->is_object()) {
    v.absent = known && ready;
    return v;
  }
  v.present = true;
  auto value = p->find("value");
  v.on = value != p->end() && value->is_number() && value->get<double>() >= 0.5;
  v.enabled = known ? ready : true;
  return v;
}
