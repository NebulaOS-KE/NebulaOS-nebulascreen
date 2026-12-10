#include "system_panel.h"
#include "nebulascreen_paths.h"
#include "config.h"
#include "nebulaos_display.h"
#include "nebulaos_system.h"
#include "settings_ui.h"
#include "utils.h"
#include "spdlog/spdlog.h"

#include <vector>

LV_IMG_DECLARE(back);
LV_IMG_DECLARE(logs_img);
LV_IMG_DECLARE(refresh_img);
LV_IMG_DECLARE(power_img);
LV_IMG_DECLARE(info_img);
LV_IMG_DECLARE(sd_img);

#if defined(NEBULASCREEN_VERSION)
#define GS_VERSION NEBULASCREEN_VERSION
#elif defined(GUPPYSCREEN_VERSION)
#define GS_VERSION GUPPYSCREEN_VERSION
#else
#define GS_VERSION "dev-snapshot"
#endif


SystemPanel::SystemPanel(KWebSocketClient &c, std::mutex &lock)
  : ws(c)
  , lv_lock(lock)
  , cont(SettingsUi::page("System", &body))
  , back_btn(cont, &back, "Back", &SystemPanel::_handle_callback, this)
  , logs_panel(c, lock)
  , report_panel(c, lock)
  , storage_panel(c, lock)
{
  SettingsUi::on_shown(cont, [this]() { shown(); });
  lv_obj_t *left = SettingsUi::column(body, 60);
  lv_obj_t *right = SettingsUi::column(body, 37);

  info_label = lv_label_create(left);
  lv_obj_set_width(info_label, LV_PCT(100));
  lv_label_set_long_mode(info_label, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_font(info_label, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_line_space(info_label, 3, 0);
  lv_label_set_text(info_label, "Loading...");

  // G69/G66 (2026-10-16): own pages, side by side under the info (the log
  // level moved to Report a problem).
  lv_obj_t *pages = lv_obj_create(left);
  lv_obj_set_size(pages, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(pages, 0, 0);
  lv_obj_set_style_border_width(pages, 0, 0);
  lv_obj_set_style_bg_opa(pages, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(pages, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(pages, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(pages, 6, 0);
  report_btn = SettingsUi::icon_button(pages, &info_img, "Report a problem",
                                       &SystemPanel::_handle_callback, this);
  storage_btn = SettingsUi::icon_button(pages, &sd_img, "Storage", &SystemPanel::_handle_callback, this);
  for (lv_obj_t *b : {report_btn, storage_btn}) {
    lv_obj_set_width(b, LV_PCT(48));
    lv_obj_set_height(b, 34);
  }

  // 1.0.6: CPU speed. Off = 912 MHz (default, recommended), on = 1200 MHz
  // (Creality's stock speed). A change asks first and restarts the printer.
  // Hidden until the system reports it (machine.nebulaos.info "cpu").
  cpu_row = SettingsUi::row(left, "CPU at 1200 MHz");
  cpu_sw = lv_switch_create(cpu_row);
  lv_obj_align(cpu_sw, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_add_event_cb(cpu_sw, &SystemPanel::_handle_callback, LV_EVENT_VALUE_CHANGED, this);
  cpu_hint = SettingsUi::hint(left, "");
  lv_obj_add_flag(cpu_row, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(cpu_hint, LV_OBJ_FLAG_HIDDEN);

  logs_btn = SettingsUi::icon_button(right, &logs_img, "Logs", &SystemPanel::_handle_callback, this);
  restart_gui_btn = SettingsUi::icon_button(right, &refresh_img, "Restart GUI",
                                            &SystemPanel::_handle_callback, this);
  // Four full-width buttons, 34 px high, so the column ends above the Back
  // button and "Shut down" fits on one line (G9).
  reboot_btn = SettingsUi::icon_button(right, &refresh_img, "Reboot", &SystemPanel::_handle_callback, this);
  shutdown_btn = SettingsUi::icon_button(right, &power_img, "Shut down", &SystemPanel::_handle_callback, this);
  for (lv_obj_t *b : {logs_btn, restart_gui_btn, reboot_btn, shutdown_btn}) {
    lv_obj_set_height(b, 34);
  }
  SettingsUi::set_tone(shutdown_btn, SettingsUi::Tone::Danger);

  lv_obj_add_flag(back_btn.get_container(), LV_OBJ_FLAG_FLOATING);
  SettingsUi::place_back(back_btn.get_container());  // G94: one Back position
}

SystemPanel::~SystemPanel() {
  if (cont != NULL) {
    lv_obj_del(cont);
    cont = NULL;
  }
}

void SystemPanel::foreground() {
  lv_obj_move_foreground(cont);
}

// Every time the page comes on top (SettingsUi::on_shown).
void SystemPanel::shown() {
  refresh();
}

void SystemPanel::report_error(json &reply, const char *what) {
  auto err = jsonrpc_error_message(reply);
  if (err.empty()) {
    return;
  }
  spdlog::warn("system panel: {}: {}", what, err);
  std::lock_guard<std::mutex> lock(lv_lock);
  KUtils::notify_toast(std::string(what) + ": " + err, 5000);
}

// Called on the LVGL thread; replies arrive on the websocket thread.
void SystemPanel::refresh() {
  ws.send_jsonrpc(SYSTEM_INFO_METHOD, json::object(), [this](json &reply) {
    std::lock_guard<std::mutex> lock(lv_lock);
    show_info(reply);
  });
}

// LVGL lock held by the caller.
void SystemPanel::show_info(const json &reply) {
  auto info = system_info(reply);
  std::string text = info.text;
  auto nl = text.find('\n');
  text.insert(nl == std::string::npos ? text.size() : nl, "\nNebulaScreen " GS_VERSION);
  lv_label_set_text(info_label, text.c_str());
  if (info.storage_warning) {
    lv_obj_set_style_text_color(info_label, lv_palette_main(LV_PALETTE_ORANGE), 0);
  } else {
    lv_obj_remove_local_style_prop(info_label, LV_STYLE_TEXT_COLOR, 0);
  }
  cpu = cpu_speed(reply);
  show_cpu();
}

// LVGL lock held by the caller. The switch always shows the stored choice; a
// change only shows after the restart.
void SystemPanel::show_cpu() {
  if (!cpu.available) {
    lv_obj_add_flag(cpu_row, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(cpu_hint, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(cpu_row, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(cpu_hint, LV_OBJ_FLAG_HIDDEN);
  if (cpu.setting == 1200) {
    lv_obj_add_state(cpu_sw, LV_STATE_CHECKED);
  } else {
    lv_obj_clear_state(cpu_sw, LV_STATE_CHECKED);
  }
  lv_label_set_text(cpu_hint, cpu_speed_hint(cpu).c_str());
}

// LVGL thread. The switch snaps back at once; the change happens only when
// confirmed (and then restarts the printer).
void SystemPanel::cpu_switched() {
  int target = lv_obj_has_state(cpu_sw, LV_STATE_CHECKED) ? 1200 : 912;
  show_cpu();
  if (target == cpu.setting || SettingsUi::refuse_if_printing()) {
    return;
  }
  auto c = cpu_speed_confirm(target);
  SettingsUi::confirm(c.title.c_str(), c.text.c_str(), c.button.c_str(),
                      c.danger ? SettingsUi::Tone::Danger : SettingsUi::Tone::Normal,
                      [this, target]() { set_cpu_speed(target); });
}

// As the Reset page's slot switch: "Restarting..." only once NebulaOS has
// accepted; a refusal gets the refusal popup, any other error a notice
// (NebulaOS undoes the change itself when the reboot cannot be started).
void SystemPanel::set_cpu_speed(int mhz) {
  if (SettingsUi::refuse_if_printing()) {   // a print may have started meanwhile
    return;
  }
  ws.send_jsonrpc(CPU_SPEED_METHOD, json{{"mhz", mhz}}, [this, mhz](json &reply) {
    auto err = jsonrpc_error_message(reply);
    std::lock_guard<std::mutex> lock(lv_lock);
    if (err.empty()) {
      KUtils::notify_toast("Restarting at " + std::to_string(mhz) + " MHz...", 5000);
      return;
    }
    spdlog::warn("system panel: CPU speed {} failed: {}", mhz, err);
    if (SettingsUi::show_if_refused(reply)) {
      return;
    }
    auto pos = err.find(": ");
    std::string text = pos == std::string::npos ? err : err.substr(pos + 2);
    SettingsUi::notice("CPU speed: not changed", (text + "\n\nNothing was changed.").c_str());
  });
}

#ifdef SIMULATOR
void SystemPanel::sim_fill() {
  show_info(json::parse(R"({"result":{"build":{"available":true,"build_date":"2026-10-11T02:43:29Z",
    "firmware_head":"df415dc0000000000000000000000000000000000"},"slot":"B","hostname":"nebulaos",
    "kernel":{"release":"6.6.157-rt79"},"storage":{"free_bytes":1766465536,"total_bytes":6314295296,
    "read_only":false,"boot_check":{"result":"CLEAN"}},
    "cpu":{"setting":912,"running_mhz":912,"default":912,"choices":[912,1200]}}})"));
}

// The CPU speed question as a tap on the switch would show it.
void SystemPanel::sim_tap_cpu(bool on) {
  if (on) {
    lv_obj_add_state(cpu_sw, LV_STATE_CHECKED);
  } else {
    cpu.setting = 1200;
    lv_obj_clear_state(cpu_sw, LV_STATE_CHECKED);
  }
  cpu_switched();
}
#endif

void SystemPanel::restart_gui() {
  // Through Moonraker (GUI_BACKEND=MOONRAKER_ONLY): its supervisorctl shim runs
  // /etc/init.d/S58guppyscreen restart; NebulaOS allows the service in
  // moonraker.asvc. On success this process is stopped and restarted.
  json params = {{"service", nebulascreen::kService}};
  ws.send_jsonrpc("machine.services.restart", params, [this](json &reply) {
    report_error(reply, "Restart failed");
  });
}

void SystemPanel::confirm_power(bool reboot) {
  if (KUtils::is_printing()) {
    KUtils::notify_locked();
    return;
  }
  SettingsUi::confirm(
    reboot ? "Reboot" : "Shut down",
    reboot ? "Reboot the printer now?"
           : "Shut the printer down now?\n\nSwitch it off at the power switch afterwards.",
    reboot ? "Reboot" : "Shut down",
    reboot ? SettingsUi::Tone::Normal : SettingsUi::Tone::Danger,
    [this, reboot]() {
      // Re-check: a print may have started while the dialog was open.
      if (KUtils::is_printing()) {
        KUtils::notify_locked();
        return;
      }
      ws.send_jsonrpc(reboot ? "machine.reboot" : "machine.shutdown", json::object(),
        [this, reboot](json &reply) {
          report_error(reply, reboot ? "Reboot failed" : "Shutdown failed");
        });
      KUtils::notify_toast(reboot ? "Rebooting..." : "Shutting down...", 3000);
    });
}

void SystemPanel::handle_callback(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  lv_obj_t *obj = lv_event_get_current_target(e);

  if (code == LV_EVENT_VALUE_CHANGED && obj == cpu_sw) {
    cpu_switched();
    return;
  }
  if (code != LV_EVENT_CLICKED) {
    return;
  }
  if (obj == back_btn.get_container()) {
    lv_obj_move_background(cont);
  } else if (obj == logs_btn) {
    logs_panel.foreground();
  } else if (obj == report_btn) {
    report_panel.foreground();
  } else if (obj == storage_btn) {
    storage_panel.foreground();
  } else if (obj == restart_gui_btn) {
    restart_gui();
  } else if (obj == reboot_btn) {
    confirm_power(true);
  } else if (obj == shutdown_btn) {
    confirm_power(false);
  }
}
