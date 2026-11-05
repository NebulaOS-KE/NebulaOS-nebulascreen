#include "calibration_menu_panel.h"
#include "settings_ui.h"
#include "utils.h"
#include "state.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <experimental/filesystem>

namespace fs = std::experimental::filesystem;

LV_IMG_DECLARE(arrow_up);
LV_IMG_DECLARE(arrow_down);
LV_IMG_DECLARE(home_z);
LV_IMG_DECLARE(extrude_img);
LV_IMG_DECLARE(layers_img);
LV_IMG_DECLARE(inputshaper_img);
LV_IMG_DECLARE(skew_img);
LV_IMG_DECLARE(motor_img);
LV_IMG_DECLARE(bedmesh_img);
LV_IMG_DECLARE(load_cell_img);
LV_IMG_DECLARE(heater);

// Icons are shown at native size (46x46, same material_46 assets the Tune-tab
// tiles use) - no lv_img_set_zoom/LV_IMG_SIZE_MODE_REAL this time. That
// combination was tried first to shrink rows further, but produced a visible
// double-image ghosting artifact across every icon it touched in the sim -
// looked like an LVGL zoom/real-size-mode interaction bug, not per-icon
// artwork, so it's not worth the risk for a size-only win. Icon is nullptr
// for entries that don't need one (none currently, kept for flexibility).
//
// One row per calibration flow: optional numbered badge + icon + label + a
// small chevron chip, styled like macro_item.cpp's rows (thin bottom-border
// separator, transparent background, no per-row background bar) instead of a
// filled button - reads as a plain list, and the chip borrows macro_item's
// compact "Play" button look so the tap affordance still stands out. Number
// is nullptr for the unordered utility section.
static lv_obj_t *make_row(lv_obj_t *parent, const void *icon, const char *label,
                           lv_event_cb_t cb, void *user_data, const char *number = nullptr,
                           const char *sub = nullptr, lv_obj_t **sub_label = nullptr) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_radius(row, 0, 0);
  lv_obj_set_style_pad_all(row, 6, 0);
  lv_obj_set_style_pad_column(row, 8, 0);
  lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
  lv_obj_set_style_border_width(row, 1, 0);
  lv_obj_set_style_border_color(row, lv_palette_darken(LV_PALETTE_GREY, 3), 0);
  lv_obj_set_style_bg_color(row, lv_palette_lighten(LV_PALETTE_GREY, 1), 0);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);

  if (icon != nullptr) {
    lv_obj_t *img = lv_img_create(row);
    lv_img_set_src(img, icon);
  }

  if (number != nullptr) {
    // Between the 46px icon and the 14px row label in visual weight.
    // Plain lv_btn (non-clickable) so it picks up the theme's live
    // bg_color_primary automatically, instead of baking in a color snapshot
    // that goes stale on the next theme change.
    lv_obj_t *badge = lv_btn_create(row);
    lv_obj_set_size(badge, 26, 26);
    lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *num_lbl = lv_label_create(badge);
    lv_label_set_text(num_lbl, number);
    lv_obj_set_style_text_font(num_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(num_lbl, lv_color_white(), 0);
    lv_obj_center(num_lbl);
  }

  // G99 (Run 18): an optional grey second line under the label
  lv_obj_t *text_parent = row;
  if (sub != nullptr) {
    text_parent = lv_obj_create(row);
    lv_obj_set_size(text_parent, 10, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(text_parent, 1);
    lv_obj_set_style_pad_all(text_parent, 0, 0);
    lv_obj_set_style_pad_row(text_parent, 1, 0);
    lv_obj_set_style_border_width(text_parent, 0, 0);
    lv_obj_set_style_bg_opa(text_parent, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(text_parent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(text_parent, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(text_parent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_flex_flow(text_parent, LV_FLEX_FLOW_COLUMN);
  }
  lv_obj_t *lbl = lv_label_create(text_parent);
  lv_label_set_text(lbl, label);
  // Ellipsis, not wrap, if a label is ever too long for the row - a wrapped
  // 2-line label would make just that one row taller than the rest, breaking
  // the row-height consistency (matches macro_item.cpp's own long-name handling).
  lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lbl, lv_palette_darken(LV_PALETTE_GREY, 1), LV_STATE_DISABLED);
  if (sub != nullptr) {
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_t *sl = lv_label_create(text_parent);
    lv_obj_set_width(sl, LV_PCT(100));
    lv_label_set_text(sl, sub);
    lv_label_set_long_mode(sl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(sl, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(sl, lv_palette_main(LV_PALETTE_GREY), 0);
    if (sub_label != nullptr) *sub_label = sl;
  } else {
    lv_obj_set_flex_grow(lbl, 1);
  }

  // compact chevron "chip" - same visual weight as macro_item.cpp's Play
  // button, but purely decorative here (the whole row is one tap target).
  lv_obj_t *chip = lv_obj_create(row);
  lv_obj_set_size(chip, 22, 22);
  lv_obj_set_style_radius(chip, 4, 0);
  lv_obj_set_style_bg_color(chip, lv_palette_darken(LV_PALETTE_GREY, 3), 0);
  lv_obj_set_style_border_width(chip, 0, 0);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *chev = lv_label_create(chip);
  lv_label_set_text(chev, LV_SYMBOL_RIGHT);
  lv_obj_set_style_text_font(chev, &lv_font_montserrat_10, 0);
  lv_obj_center(chev);

  lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, user_data);
  return row;
}

static lv_obj_t *make_section_label(lv_obj_t *parent, const char *text) {
  lv_obj_t *lbl = lv_label_create(parent);
  lv_label_set_text(lbl, text);
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
  lv_obj_set_style_text_color(lbl, lv_palette_main(LV_PALETTE_GREY), 0);
  return lbl;
}

CalibrationMenuPanel::CalibrationMenuPanel(KWebSocketClient &websocket_client, std::mutex &l,
                                            BedMeshPanel &bedmesh,
                                            AxisTwistPanel &axis_twist, SkewCorrectionPanel &skew,
                                            TmcTunePanel &tmc_tune)
  : NotifyConsumer(l)
  , ws(websocket_client)
  , panel_cont(lv_obj_create(lv_scr_act()))
  , highlight_index(-1)
  , auto_calibrate_panel(websocket_client, l, CalFlow::AUTO_CALIBRATE)
  , esteps_panel(websocket_client, l, CalFlow::ESTEPS)
  , load_cell_panel(websocket_client, l, CalFlow::LOAD_CELL)
  , bed_tram_panel(websocket_client, l, CalFlow::BED_TRAM)
  , input_shaper_panel(websocket_client, l, CalFlow::INPUT_SHAPER)
  , pid_panel(websocket_client, l)
  , bedmesh_panel(bedmesh)
  , axis_twist_panel(axis_twist)
  , skew_correction_panel(skew)
  , tmc_tune_panel(tmc_tune)
  , tmc_tune_available(false)
{
  lv_obj_move_background(panel_cont);
  lv_obj_set_size(panel_cont, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(panel_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(panel_cont, 8, 0);
  // the nav column ends where the Back tile does (6 px from the edges)
  lv_obj_set_style_pad_right(panel_cont, 6, 0);
  lv_obj_set_style_pad_bottom(panel_cont, 6, 0);
  lv_obj_set_style_pad_row(panel_cont, 4, 0);
  lv_obj_set_style_border_width(panel_cont, 0, 0);
  // G94 (Run 18): the page title and the Back tile like every page. One grid
  // row below the title: the list on the left, Up/OK/Down on the right, the
  // Back tile under them in the bottom-right corner.
  static lv_coord_t panel_col_dsc[] = {LV_GRID_FR(1), 66, LV_GRID_TEMPLATE_LAST};
  static lv_coord_t panel_row_dsc[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  lv_obj_set_grid_dsc_array(panel_cont, panel_col_dsc, panel_row_dsc);

  SettingsUi::page_title(panel_cont, "Calibration");
  back_btn = SettingsUi::back_tile(panel_cont, &CalibrationMenuPanel::_handle_callback, this);

  list_cont = lv_obj_create(panel_cont);
  lv_obj_set_grid_cell(list_cont, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
  lv_obj_set_flex_flow(list_cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(list_cont, 2, 0);
  lv_obj_set_style_border_width(list_cont, 0, 0);
  lv_obj_set_style_pad_all(list_cont, 0, 0);
  lv_obj_set_style_pad_right(list_cont, 6, 0);
  // Six numbered rows + a divider + a utility row never fit a 480x272 screen
  // at once - scroll rather than cram, matching console_panel's list convention.
  lv_obj_add_flag(list_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(list_cont, LV_SCROLLBAR_MODE_AUTO);

  // G105 (Run 19): Tim's order and the status line under every row
  auto add = [this](const CalMenuEntry &e, const void *icon, const char *number) {
    lv_obj_t *sub = nullptr;
    lv_obj_t *row = make_row(list_cont, icon, e.title, &CalibrationMenuPanel::_handle_callback,
                             this, number, e.description, &sub);
    rows.push_back(row);
    status_labels.push_back(sub);
    entries.push_back(&e);
    return row;
  };
  const auto &order = cal_menu_in_order();
  const auto &other = cal_menu_other();
  make_section_label(list_cont, "IN ORDER");
  bed_tram_row    = add(order[0], &bedmesh_img,     "1");
  pid_row         = add(order[1], &heater,          "2");
  axis_twist_row  = add(order[2], &layers_img,      "3");
  wizard_row      = add(order[3], &home_z,          "4");
  inputshaper_row = add(order[4], &inputshaper_img, "5");
  esteps_row      = add(order[5], &extrude_img,     "6");
  skew_row        = add(order[6], &skew_img,        "7");

  make_section_label(list_cont, "OTHER");
  load_cell_row   = add(other[0], &load_cell_img,   nullptr);
  tmc_tune_row    = add(other[1], &motor_img,       nullptr);
  bedmesh_row     = add(other[2], &bedmesh_img,     nullptr);

  // Right-side nav column - same construction as macros_panel.cpp's nav_cont
  // (Up/OK/Down), above the Back tile (66 px + a gap).
  nav_cont = lv_obj_create(panel_cont);
  lv_obj_set_grid_cell(nav_cont, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 0, 1);
  lv_obj_set_style_pad_all(nav_cont, 0, 0);
  lv_obj_set_style_pad_bottom(nav_cont, 72, 0);
  lv_obj_set_style_border_width(nav_cont, 0, 0);
  lv_obj_clear_flag(nav_cont, LV_OBJ_FLAG_SCROLLABLE);

  // Grid again, not flex_grow, for the buttons themselves: flex_grow split
  // them unevenly even with matching style on all of them - an FR(1) grid
  // divides evenly, guaranteed, no grow-distribution ambiguity to debug further.
  static lv_coord_t nav_row_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static lv_coord_t nav_col_dsc[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  lv_obj_set_grid_dsc_array(nav_cont, nav_col_dsc, nav_row_dsc);
  lv_obj_set_style_pad_row(nav_cont, 4, 0);
  lv_obj_set_style_pad_column(nav_cont, 4, 0);

  auto style_nav_btn = [](lv_obj_t *btn, int row) {
    lv_obj_set_grid_cell(btn, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, row, 1);
    lv_obj_set_style_bg_color(btn, lv_palette_darken(LV_PALETTE_GREY, 2), LV_PART_MAIN);
  };

  up_btn = lv_btn_create(nav_cont);
  style_nav_btn(up_btn, 0);
  lv_obj_t *up_img = lv_img_create(up_btn);
  lv_img_set_src(up_img, &arrow_up);
  lv_obj_center(up_img);
  lv_obj_add_event_cb(up_btn, &CalibrationMenuPanel::_handle_nav, LV_EVENT_CLICKED, this);

  ok_btn = lv_btn_create(nav_cont);
  style_nav_btn(ok_btn, 1);
  lv_obj_t *ok_lbl = lv_label_create(ok_btn);
  lv_label_set_text(ok_lbl, LV_SYMBOL_OK);
  lv_obj_set_style_text_font(ok_lbl, &lv_font_montserrat_20, LV_PART_MAIN);
  lv_obj_center(ok_lbl);
  lv_obj_add_event_cb(ok_btn, &CalibrationMenuPanel::_handle_nav, LV_EVENT_CLICKED, this);

  down_btn = lv_btn_create(nav_cont);
  style_nav_btn(down_btn, 2);
  lv_obj_t *down_img = lv_img_create(down_btn);
  lv_img_set_src(down_img, &arrow_down);
  lv_obj_center(down_img);
  lv_obj_add_event_cb(down_btn, &CalibrationMenuPanel::_handle_nav, LV_EVENT_CLICKED, this);
  lv_obj_move_foreground(back_btn);   // above the nav column's background

  ws.register_notify_update(this);
}

CalibrationMenuPanel::~CalibrationMenuPanel() {
  ws.unregister_notify_update(this);
  if (panel_cont != NULL) {
    lv_obj_del(panel_cont);
    panel_cont = NULL;
  }
}

void CalibrationMenuPanel::init(json &j) {
  State *s = State::get_instance();
  auto kp = s->get_data("/printer_info/klipper_path"_json_pointer);
#ifdef SIMULATOR
  // GUPPY_SIM_KLIPPER_PATH: where the simulator finds klippy/extras (the
  // printer's klipper_path is /opt/klipper, which the PC does not have).
  if (const char *skp = getenv("GUPPY_SIM_KLIPPER_PATH")) kp = std::string(skp);
#endif
  if (!kp.is_null()) {
    auto p = fs::path(kp.template get<std::string>()) / "klippy/extras/motor_database.cfg";
    if (fs::exists(p)) {
      tmc_tune_available = true;
      tmc_tune_panel.init(j, p);
    } else {
      tmc_tune_available = false;
    }
  }

  if (!tmc_tune_available) {
    lv_obj_add_state(tmc_tune_row, LV_STATE_DISABLED);
  }

}

void CalibrationMenuPanel::refresh_status() {
  auto status = State::get_instance()->get_data("/printer_state/nebulaos_calibration"_json_pointer);
  const json &history = status.is_object() && status.contains("history") ? status["history"] : json();
  for (size_t i = 0; i < rows.size() && i < status_labels.size(); i++) {
    if (status_labels[i] == nullptr) continue;
    CalRowStatus st = cal_row_status(history, *entries[i]);
    lv_label_set_text(status_labels[i], st.text.c_str());
    lv_color_t c = st.state == CalRowState::DONE ? lv_palette_lighten(LV_PALETTE_GREEN, 1)
      : st.state == CalRowState::REDO ? lv_palette_main(LV_PALETTE_ORANGE)
      : lv_palette_main(LV_PALETTE_GREY);
    lv_obj_set_style_text_color(status_labels[i], c, 0);
    // "Redo" stands out: a left accent bar on the row
    lv_obj_set_style_border_side(rows[i], st.state == CalRowState::REDO
      ? (lv_border_side_t)(LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_LEFT) : LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(rows[i], st.state == CalRowState::REDO
      ? lv_palette_main(LV_PALETTE_ORANGE) : lv_palette_darken(LV_PALETTE_GREY, 3), 0);
    lv_obj_set_style_border_width(rows[i], st.state == CalRowState::REDO ? 3 : 1, 0);
  }
}

void CalibrationMenuPanel::consume(json &j) {
  const json &n = j;
  if (!n.contains("/params/0/nebulaos_calibration/history"_json_pointer)) return;
  std::lock_guard<std::mutex> lock(lv_lock);
  refresh_status();
}

void CalibrationMenuPanel::foreground() {
  refresh_status();
  lv_obj_move_foreground(panel_cont);
  set_highlight(0);
}

void CalibrationMenuPanel::set_highlight(int idx) {
  if (idx < 0 || idx >= (int)rows.size()) {
    return;
  }
  if (highlight_index >= 0 && highlight_index < (int)rows.size()) {
    lv_obj_set_style_bg_opa(rows[highlight_index], LV_OPA_TRANSP, 0);
  }
  highlight_index = idx;
  lv_obj_set_style_bg_opa(rows[highlight_index], LV_OPA_30, 0);
  lv_obj_scroll_to_view(rows[highlight_index], LV_ANIM_ON);
}

void CalibrationMenuPanel::move_highlight(int delta) {
  if (rows.empty()) {
    return;
  }
  int idx = highlight_index < 0 ? 0 : highlight_index + delta;
  if (idx < 0) {
    idx = 0;
  } else if (idx >= (int)rows.size()) {
    idx = (int)rows.size() - 1;
  }
  set_highlight(idx);
}

void CalibrationMenuPanel::handle_nav(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  lv_obj_t *target = lv_event_get_target(e);

  if (target == up_btn) {
    move_highlight(-1);
  } else if (target == down_btn) {
    move_highlight(1);
  } else if (target == ok_btn) {
    if (highlight_index >= 0 && highlight_index < (int)rows.size()) {
      activate_row(rows[highlight_index]);
    }
  }
}

void CalibrationMenuPanel::handle_callback(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  lv_obj_t *btn = lv_event_get_current_target(e);

  if (btn == back_btn) {
    lv_obj_move_background(panel_cont);
    return;
  }

  activate_row(btn);
}

void CalibrationMenuPanel::activate_row(lv_obj_t *row) {
  if (row == axis_twist_row) {
    // Detect via the config section: the v0.12.0 module has no get_status, so
    // it never shows up as a live printer object - only configfile.settings.
    if (!AxisTwistPanel::is_enabled()) {
      KUtils::notify_toast(
        "Axis Twist Compensation isn't enabled.\n"
        "Add [axis_twist_compensation] to printer.cfg.",
        4000);
      return;
    }
    // Calibration probes the bed; never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    axis_twist_panel.foreground();
    return;
  }

  if (row == pid_row) {
    // Heats; never mid-print (the page checks again on Start).
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    pid_panel.foreground();
    return;
  }

  if (row == bed_tram_row) {
    // G89: its own page like the other guided flows; Start asks before the
    // printer homes and probes. Never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    bed_tram_panel.foreground();
    return;
  }

  if (row == wizard_row) {
    // The wizard inside probes the bed and ends in a SAVE_CONFIG restart;
    // never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    auto_calibrate_panel.foreground();
    return;
  }

  if (row == inputshaper_row) {
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    input_shaper_panel.foreground();
    return;
  }

  if (row == load_cell_row) {
    // No motion or heat, but it ends in a SAVE_CONFIG restart; never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    load_cell_panel.foreground();
    return;
  }

  if (row == esteps_row) {
    // Heats the hotend and extrudes; never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    esteps_panel.foreground();
    return;
  }

  if (row == skew_row) {
    // Detect via the config section (no get_status), like Axis Twist.
    if (!SkewCorrectionPanel::is_enabled()) {
      KUtils::notify_toast(
        "Skew correction isn't enabled.\n"
        "Add [skew_correction] to printer.cfg.",
        4000);
      return;
    }
    // Apply & Save runs SAVE_CONFIG (restarts Klipper); never mid-print.
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    skew_correction_panel.foreground();
    return;
  }

  if (row == tmc_tune_row) {
    if (!tmc_tune_available) return;  // row is LV_STATE_DISABLED, shouldn't fire, belt-and-suspenders
    if (KUtils::is_printing()) { KUtils::notify_locked(); return; }
    tmc_tune_panel.foreground();
    return;
  }

  if (row == bedmesh_row) {
    // Viewing the mesh mid-print is fine; the mutating actions (Calibrate /
    // Clear / Save) are blocked inside the panel itself.
    bedmesh_panel.foreground();
    return;
  }
}
