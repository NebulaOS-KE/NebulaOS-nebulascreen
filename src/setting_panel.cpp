#include "setting_panel.h"
#include "nebulaos_image.h"
#include "spdlog/spdlog.h"

LV_IMG_DECLARE(network_img);
LV_IMG_DECLARE(display_img);
LV_IMG_DECLARE(print);
LV_IMG_DECLARE(sysinfo_img);
LV_IMG_DECLARE(update_img);
LV_IMG_DECLARE(reset_img);

SettingPanel::SettingPanel(KWebSocketClient &c, std::mutex &l, lv_obj_t *parent, SpoolmanPanel &sm)
  : ws(c)
  , lv_lock(l)
  , cont(lv_obj_create(parent))
  , connections_panel(c, l, sm)
  , display_panel(c, l)
  , printer_panel(c, l)
  , system_panel(c, l)
  , updates_panel(c, l)
  , reset_panel(c, l)
  , connections_btn(cont, &network_img, "Connections", &SettingPanel::_handle_callback, this)
  , display_btn(cont, &display_img, "Display", &SettingPanel::_handle_callback, this)
  , printer_btn(cont, &print, "Printer", &SettingPanel::_handle_callback, this)
  , system_btn(cont, &sysinfo_img, "System", &SettingPanel::_handle_callback, this)
  , updates_btn(cont, &update_img, "Updates", &SettingPanel::_handle_callback, this)
  , reset_btn(cont, &reset_img, "Reset", &SettingPanel::_handle_callback, this)
{
  lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(cont, LV_PCT(100), LV_PCT(100));

  static lv_coord_t rows[] = {LV_GRID_FR(1), LV_GRID_FR(5), LV_GRID_FR(5), LV_GRID_FR(1),
    LV_GRID_TEMPLATE_LAST};
  static lv_coord_t cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1),
    LV_GRID_TEMPLATE_LAST};
  lv_obj_set_grid_dsc_array(cont, cols, rows);
  lv_obj_set_style_pad_column(cont, 14, 0);

  ButtonContainer *tiles[] = {&connections_btn, &display_btn, &printer_btn,
                              &system_btn, &updates_btn, &reset_btn};
  for (int i = 0; i < 6; ++i) {
    lv_obj_set_grid_cell(tiles[i]->get_container(), LV_GRID_ALIGN_STRETCH, i % 3, 1,
                         LV_GRID_ALIGN_STRETCH, 1 + i / 3, 1);
  }
}

SettingPanel::~SettingPanel() {
  if (cont != NULL) {
    lv_obj_del(cont);
    cont = NULL;
  }
}

lv_obj_t *SettingPanel::get_container() {
  return cont;
}

void SettingPanel::enable_spoolman() {
  connections_panel.enable_spoolman();
}

void SettingPanel::handle_callback(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) {
    return;
  }
  lv_obj_t *btn = lv_event_get_current_target(event);
  if (btn == connections_btn.get_container()) {
    connections_panel.foreground();
  } else if (btn == display_btn.get_container()) {
    display_panel.foreground();
  } else if (btn == printer_btn.get_container()) {
    printer_panel.foreground();
  } else if (btn == system_btn.get_container()) {
    system_panel.foreground();
  } else if (btn == updates_btn.get_container()) {
    updates_panel.foreground();
  } else if (btn == reset_btn.get_container()) {
    reset_panel.foreground();
  }
}

#ifdef SIMULATOR
#include "settings_ui.h"
#include "utils.h"
#include "nebulaos_system.h"
#include "nebulaos_refusal.h"
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

void sim_screenshot(const char *path);  // main.cpp

struct SimTour {
  std::string dir;
  SimSteps steps;
  std::function<void()> done;
  size_t next = 0;
  bool shoot = false;
};

