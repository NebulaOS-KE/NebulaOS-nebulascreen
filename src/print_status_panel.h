#ifndef __PRINT_STATUS_PANEL_H__
#define __PRINT_STATUS_PANEL_H__

#include "print_start.h"
#include <chrono>
#include "websocket_client.h"
#include "notify_consumer.h"
#include "button_container.h"
#include "image_label.h"
#include "finetune_panel.h"
#include "zoffset_panel.h"
#include "exclude_object_panel.h"
#include "mini_print_status.h"
#include "print_estimate.h"
#include "lvgl/lvgl.h"

#include <mutex>
#include <ctime>
#include <map>

class PrintStatusPanel : public NotifyConsumer {
 public:
  /* PrintStatusPanel(KWebSocketClient &ws, std::mutex &lock, json &j); */
  PrintStatusPanel(KWebSocketClient &ws, std::mutex &lock, lv_obj_t *mini_parent);
  ~PrintStatusPanel();

  void init(json &fans);
  void reset();
  void populate();
  void foreground();
  void background();

  void handle_metadata(const std::string &gcode_file, json &j);
  void handle_callback(lv_event_t *event);

  static void _handle_callback(lv_event_t *event) {
    PrintStatusPanel *panel = (PrintStatusPanel*)event->user_data;
    panel->handle_callback(event);
  };

  void consume(json &j);
  void show_completion(const std::string &state);  // print finished -> result + stats + Done
  void update_time_progress();
  void update_flow_rate(double filament_used);
  void update_layers(json &info);
  int max_layer(json &info);
  int current_layer(json &info);

  FineTunePanel &get_finetune_panel();
  ZOffsetPanel &get_zoffset_panel();
  // The floating print overlay container, so the home panel can position it
  // relative to its button cluster.
  lv_obj_t *get_mini_container() { return mini_print_status.get_container(); }
  // The tiny "Paused" chip, so the home panel can park it in a corner clear of
  // the Homing/Extrude buttons.
  lv_obj_t *get_mini_chip() { return mini_print_status.get_chip(); }

#ifdef SIMULATOR
  void sim_click_pause() { lv_event_send(pause_btn.get_container(), LV_EVENT_CLICKED, NULL); }
  void sim_click_cancel() { lv_event_send(cancel_btn.get_container(), LV_EVENT_CLICKED, NULL); }  // the dialog only
  // Populate fake print state (filename, progress, elapsed) so the panel can be
  // visually verified without a Moonraker connection.
  void sim_setup_mock_data();
  void sim_thumb();
  ExcludeObjectPanel &sim_exclude() { return exclude_object_panel; }
#endif

 private:
  KWebSocketClient &ws;
  FineTunePanel finetune_panel;
  ZOffsetPanel zoffset_panel;
  ExcludeObjectPanel exclude_object_panel;
  MiniPrintStatus mini_print_status;
  lv_obj_t *status_cont;
  lv_obj_t *buttons_cont;
  ButtonContainer finetune_btn;
  ButtonContainer objects_btn;
  ButtonContainer pause_btn;
  ButtonContainer resume_btn;
  ButtonContainer cancel_btn;
  ButtonContainer emergency_btn;
  ButtonContainer back_btn;
  lv_obj_t *thumbnail_cont;
  lv_obj_t *filename_label;
  lv_obj_t *thumbnail;
  lv_obj_t *pbar_cont;
  lv_obj_t *progress_bar;
  lv_obj_t *progress_label;
  lv_obj_t *detail_cont;

  // completion overlay (shown when a print finishes, instead of auto-dismissing)
  lv_obj_t *complete_cont;
  lv_obj_t *complete_title;
  lv_obj_t *complete_file;
  lv_obj_t *complete_stats;
  lv_obj_t *complete_done_btn;

  ImageLabel extruder_temp;
  ImageLabel bed_temp;
  ImageLabel chamber_temp;
  ImageLabel print_speed;
  ImageLabel z_offset;
  ImageLabel flow_rate;
  ImageLabel layers;
  ImageLabel fan0;
  ImageLabel elapsed;
  /* ImageLabel fan1; */
  ImageLabel time_left;
  /* ImageLabel fan2; */

  // Run 21 (Tim): progress and time left exactly like Mainsail - the inputs
  // Mainsail's getters read (kept from the status deltas: this panel sees a
  // notification before State does) and Mainsail's own settings (Moonraker
  // database, namespace "mainsail", key "general"). See print_estimate.h.
  PrintEstimateInput est_in;
  PrintEstimateSettings est_settings;
  void absorb_estimate_fields(const json &status);
  void fetch_estimate_settings();
  void update_progress_display();
  // Tracks the previous /printer_state/print_stats/state so we can dismiss the
  // panel only when we transition out of an active print (#94).
  std::string last_print_state;

  // G112 (2026-10-31): the step list while START_PRINT runs (print_start.h).
  void update_start();
  lv_obj_t *start_label = NULL;
  // Run 23 (Tim): the preview is sized by fit_thumbnail() to the room left in
  // the column - above the step list while START_PRINT runs if it fits, full
  // size again when the start is done.
  void fit_thumbnail();
  uint32_t thumb_w = 0;
  uint32_t thumb_h = 0;
  StartInput start_in;
  std::chrono::steady_clock::time_point soak_seen;
  bool pause_requested = false;

  // flow rate
  std::time_t flow_ts;
  double last_filament_used;
  double filament_diameter;
  double flow;
  int extruder_target;
  int heater_bed_target;
  int chamber_target;
  json current_file;

  std::map<std::string, int> fan_speeds;
};

#endif // __PRINT_STATUS_PANEL_H__
