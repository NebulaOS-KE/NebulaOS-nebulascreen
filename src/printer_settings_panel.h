#ifndef __PRINTER_SETTINGS_PANEL_H__
#define __PRINTER_SETTINGS_PANEL_H__

#include "button_container.h"
#include "mcu_panel.h"
#include "print_start_settings_panel.h"
#include "nebulaos_refusal.h"
#include "statistics_panel.h"
#include "websocket_client.h"
#include "lvgl/lvgl.h"

#include <mutex>

// Settings > Printer (S1, 2026-10-11): Restart Klipper, Restart MCU (Klipper's
// FIRMWARE_RESTART), MCU firmware (install a .bin, run 4), and the screen's
// printer preferences: default extruder
// temperature, ask before an emergency stop, inverted Y/Z jog arrows.
// Run 23: Statistics (print time, prints, filament).
// #37: Print start (the "Before every print" printer settings, own page).
class PrinterSettingsPanel {
 public:
  PrinterSettingsPanel(KWebSocketClient &ws, std::mutex &lock);
  ~PrinterSettingsPanel();

  void foreground();
#ifdef SIMULATOR
  McuPanel &sim_mcu() { return mcu_panel; }
  StatisticsPanel &sim_stats() { return statistics_panel; }
  PrintStartSettingsPanel &sim_print_start() { return print_start_panel; }
#endif

  static void _handle_callback(lv_event_t *e) {
    ((PrinterSettingsPanel *)e->user_data)->handle_callback(e);
  }

 private:
  void handle_callback(lv_event_t *e);
  void request_restart(RestartKind kind);
  void restart(const RestartDecision &d, bool mcu);

  KWebSocketClient &ws;
  std::mutex &lv_lock;

  lv_obj_t *body;   // set by SettingsUi::page() while cont is built
  lv_obj_t *cont;
  lv_obj_t *restart_klipper_btn;
  lv_obj_t *restart_mcu_btn;
  lv_obj_t *mcu_fw_btn;
  lv_obj_t *stats_btn;
  McuPanel mcu_panel;
  StatisticsPanel statistics_panel;
  PrintStartSettingsPanel print_start_panel;
  lv_obj_t *print_start_btn;
  lv_obj_t *temp_dd;
  lv_obj_t *estop_sw;
  lv_obj_t *invert_y_sw;
  lv_obj_t *invert_z_sw;
  ButtonContainer back_btn;
};

#endif // __PRINTER_SETTINGS_PANEL_H__