// One step every 600 ms: run it, then save the frame as <dir>/<name>.ppm on the
// next tick. `done` runs after the last screenshot.
void sim_run_tour(const std::string &dir, SimSteps steps, std::function<void()> done,
                  unsigned period_ms) {
  auto *t = new SimTour();
  t->dir = dir;
  t->steps = std::move(steps);
  t->done = std::move(done);
  lv_timer_create([](lv_timer_t *timer) {
    auto *t = (SimTour *)timer->user_data;
    if (t->shoot) {
      std::string path = t->dir + "/" + t->steps[t->next].first + ".ppm";
      sim_screenshot(path.c_str());
      t->shoot = false;
      if (++t->next >= t->steps.size()) {
        lv_timer_del(timer);
        auto done = t->done;
        delete t;
        if (done) done();
      }
      return;
    }
    t->steps[t->next].second();
    t->shoot = true;
  }, period_ms, t);
}

void SettingPanel::sim_tour(const char *dir, lv_obj_t *home) {
  auto close_dialogs = []() { SettingsUi::dismiss_confirms(); };
  SimSteps steps = {
    {"01-settings", [home]() { lv_obj_move_foreground(home); }},
    {"02-connections", [this]() { connections_panel.foreground(); connections_panel.sim_fill(); }},
    {"03-wifi", [this]() { connections_panel.sim_wifi(); }},
    {"04-display", [this]() { display_panel.foreground(); display_panel.sim_fill(); }},
    {"05-printer", [this]() { printer_panel.foreground(); }},
    {"06-system", [this]() { system_panel.foreground(); system_panel.sim_fill(); }},
    {"07-updates", [this]() { updates_panel.foreground(); updates_panel.sim_fill(); }},
    {"08-reset", [this]() { reset_panel.foreground(); }},
    {"09-clean-reset-confirm", [this]() { reset_panel.sim_tap(2); }},
    {"10-swap-confirm", [this, close_dialogs]() { close_dialogs(); reset_panel.sim_tap(3); }},
    {"11-reboot-confirm", [this, close_dialogs]() {
      close_dialogs(); system_panel.foreground(); system_panel.sim_fill(); system_panel.sim_tap_reboot(); }},
    // Run 4: printer name and MCU firmware.
    {"12-hostname", [this, close_dialogs]() {
      close_dialogs(); connections_panel.foreground(); connections_panel.sim_fill();
      connections_panel.sim_rename(); connections_panel.sim_hostname().sim_type("ke-workshop"); }},
    {"13-hostname-invalid", [this]() { connections_panel.sim_hostname().sim_type("ke_workshop"); }},
    {"14-hostname-confirm", [this]() {
      connections_panel.sim_hostname().sim_type("ke-workshop"); connections_panel.sim_hostname().sim_save(); }},
    {"15-printer", [this, close_dialogs]() { close_dialogs(); printer_panel.foreground(); }},
    {"16-mcu", [this]() { printer_panel.sim_mcu().foreground(); printer_panel.sim_mcu().sim_fill(); }},
    {"17-mcu-confirm", [this]() { printer_panel.sim_mcu().sim_install(0); }},
    {"18-mcu-busy", [this, close_dialogs]() { close_dialogs(); printer_panel.sim_mcu().sim_busy(); }},
    {"19-mcu-done", [this]() {
      printer_panel.sim_mcu().sim_result(R"({"result":{"result":"FLASHED","native":false}})"); }},
    {"20-mcu-failed", [this, close_dialogs]() {
      close_dialogs(); printer_panel.sim_mcu().sim_result(
        R"({"error":{"code":500,"message":"FLASH_FAILED: Could not enter bootloader: no handshake"}})"); }},
    // Run 23 (Tim): Settings > Printer > Statistics.
    {"20a-statistics", [this, close_dialogs]() {
      close_dialogs(); printer_panel.sim_stats().foreground(); printer_panel.sim_stats().sim_fill(
        R"({"result":{"lifetime":{"print_time":4449600},
        "nebulaos":{"print_time":9000,"jobs":14,"filament_mm":45200,"longest_print":11400,
          "by_status":{"completed":11,"cancelled":2,"error":1},
          "recent":[{"filename":"3dbenchy_PLA_46m54s.gcode","status":"completed","print_time":2814},
                    {"filename":"xyz-10mm-calibration-cube.gcode","status":"completed","print_time":321},
                    {"filename":"bracket_v3.gcode","status":"cancelled","print_time":640},
                    {"filename":"vase.gcode","status":"error","print_time":4100},
                    {"filename":"benchy.gcode","status":"completed","print_time":2900}]},
        "before":{"creality":{"status":"imported","print_time":4440600},
                  "moonraker":{"status":"absent"}}}})"); }},
    // System image (on-printer image updates, 2026-10-14).
    {"21-updates", [this, close_dialogs]() {
      close_dialogs(); updates_panel.foreground(); updates_panel.sim_fill(); }},
    {"22-image", [this]() {
      updates_panel.sim_image().foreground(); updates_panel.sim_image().sim_fill(); }},
    {"23-image-confirm-nebulaos", [this]() { updates_panel.sim_image().sim_check(R"({"result":{
      "result":"OK","file":"upload/NebulaOS-KE-2026-10-15.img","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
      "size":98412544,"version":"2026.10.15","system":"nebulaos","target":"A",
      "slots":{"running":"B","A":{"kernel":"Linux-4.4.94","system":"creality"},
               "B":{"kernel":"Linux-6.6.157-rt79","system":"nebulaos"}}}})"); }},
    {"24-image-confirm-creality", [this, close_dialogs]() {
      close_dialogs(); updates_panel.sim_image().sim_check(R"({"result":{
      "result":"OK","file":"usb/sda1/Ender-3_V3_KE_F005_ota_img_V1.1.0.12.img","sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
      "size":112283648,"version":"1.1.0.12","system":"creality","target":"A",
      "slots":{"running":"B","A":{"kernel":"Linux-6.6.157-rt79","system":"nebulaos"},
               "B":{"kernel":"Linux-6.6.157-rt79","system":"nebulaos"}}}})"); }},
    {"25-image-refused", [this, close_dialogs]() {
      close_dialogs(); updates_panel.sim_image().sim_check(
        R"J({"error":{"code":400,"message":"INVALID_IMAGE: not a KE update package (no ota_update.in)"}})J"); }},
    {"26-image-writing", [this, close_dialogs]() {
      close_dialogs(); updates_panel.sim_image().sim_progress(
        R"({"result":{"job":{"state":"running","phase":"writing","percent":57}}})"); }},
    {"27-image-restarting", [this]() { updates_panel.sim_image().sim_progress(
        R"({"result":{"job":{"state":"restarting","phase":"restarting","percent":100,"target":"A"}}})"); }},
    {"28-image-failed", [this]() { updates_panel.sim_image().sim_progress(
        R"({"result":{"job":{"state":"failed","phase":"failed","error":"INVALID_IMAGE",
           "message":"rootfs.squashfs chunk 41 is damaged","target_cleared":true}}})"); }},
    {"29-image-rolled-back", [close_dialogs]() {
      close_dialogs();
      auto l = image_last(json::parse(R"({"result":{"last":{"result":"ROLLED_BACK","version":"2026.10.15",
        "system":"nebulaos","from":"B","to":"A","note":"Klipper or the screen did not come up within 300 s"}}})"));
      SettingsUi::notice(l.title.c_str(), l.text.c_str()); }},
    {"30-swap-confirm-nebulaos", [this, close_dialogs]() {
      close_dialogs(); reset_panel.foreground();
      reset_panel.sim_slots(R"({"result":{"slots":{"running":"B","A":{"kernel":"Linux-6.6.157-rt79","system":"nebulaos"},
        "B":{"kernel":"Linux-6.6.157-rt79","system":"nebulaos"}}}})");
      reset_panel.sim_tap(3); }},
    // G91 v3.4: the refusal popup and the image install's stop outcomes
    {"31-refusal-active", [close_dialogs]() {
      close_dialogs(); SettingsUi::show_if_refused(json::parse(
        R"({"error":{"code":409,"message":"ACTIVE: Not possible while the printer is moving or heating."}})")); }},
    {"32-refusal-updating", [close_dialogs]() {
      close_dialogs(); SettingsUi::show_if_refused(json::parse(
        R"({"error":{"code":409,"message":"UPDATING: The new system is still being checked - try again after the check."}})")); }},
    {"33-image-stopped-print", [this, close_dialogs]() {
      close_dialogs(); updates_panel.sim_image().foreground(); updates_panel.sim_image().sim_progress(
        R"({"result":{"job":{"state":"failed","phase":"stopped_print","error":"PRINTING","stopped":true,"target_cleared":true}}})"); }},
    {"34-image-next-power-on", [this, close_dialogs]() {
      close_dialogs(); updates_panel.sim_image().sim_progress(
        R"({"result":{"job":{"state":"finished","phase":"next_power_on","percent":100,"target":"A"}}})"); }},
    // G98 (Run 18): Settings > Printer > Restart Klipper while heating
    {"35-restart-klipper-refused", [this, close_dialogs]() {
      close_dialogs(); printer_panel.foreground();
      RestartDecision d = restart_decision(RestartKind::KLIPPER, json::parse(
        R"({"result":{"busy":true,"reason":"ACTIVE","klippy":"ready","profile":"restart",
            "message":"Not possible while the printer is moving or heating."}})"));
      SettingsUi::refusal(d.refusal); }},
    // Spoolman server (Printers-style layout, 2026-10-30).
    {"36-spoolman", [this, close_dialogs]() {
      close_dialogs(); connections_panel.foreground(); connections_panel.sim_fill();
      connections_panel.sim_spoolman().foreground("http://192.168.0.235:7912"); }},
    {"37-spoolman-typing", [this]() {
      connections_panel.sim_spoolman().sim_fill("192.168.0.20", "7912"); }},
    {"38-spoolman-none", [this]() {
      connections_panel.sim_spoolman().foreground(""); connections_panel.sim_spoolman().sim_none(); }},
    // Nebula Camera (2026-10-31): button greyed out without one, Save on the page.
    {"39-display-no-nebula-camera", [this, close_dialogs]() {
      close_dialogs(); display_panel.foreground(); display_panel.sim_fill();
      display_panel.sim_camera_present(false); }},
    {"40-display-nebula-camera", [this]() { display_panel.sim_camera_present(true); }},
    {"41-camera", [this]() {
      display_panel.sim_camera().foreground(); display_panel.sim_camera().sim_fill(); }},
    {"42-camera-unsaved", [this]() { display_panel.sim_camera().sim_edit(); }},
    {"43-camera-back-unsaved", [this]() { display_panel.sim_camera().sim_back(); }},
  };
  sim_run_tour(dir, std::move(steps), []() { exit(0); });
}
// GUPPY_SIM_LIVE (Run 23, wiki): the settings pages against a mock Moonraker
// that answers from a printer's read-only API snapshot. Each page fetches its
// own data, as on a printer; 2.5 s per page leaves room for the replies.
void SettingPanel::sim_live_tour(const char *dir, std::function<void()> done) {
  auto close_dialogs = []() { SettingsUi::dismiss_confirms(); };
  SimSteps steps = {
    {"L20-connections", [this]() { connections_panel.foreground(); }},
    {"L21-static-ip", [this]() {
      connections_panel.sim_wifi_panel().sim_static_ip().foreground("HomeWiFi"); }},
    {"L22-network-detail", [this]() {
      // ssid, security and address as the snapshot's wifi/network status
      // give them; the signal comes from a scan, which the snapshot lacks.
      connections_panel.sim_wifi_panel().sim_network_detail().foreground(
        "HomeWiFi", "-", "Secured (WPA/WPA2)", "192.168.1.52"); }},
    {"L23-printer-select", [this]() {
      connections_panel.sim_wifi_panel().sim_network_detail().hide();
      connections_panel.sim_printer_select().foreground(); }},
    {"L30-system", [this]() { system_panel.foreground(); }},
    {"L31-storage", [this]() { system_panel.sim_storage().foreground(); }},
    {"L32-storage-free-up-space", [this]() { system_panel.sim_storage().sim_free_space(); }},
    {"L33-storage-clean-creality", [this, close_dialogs]() {
      close_dialogs(); system_panel.sim_storage().sim_cleanup(); }},
    {"L34-logs", [this, close_dialogs]() { close_dialogs(); system_panel.sim_logs().foreground(); }},
    {"L35-report", [this]() { system_panel.sim_report().foreground(); }},
    {"L40-printer", [this]() { printer_panel.foreground(); }},
    {"L41-mcu", [this]() { printer_panel.sim_mcu().foreground(); }},
    {"L42-statistics", [this]() { printer_panel.sim_stats().foreground(); }},
    {"L50-display", [this]() { display_panel.foreground(); }},
    {"L51-camera", [this]() { display_panel.sim_camera().foreground(); }},
    {"L60-updates", [this]() { updates_panel.foreground(); }},
    {"L61-image", [this]() { updates_panel.sim_image().foreground(); }},
    {"L70-reset", [this]() { reset_panel.foreground(); }},
    // ---- Round 2: sub-pages, dialogs, keypads and results ----
    // Boot logo page (Display > Boot logo): real images and status. The preview
    // is a POST (boot_display.preview), which the snapshot cannot answer.
    {"L52-boot-logo", [this]() {
      sim_close_dialogs(); display_panel.foreground(); display_panel.sim_boot_logo().foreground(); }},
    {"L53-boot-logo-list", [this]() { display_panel.sim_boot_logo().sim_open_list(); }},
    {"L54-boot-logo-other-selected", [this]() {
      display_panel.sim_boot_logo().sim_close_list(); display_panel.sim_boot_logo().sim_select(1); }},
    {"L55-boot-logo-apply-confirm", [this]() { display_panel.sim_boot_logo().sim_apply(); }},
    {"L56-boot-logo-apply-nebulaos-confirm", [this]() {
      sim_close_dialogs(); display_panel.sim_boot_logo().sim_select(0);
      display_panel.sim_boot_logo().sim_apply(); }},
    {"L57-boot-logo-restore-confirm", [this]() {
      sim_close_dialogs();
      if (display_panel.sim_boot_logo().sim_can_restore()) display_panel.sim_boot_logo().sim_restore(); }},
    {"L57a-boot-logo-delete-confirm", [this]() {
      sim_close_dialogs();
      auto &b = display_panel.sim_boot_logo();
      for (int i = 1; i < 40; i++) { b.sim_select(i); if (b.sim_can_delete()) break; }
      if (b.sim_can_delete()) b.sim_delete(); }},
    {"L58-boot-logo-add-from-usb", [this]() { sim_close_dialogs(); display_panel.sim_boot_logo().sim_usb(); }},
    {"L59-camera-defaults-confirm", [this]() {
      sim_close_dialogs(); display_panel.sim_camera().foreground(); display_panel.sim_camera().sim_defaults(); }},
    {"L59a-camera-manual-exposure-confirm", [this]() {
      sim_close_dialogs(); display_panel.sim_camera().sim_manual_exposure(); }},
    {"L5A-camera-restart-confirm", [this]() { sim_close_dialogs(); display_panel.sim_camera().sim_restart(); }},
    // Static IP editing (real static config; the typed 300 is fed in and is
    // refused by the page's own check, so nothing is sent)
    {"L24-static-ip-keypad", [this]() {
      sim_close_dialogs(); connections_panel.foreground();
      connections_panel.sim_wifi_panel().sim_static_ip().foreground("HomeWiFi");
      connections_panel.sim_wifi_panel().sim_static_ip().sim_focus(3); }},
    {"L25-static-ip-invalid", [this]() {
      auto &p = connections_panel.sim_wifi_panel().sim_static_ip();
      p.sim_set_octet(3, "300"); p.sim_hide_kb(); p.sim_save(); }},
    {"L26-static-ip-revert-confirm", [this]() {
      // (foreground() would refresh and hold the page busy for the reply)
      connections_panel.sim_wifi_panel().sim_static_ip().sim_set_octet(3, "52");
      connections_panel.sim_wifi_panel().sim_static_ip().sim_revert(); }},
    // Wi-Fi (fed in: a scan - the two saved networks are the snapshot's,
    // OtherNetwork and every signal level are made up)
    {"L27-wifi-list", [this]() {
      sim_close_dialogs();
      connections_panel.sim_wifi_panel().sim_scan(R"({"result":{"complete":true,
        "status":{"state":"COMPLETED","ssid":"HomeWiFi","address":"192.168.1.52"},
        "networks":[
          {"ssid":"HomeWiFi","signal":-52,"security":"psk","saved":true,"current":true},
          {"ssid":"HomeWiFi2","signal":-67,"security":"psk","saved":true,"current":false},
          {"ssid":"OtherNetwork","signal":-74,"security":"psk","saved":false,"current":false}]}})"); }},
    {"L28-wifi-forget-confirm", [this]() {
      connections_panel.sim_wifi_panel().forget_current_network(); }},
    {"L29-wifi-password", [this]() {
      sim_close_dialogs();
      connections_panel.sim_wifi_panel().handle_row_activated("OtherNetwork"); }},
    {"L2A-wifi-hidden-network", [this]() {
      connections_panel.sim_wifi_panel().start_hidden_network(); }},
    // Spoolman server (the configured server is the snapshot's)
    {"L2B-spoolman-server", [this]() {
      sim_close_dialogs(); connections_panel.foreground();
      connections_panel.sim_spoolman().foreground("http://192.168.1.54:7912"); }},
    {"L2C-spoolman-remove-confirm", [this]() { connections_panel.sim_spoolman().sim_remove(); }},
    // Fed in: a new server typed in (192.168.1.60 is made up), then Use
    {"L2D-spoolman-save-confirm", [this]() {
      sim_close_dialogs(); connections_panel.sim_spoolman().sim_fill("192.168.1.60", "7912");
      connections_panel.sim_spoolman().sim_save(); }},
    {"L2E-printer-add-keyboard", [this]() {
      sim_close_dialogs(); connections_panel.sim_printer_select().foreground();
      connections_panel.sim_printer_select().sim_focus_name(); }},
    // System, Report, MCU
    {"L36-shutdown-confirm", [this]() {
      sim_close_dialogs(); system_panel.foreground(); system_panel.sim_tap_shutdown(); }},
    {"L37-reboot-confirm", [this]() { sim_close_dialogs(); system_panel.sim_tap_reboot(); }},
    {"L38-report-save-confirm", [this]() {
      sim_close_dialogs(); system_panel.sim_report().foreground(); system_panel.sim_report().sim_save(); }},
    {"L43-mcu-reinstall-confirm", [this]() {
      sim_close_dialogs(); printer_panel.sim_mcu().foreground(); printer_panel.sim_mcu().sim_reinstall(); }},
    // Updates (real update_manager state)
    {"L62-update-klipper-confirm", [this]() {
      sim_close_dialogs(); updates_panel.foreground(); updates_panel.sim_upgrade("klipper", "Klipper"); }},
    {"L63-update-all-confirm", [this]() { sim_close_dialogs(); updates_panel.sim_upgrade("", ""); }},
    // System image online: ke-dev's real last check (its OTA test from 0.9.9)
    {"L64-online-available", [this]() {
      sim_close_dialogs(); updates_panel.sim_image().foreground();
      updates_panel.sim_image().sim_online(R"({"result":{"available":true,"checked_at":1793819185,
        "img":{"name":"NebulaOS-Ender3V3KE-1.0.0.img","sha256":"24073917bc47017ec4764b847945cb21190ce4e3b56500b487d626087a2c3b9f",
        "size":148918994,"url":"https://github.com/NebulaOS-KE/NebulaOS/releases/download/v1.0.0/NebulaOS-Ender3V3KE-1.0.0.img"},
        "notes":null,"result":"AVAILABLE","running_version":"0.9.9",
        "source_head":"ba98eecbba13f49fd88c0aea5f20f57900463d92","version":"1.0.0"}})"); }},
    // Derived: the same release record checked by a printer that runs 1.0.0
    {"L65-online-up-to-date", [this]() {
      sim_close_dialogs();
      updates_panel.sim_image().sim_online(R"({"result":{"available":false,"checked_at":1793819185,
        "result":"UP_TO_DATE","running_version":"1.0.0","version":"1.0.0"}})"); }},
    // Fed in: download progress and its two endings (texts are the app's and ota.py's)
    {"L66-download-progress", [this]() {
      sim_close_dialogs();
      updates_panel.sim_image().sim_download(R"({"result":{"download":{"state":"running","percent":37,"version":"1.0.0"}}})"); }},
    {"L67-download-stopped", [this]() {
      updates_panel.sim_image().sim_download(R"({"result":{"download":{"state":"failed","version":"1.0.0",
        "error":"INTERRUPTED","message":"The download stopped; start it again."}}})"); }},
    {"L68-download-done", [this]() {
      sim_close_dialogs(); updates_panel.sim_image().sim_stop_busy();
      updates_panel.sim_image().sim_download(R"({"result":{"download":{"state":"running","percent":99,"version":"1.0.0"}}})");
      updates_panel.sim_image().sim_download(R"({"result":{"download":{"state":"finished","version":"1.0.0"}}})"); }},
    // ke-dev's real trial result after the OTA test (image-update-last.json)
    {"L69-image-update-confirmed", [this]() {
      sim_close_dialogs(); updates_panel.sim_image().sim_stop_busy();
      auto l = image_last(json::parse(R"({"result":{"last":{"acknowledged":false,"at":1793819720,
        "file":"ota/NebulaOS-Ender3V3KE-1.0.0.img","from":"A","note":null,"result":"CONFIRMED",
        "system":"nebulaos","to":"B","version":"1.0.0"}}})"));
      if (l.show) SettingsUi::notice(l.title.c_str(), l.text.c_str()); }},
    // Reset confirmations (real slots for the swap)
    {"L71-reset-gui-confirm", [this]() { sim_close_dialogs(); reset_panel.foreground(); reset_panel.sim_tap(0); }},
    {"L72-reset-touch-confirm", [this]() { sim_close_dialogs(); reset_panel.sim_tap(1); }},
    {"L73-clean-reset-confirm", [this]() { sim_close_dialogs(); reset_panel.sim_tap(2); }},
    {"L74-swap-slot-confirm", [this]() { sim_close_dialogs(); reset_panel.sim_tap(3); }},
    // Fed in: the one-time notice after a clean NebulaOS reset (text is the app's)
    {"L75-after-clean-reset-notice", [this]() {
      sim_close_dialogs(); SettingsUi::notice(AFTER_RESET_TITLE, AFTER_RESET_TEXT); }},
    // Last: the homing modal keeps its own pointer, so nothing closes it after.
    {"L99-homing-required", [this]() {
      sim_close_dialogs(); printer_panel.foreground();
      KUtils::show_homing_prompt(ws); }},
  };
  sim_run_tour(dir, std::move(steps), std::move(done), 2500);
}

// Every lv_msgbox under `o` (the app's own msgboxes sit on the top layer).
static void sim_collect_msgboxes(lv_obj_t *o, std::vector<lv_obj_t *> &out) {
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(o); i++) {
    lv_obj_t *c = lv_obj_get_child(o, i);
    if (lv_obj_check_type(c, &lv_msgbox_class)) out.push_back(c);
    else sim_collect_msgboxes(c, out);
  }
}

void sim_close_dialogs() {
  SettingsUi::dismiss_confirms();
  std::vector<lv_obj_t *> boxes;
  sim_collect_msgboxes(lv_layer_top(), boxes);
  sim_collect_msgboxes(lv_scr_act(), boxes);
  for (lv_obj_t *b : boxes) lv_msgbox_close(b);
}
#endif
