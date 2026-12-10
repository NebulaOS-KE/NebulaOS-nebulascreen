#ifndef __PRINT_START_SETTINGS_H__
#define __PRINT_START_SETTINGS_H__

#include "hv/json.hpp"

#include <string>
#include <vector>

using json = nlohmann::json;

// Settings > Printer > Print start (#37, 2026-12-07), LVGL-free.
//
// The "Before every print" printer settings are Klipper [output_pin]
// switches on virtual pins (firmware print.cfg), remembered by the
// extensions (nebulaos_bed_soak, nebulaos_precise_mesh). Mainsail shows the
// same switches: the screen reads the live pin value from the subscribed
// printer state and flips it with SET_PIN, exactly like Mainsail, so both
// always show the same value. START_PRINT reads them when the print starts;
// BED_SOAK= / PRECISE_MESH= from the slicer win for that one print.
//
// This file may be distributed under the terms of the GNU GPLv3 license.

struct PrintStartSwitch {
  const char *pin;     // the [output_pin <pin>] name
  const char *title;
  const char *hint;
};

// The switches, in page order.
const std::vector<PrintStartSwitch> &print_start_switches();

// The G-code that sets a switch.
std::string print_start_set_pin(const std::string &pin, bool on);

struct PrintStartSwitchView {
  bool present = false;   // Klipper has the switch (firmware with the feature)
  bool on = false;
  bool enabled = false;   // can be flipped now: present and Klipper ready
  bool absent = false;    // Klipper is ready and has no such switch (older
                          // firmware): the screen hides it (1.0.6)
};

// From the subscribed printer state (the "printer_state" object: keys
// "output_pin <pin>" and "webhooks"). A missing webhooks state counts as
// ready (older state snapshots carry none).
PrintStartSwitchView print_start_switch_view(const json &printer_state, const std::string &pin);

#endif // __PRINT_START_SETTINGS_H__
