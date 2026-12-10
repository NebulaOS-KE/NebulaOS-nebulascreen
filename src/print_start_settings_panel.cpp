#include "print_start_settings_panel.h"
#include "print_start_settings.h"
#include "nebulaos_display.h"
#include "settings_ui.h"
#include "state.h"
#include "utils.h"
#include "spdlog/spdlog.h"

// #37 (2026-12-07): see print_start_settings_panel.h.
//
// This file may be distributed under the terms of the GNU GPLv3 license.

LV_IMG_DECLARE(back);

PrintStartSettingsPanel::PrintStartSettingsPanel(KWebSocketClient &c, std::mutex &lock)
  : NotifyConsumer(lock)
  , ws(c)
  , cont(SettingsUi::page("Print start", &body))
  , back_btn(cont, &back, "Back", &PrintStartSettingsPanel::_handle_callback, this)
{
  // One column, clear of the Back tile in the bottom-right corner.
  lv_obj_t *col = SettingsUi::column(body, 74);
  bool first = true;
  for (auto &s : print_start_switches()) {
    std::vector<lv_obj_t *> own;
    if (!first) {
      SettingsUi::divider(col);
      own.push_back(lv_obj_get_child(col, -1));
    }
    first = false;
    lv_obj_t *r = SettingsUi::row(col, s.title);
    own.push_back(r);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_state(sw, LV_STATE_DISABLED);   // until Klipper's value is known
    lv_obj_add_event_cb(sw, &PrintStartSettingsPanel::_handle_callback,
                        LV_EVENT_VALUE_CHANGED, this);
    switches.push_back(sw);
    own.push_back(SettingsUi::hint(col, s.hint));
    parts.push_back(own);
  }
  SettingsUi::divider(col);
  SettingsUi::hint(col, "The same switches as in Mainsail. Changes apply from the next print. "
                        "The slicer can override them for one print: BED_SOAK=1/0, "
                        "PRECISE_MESH=1/0.");

  SettingsUi::on_shown(cont, [this]() {
    refresh(stored_state());
  });
  lv_obj_add_flag(back_btn.get_container(), LV_OBJ_FLAG_FLOATING);
  SettingsUi::place_back(back_btn.get_container());  // G94: one Back position
  ws.register_notify_update(this);
}

PrintStartSettingsPanel::~PrintStartSettingsPanel() {
  ws.unregister_notify_update(this);
  if (cont != NULL) {
    lv_obj_del(cont);
    cont = NULL;
  }
}

void PrintStartSettingsPanel::foreground() {
  lv_obj_move_foreground(cont);
}

// Websocket thread: a switch flipped in Mainsail (or by START_PRINT's
// callers), or Klipper changing state, shows here at once. The update is laid
// over the stored state, whichever consumer saw it first.
void PrintStartSettingsPanel::consume(json &j) {
  static const auto params0 = "/params/0"_json_pointer;
  if (!j.contains(params0) || !j[params0].is_object()) {
    return;
  }
  const json &upd = j[params0];
  bool relevant = upd.contains("webhooks");
  for (auto &s : print_start_switches()) {
    relevant = relevant || upd.contains(std::string("output_pin ") + s.pin);
  }
  if (!relevant) {
    return;
  }
  json ps = stored_state();
  if (!ps.is_object()) {
    ps = json::object();
  }
  ps.merge_patch(upd);
  std::lock_guard<std::mutex> lock(lv_lock);
  refresh(ps);
}

json PrintStartSettingsPanel::stored_state() {
#ifdef SIMULATOR
  if (!sim_override.is_null()) {
    return sim_override;
  }
#endif
  return State::get_instance()->get_data("/printer_state"_json_pointer);
}

// LVGL thread, lock held.
void PrintStartSettingsPanel::refresh(const json &printer_state) {
  auto &defs = print_start_switches();
  for (size_t i = 0; i < defs.size() && i < switches.size(); i++) {
    PrintStartSwitchView v = print_start_switch_view(printer_state, defs[i].pin);
    if (v.on) {
      lv_obj_add_state(switches[i], LV_STATE_CHECKED);
    } else {
      lv_obj_clear_state(switches[i], LV_STATE_CHECKED);
    }
    // 1.0.6: a switch the firmware does not have (precise mesh on 1.0.5)
    // is hidden, not shown greyed out.
    for (lv_obj_t *o : parts[i]) {
      if (v.absent) {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
      }
    }
    if (v.present && v.enabled) {
      lv_obj_clear_state(switches[i], LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(switches[i], LV_STATE_DISABLED);
    }
  }
}

#ifdef SIMULATOR
void PrintStartSettingsPanel::sim_state(const json &printer_state) {
  sim_override = printer_state;
  foreground();
  refresh(printer_state);
}
#endif

void PrintStartSettingsPanel::handle_callback(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  lv_obj_t *obj = lv_event_get_current_target(e);

  if (code == LV_EVENT_CLICKED && obj == back_btn.get_container()) {
    lv_obj_move_background(cont);
    return;
  }
  if (code != LV_EVENT_VALUE_CHANGED) {
    return;
  }
  auto &defs = print_start_switches();
  for (size_t i = 0; i < defs.size() && i < switches.size(); i++) {
    if (obj != switches[i]) {
      continue;
    }
    std::string pin = defs[i].pin;
    bool on = lv_obj_has_state(obj, LV_STATE_CHECKED);
    std::string gcode = print_start_set_pin(pin, on);
    spdlog::info("print start setting: {}", gcode);
    ws.gcode_script(gcode, [this, pin](json &reply) {
      if (!reply.contains("error")) {
        return;
      }
      // Not set (Klipper busy or restarting): show Klipper's real value again.
      std::lock_guard<std::mutex> lock(lv_lock);
      KUtils::notify_toast("Could not change the setting: " + jsonrpc_error_message(reply), 5000);
      refresh(stored_state());
    });
    return;
  }
}
