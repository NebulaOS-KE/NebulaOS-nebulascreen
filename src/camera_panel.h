#ifndef __CAMERA_PANEL_H__
#define __CAMERA_PANEL_H__

#include "websocket_client.h"
#include "lvgl/lvgl.h"

#include <map>
#include <mutex>
#include <string>

// Settings > Display > Camera (G121, Run 22): the Creality Nebula Camera's
// controls - night mode, anti-flicker, white balance, exposure (one-way to
// manual), brightness/contrast/saturation/sharpness/zoom, Defaults, Reset
// camera, firmware version. NebulaOS saves them and applies them again each
// time the camera appears (nebulaos_camera.h). Flip stays in Mainsail.
class CameraPanel {
 public:
  CameraPanel(KWebSocketClient &ws, std::mutex &lock);
  ~CameraPanel();

  void foreground();
#ifdef SIMULATOR
  void sim_fill();
  void sim_edit();
  void sim_back() { lv_event_send(back_tile, LV_EVENT_CLICKED, NULL); }
  void sim_manual_exposure() {   // the question only: the handler resets the choice until confirmed
    lv_dropdown_set_selected(exposure_dd, 1); lv_event_send(exposure_dd, LV_EVENT_VALUE_CHANGED, NULL); }
  void sim_defaults() { lv_event_send(defaults_btn, LV_EVENT_CLICKED, NULL); }  // confirmation only
  void sim_restart() { lv_event_send(reset_btn, LV_EVENT_CLICKED, NULL); }     // confirmation only
#endif

  static void _handle_callback(lv_event_t *e) {
    ((CameraPanel *)e->user_data)->handle_callback(e);
  }

 private:
  void shown();
  void show(const json &status_reply);
  void handle_callback(lv_event_t *e);
  void change(const json &changes);
  void save();
  void show_pending();
  void after(const json &reply);
  void set_slider(const std::string &key, int value);
  void update_visibility();

  KWebSocketClient &ws;
  std::mutex &lv_lock;
  json config;
  json pending = json::object();   // changed on the page, not saved yet
  bool loading = false;

  lv_obj_t *body;   // set by SettingsUi::page() while cont is built
  lv_obj_t *cont;
  lv_obj_t *ir_dd;
  lv_obj_t *flicker_dd;
  lv_obj_t *wb_dd;
  lv_obj_t *exposure_dd;
  lv_obj_t *save_btn;
  lv_obj_t *defaults_btn;
  lv_obj_t *reset_btn;
  lv_obj_t *info;
  std::map<std::string, lv_obj_t *> sliders;
  std::map<std::string, lv_obj_t *> slider_rows;
  std::map<std::string, lv_obj_t *> slider_values;
  lv_obj_t *back_tile;
};

#endif // __CAMERA_PANEL_H__
