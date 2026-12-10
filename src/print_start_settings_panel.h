#ifndef __PRINT_START_SETTINGS_PANEL_H__
#define __PRINT_START_SETTINGS_PANEL_H__

#include "button_container.h"
#include <mutex>
#include "notify_consumer.h"
#include "websocket_client.h"
#include "lvgl/lvgl.h"

#include <mutex>
#include <vector>

// Settings > Printer > Print start (#37, 2026-12-07): the "Before every
// print" printer settings - Bed soak before printing, Precise bed mesh. Each
// switch is the Klipper [output_pin] Mainsail shows: it shows the live value
// and flips it with SET_PIN (print_start_settings.h), so the screen and
// Mainsail are always the same. Greyed out while Klipper is not ready.
class PrintStartSettingsPanel : public NotifyConsumer {
 public:
  PrintStartSettingsPanel(KWebSocketClient &ws, std::mutex &lock);
  ~PrintStartSettingsPanel();

  void foreground();
  void consume(json &j);
#ifdef SIMULATOR
  // Shows the page for this printer state (the screenshot tour).
  void sim_state(const json &printer_state);
#endif

  static void _handle_callback(lv_event_t *e) {
    ((PrintStartSettingsPanel *)e->user_data)->handle_callback(e);
  }

 private:
  void refresh(const json &printer_state);
  json stored_state();   // the subscribed printer state (State)
  void handle_callback(lv_event_t *e);

  KWebSocketClient &ws;

  lv_obj_t *body;   // set by SettingsUi::page() while cont is built
  lv_obj_t *cont;
  std::vector<lv_obj_t *> switches;   // print_start_switches() order
  // per switch: its row, hint and the divider above it - hidden together
  // when the firmware has no such switch (1.0.6)
  std::vector<std::vector<lv_obj_t *>> parts;
  ButtonContainer back_btn;
#ifdef SIMULATOR
  json sim_override;     // sim_state(): used instead of State
#endif
};

#endif // __PRINT_START_SETTINGS_PANEL_H__
