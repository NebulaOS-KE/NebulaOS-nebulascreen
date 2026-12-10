#include "nebulaos_system.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

const char *const SYSTEM_INFO_METHOD = "machine.nebulaos.info";
const char *const BOOT_DISPLAY_STATUS_METHOD = "machine.nebulaos.boot_display.status";
const char *const BOOT_DISPLAY_MODE_METHOD = "machine.nebulaos.boot_display.mode";
const char *const BOOT_DISPLAY_IMAGE_METHOD = "machine.nebulaos.boot_display.image";
const char *const BOOT_DISPLAY_RESET_METHOD = "machine.nebulaos.boot_display.reset_image";
const char *const BOOT_DISPLAY_RESTORE_METHOD = "machine.nebulaos.boot_display.restore_original_logo";
const char *const LOGS_STATUS_METHOD = "machine.nebulaos.logs.status";
const char *const LOGS_LEVEL_METHOD = "machine.nebulaos.logs.level";
const char *const LOGS_SAVE_METHOD = "machine.nebulaos.logs.save";
const char *const ACK_NOTICE_METHOD = "machine.nebulaos.system.ack_notice";
const char *const REPORT_ISSUES_URL = "https://github.com/NebulaOS-KE/NebulaOS/issues";
const char *const STORAGE_METHOD = "machine.nebulaos.storage";
const char *const CLEANUP_PLAN_METHOD = "machine.nebulaos.cleanup.plan";
const char *const CLEANUP_CREALITY_METHOD = "machine.nebulaos.cleanup.creality";
const char *const FREE_SPACE_PLAN_METHOD = "machine.nebulaos.cleanup.nebulaos.plan";
const char *const FREE_SPACE_METHOD = "machine.nebulaos.cleanup.nebulaos";
const char *const STATS_METHOD = "machine.nebulaos.stats";
// what fits above Back on the 480x272 panel, two lines each
static const int STATS_RECENT_SHOWN = 4;
const char *const LOG_LEVEL_OPTIONS = "Info\nWarning\nDebug\nVerbose";
const char *const BOOT_DISPLAY_IMAGES_METHOD = "machine.nebulaos.boot_display.images";
const char *const BOOT_DISPLAY_PREVIEW_METHOD = "machine.nebulaos.boot_display.preview";
const char *const BOOT_DISPLAY_IMPORT_METHOD = "machine.nebulaos.boot_display.import_usb";
const char *const BOOT_DISPLAY_DELETE_METHOD = "machine.nebulaos.boot_display.delete_image";
const char *const CLEAN_RESET_METHOD = "machine.nebulaos.system.clean_reset";
const char *const SWAP_SLOT_METHOD = "machine.nebulaos.system.swap_slot";
const char *const ACK_CLEAN_RESET_METHOD = "machine.nebulaos.system.ack_clean_reset";
const char *const CPU_SPEED_METHOD = "machine.nebulaos.system.cpu_speed";
const char *const AFTER_RESET_TITLE = "NebulaOS was reset";
const char *const AFTER_RESET_TEXT =
  "Everything is back to how NebulaOS ships it, including Wi-Fi.\n\n"
  "Connect to Wi-Fi under Settings > Connections > Wi-Fi networks.";
// Console was removed (D10): NebulaOS reads a saved "console" as logo.


static const json &result_of(const json &reply) {
  static const json empty = json::object();
  if (reply.is_object() && reply.contains("result") && reply["result"].is_object()) {
    return reply["result"];
  }
  return empty;
}

static std::string str_at(const json &j, const json::json_pointer &p) {
  if (j.contains(p) && j[p].is_string()) {
    return j[p].template get<std::string>();
  }
  return "";
}

std::string human_bytes(double bytes) {
  char buf[32];
  if (!std::isfinite(bytes) || bytes < 0) bytes = 0;
  if (bytes >= 1e9) {
    std::snprintf(buf, sizeof(buf), "%.1f GB", bytes / 1e9);
  } else {
    std::snprintf(buf, sizeof(buf), "%.0f MB", bytes / 1e6);
  }
  return buf;
}

SystemInfo system_info(const json &reply) {
  SystemInfo s;
  const json &r = result_of(reply);
  if (r.empty()) {
    s.text = "System information unavailable.";
    return s;
  }
  s.ok = true;
  std::string head = str_at(r, "/build/firmware_head"_json_pointer);
  std::string date = str_at(r, "/build/build_date"_json_pointer);
  std::string kernel = str_at(r, "/kernel/release"_json_pointer);
  std::string host = str_at(r, "/hostname"_json_pointer);
  std::string version = str_at(r, "/build/nebulaos_version"_json_pointer);
  std::string build = head.size() >= 7 ? head.substr(0, 7) : (head.empty() ? "unknown" : head);
  std::string text;
  if (!version.empty()) {
    // G81: the release version, then the build it came from.
    text = "NebulaOS v" + version + "  (" + build;
    if (!date.empty()) text += ", " + date.substr(0, 10);
    text += ")";
  } else {
    // An image from before G81 has no version: the build alone.
    text = "NebulaOS " + build;
    if (!date.empty()) text += "  (" + date.substr(0, 10) + ")";
  }
  std::string slot = str_at(r, "/slot"_json_pointer);
  if (!slot.empty()) text += ", slot " + slot;
  if (!kernel.empty()) text += "\nKernel " + kernel;
  if (!host.empty()) text += "\nHostname " + host + " (" + host + ".local)";

  const json &st = r.contains("storage") && r["storage"].is_object() ? r["storage"] : json::object();
  double free_b = st.contains("free_bytes") && st["free_bytes"].is_number() ? st["free_bytes"].template get<double>() : -1;
  double total_b = st.contains("total_bytes") && st["total_bytes"].is_number() ? st["total_bytes"].template get<double>() : -1;
  if (free_b >= 0 && total_b > 0) {
    text += "\nStorage " + human_bytes(free_b) + " free of " + human_bytes(total_b);
  }
  bool read_only = st.contains("read_only") && st["read_only"].is_boolean() && st["read_only"].template get<bool>();
  std::string check = str_at(st, "/boot_check/result"_json_pointer);
  if (read_only) {
    s.storage_warning = true;
    text += "\nWARNING: storage is read-only - settings and uploads cannot be saved.";
  } else if (check == "UNREPAIRED" || check == "CHECK_FAILED" || check == "TIMEOUT") {
    s.storage_warning = true;
    text += "\nWARNING: storage check at boot: " + check + ".";
  }
  s.text = text;
  return s;
}

bool after_clean_reset(const json &info_reply) {
  return !str_at(result_of(info_reply), "/after_clean_reset"_json_pointer).empty();
}

static bool image_name(const std::string &path) {
  std::string lower = path;
  std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
  auto ends = [&lower](const char *suffix) {
    std::string s(suffix);
    return lower.size() > s.size() && lower.compare(lower.size() - s.size(), s.size(), s) == 0;
  };
  return path.find('/') == std::string::npos && (ends(".png") || ends(".bmp") ||
                                                  ends(".jpg") || ends(".jpeg"));
}

static std::vector<std::string> paths_of(const json &files_reply) {
  std::vector<std::string> out;
  if (!files_reply.is_object() || !files_reply.contains("result") || !files_reply["result"].is_array()) {
    return out;
  }
  for (const auto &f : files_reply["result"]) {
    if (f.is_object() && f.contains("path") && f["path"].is_string()) {
      out.push_back(f["path"].template get<std::string>());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<std::string> boot_images(const json &files_reply) {
  std::vector<std::string> out;
  for (const auto &p : paths_of(files_reply)) {
    if (image_name(p)) out.push_back(p);
  }
  return out;
}

std::string boot_image_options(const std::vector<std::string> &images) {
  std::string out = "NebulaOS";
  for (const auto &i : images) out += "\n" + i;
  return out;
}

int boot_image_index(const json &status_reply, const std::vector<std::string> &images) {
  std::string image = str_at(result_of(status_reply), "/config/image"_json_pointer);
  for (size_t i = 0; i < images.size(); ++i) {
    if (images[i] == image) return (int)i + 1;
  }
  return 0;
}

std::vector<std::string> log_files(const json &files_reply) {
  std::vector<std::string> out;
  for (const auto &p : paths_of(files_reply)) {
    if (p.find('/') != std::string::npos) continue;
    auto pos = p.find(".log");
    if (pos == std::string::npos) continue;
    std::string rest = p.substr(pos + 4);
    bool rotated = rest.empty() || (rest[0] == '.' && rest.size() > 1
      && std::all_of(rest.begin() + 1, rest.end(), ::isdigit));
    if (rotated) out.push_back(p);
  }
  return out;
}

bool files_list_read(const json &files_reply) {
  return files_reply.is_object() && files_reply.contains("result")
    && files_reply["result"].is_array();
}

std::string tail_text(const std::string &content, size_t max_bytes) {
  if (content.size() <= max_bytes) return content;
  size_t start = content.size() - max_bytes;
  size_t nl = content.find('\n', start);
  if (nl != std::string::npos && nl + 1 < content.size()) start = nl + 1;
  return content.substr(start);
}

std::string wifi_log_lines(const std::string &system_log) {
  std::string out;
  size_t pos = 0;
  while (pos < system_log.size()) {
    size_t nl = system_log.find('\n', pos);
    size_t end = nl == std::string::npos ? system_log.size() : nl;
    std::string line = system_log.substr(pos, end - pos);
    pos = end + 1;
    bool wifi = line.find("wpa_supplicant") != std::string::npos
      || line.find("udhcpc") != std::string::npos
      || (line.find("nebulaos-osconfig") != std::string::npos
          && (line.find(": wifi ") != std::string::npos || line.find(": network ") != std::string::npos));
    if (!wifi) continue;
    std::string lower = line;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.find("psk") != std::string::npos || lower.find("passw") != std::string::npos) continue;
    out += line + "\n";
  }
  return out;
}

PowerOnView power_on_view(const json &status_reply) {
  PowerOnView v;
  const json &r = result_of(status_reply);
  if (!r.contains("power_on") || !r["power_on"].is_object()) {
    v.text = "Power-on logo: unknown";
    return v;
  }
  const json &p = r["power_on"];
  std::string slot = str_at(p, "/slot"_json_pointer);
  std::string logo = str_at(p, "/logo"_json_pointer);
  bool writable = p.contains("writable") && p["writable"].is_boolean() && p["writable"].get<bool>();
  bool original = p.contains("original_available") && p["original_available"].is_boolean()
                  && p["original_available"].get<bool>();
  std::string what = logo == "nebulaos" ? "NebulaOS" : logo == "original" ? "original"
                   : logo == "custom" ? "your image" : "unknown";
  v.text = "Power-on logo" + (slot.empty() ? std::string("") : " (slot " + slot + ")") + ": " + what;
  if (!writable) {
    std::string why = str_at(p, "/reason"_json_pointer);
    v.text += "\nCannot be changed here" + (why.empty() ? std::string(".") : ": " + why + ".");
    return v;
  }
  v.can_set_nebulaos = logo != "nebulaos";
  v.can_restore = original && logo != "original";
  return v;
}

std::string power_on_result(const json &reply) {
  std::string err;
  if (reply.is_object() && reply.contains("error")) {
    const json &e = reply["error"];
    err = e.is_object() && e.contains("message") && e["message"].is_string()
      ? e["message"].get<std::string>() : e.dump();
  }
  if (!err.empty()) return "Power-on logo not changed: " + err;
  const json &r = result_of(reply);
  const json &p = r.contains("power_on") && r["power_on"].is_object() ? r["power_on"] : r;
  std::string res = str_at(p, "/result"_json_pointer);
  if (res == "WRITTEN" || res == "UNCHANGED") return "";
  // Run 10 test: an import or a delete changes neither logo - no power-on
  // message for those (it said "the boot screen changed ..." after Add from USB).
  if (!r.contains("power_on") && res != "FAILED") return "";
  std::string msg = str_at(p, "/message"_json_pointer);
  return "The boot screen changed, but the power-on logo did not" +
         (msg.empty() ? std::string(".") : ": " + msg + ".");
}

std::string updates_os_note(const std::string &system_info_text) {
  std::string first = system_info_text.substr(0, system_info_text.find('\n'));
  std::string build, date;
  if (first.rfind("NebulaOS ", 0) == 0) {
    build = first.substr(9, first.find(' ', 9) == std::string::npos ? std::string::npos
                                                                     : first.find(' ', 9) - 9);
    auto open = first.find('('), close = first.find(')');
    if (open != std::string::npos && close != std::string::npos && close > open) {
      date = first.substr(open + 1, close - open - 1);
    }
  }
  // 1.0.6 (#27, WizardKnight): an instruction, not "is updated in" (read as
  // if it had already happened right after Update all).
  std::string text = "Update all apps updates only the apps in this list.\n"
                     "To update NebulaOS itself";
  if (!build.empty() && build[0] == 'v') {
    // "NebulaOS v0.9.0  (93d55f9, 2026-10-18)"
    text += " (" + build + (date.empty() ? "" : ", build " + date) + ")";
  } else if (!build.empty() && build != "unknown") {
    text += " (build " + build + (date.empty() ? "" : ", " + date) + ")";
  }
  return text + ", tap System image.";
}

std::string boot_logo_error_text(const std::string &message) {
  // "CODE: text" from the helper; the text is already plain words.
  auto pos = message.find(": ");
  std::string code = pos == std::string::npos ? "" : message.substr(0, pos);
  std::string text = pos == std::string::npos ? message : message.substr(pos + 2);
  if (code == "PRINTING") return "Not possible while a print is active.";
  if (code.rfind("IMAGE_", 0) == 0) {
    return "This image cannot be used: " + text + ".\n\nUse a PNG, BMP or JPEG of at most "
           "4 MB and 2048 x 2048 pixels. Best: 480 x 272, landscape.";
  }
  return text.empty() ? message : text;
}

BootLogoList boot_logo_list(const json &images_reply) {
  BootLogoList l;
  const json &r = result_of(images_reply);
  l.options = "NebulaOS";
  if (r.contains("images") && r["images"].is_array()) {
    for (const auto &i : r["images"]) {
      std::string n = str_at(i, "/name"_json_pointer);
      if (n.empty()) continue;
      l.names.push_back(n);
      l.shipped.push_back(i.contains("shipped") && i["shipped"].is_boolean()
                          && i["shipped"].get<bool>());
      l.options += "\n" + n;
    }
  }
  l.active = boot_logo_index(l, str_at(r, "/selected"_json_pointer));
  if (r.contains("usb") && r["usb"].is_array()) {
    for (const auto &u : r["usb"]) {
      UsbImage img{str_at(u, "/id"_json_pointer), str_at(u, "/name"_json_pointer)};
      if (!img.id.empty()) l.usb.push_back(img);
    }
  }
  l.usb_present = r.contains("usb_present") && r["usb_present"].is_boolean() && r["usb_present"].get<bool>();
  return l;
}

int boot_logo_index(const BootLogoList &l, const std::string &name) {
  for (size_t i = 0; i < l.names.size(); ++i) {
    if (!name.empty() && l.names[i] == name) return (int)i + 1;
  }
  return 0;
}

std::string boot_logo_preview_src(const json &preview_reply) {
  std::string path = str_at(result_of(preview_reply), "/path"_json_pointer);
  return path.empty() || path[0] != '/' ? "" : "A:" + path;
}

// 1.0.5: Verbose = Debug plus Moonraker's verbose log; the screen itself
// logs at debug for both.
static const char *const LOG_LEVELS[] = {"info", "warning", "debug", "verbose"};
static constexpr int N_LOG_LEVELS = 4;

std::string log_level_at(int index) {
  return index >= 0 && index < N_LOG_LEVELS ? LOG_LEVELS[index] : "";
}

std::string log_level_spdlog(const std::string &level) {
  return level == "warning" ? "warn" : (level == "debug" || level == "verbose") ? "debug" : "info";
}

int log_level_index(const json &status_reply) {
  std::string level = str_at(result_of(status_reply), "/level"_json_pointer);
  for (int i = 0; i < N_LOG_LEVELS; ++i) {
    if (level == LOG_LEVELS[i]) return i;
  }
  return 0;
}

std::string logs_save_text(const json &reply, bool *ok) {
  *ok = false;
  if (reply.is_object() && reply.contains("error")) {
    const json &e = reply["error"];
    std::string msg = e.is_object() && e.contains("message") && e["message"].is_string()
      ? e["message"].get<std::string>() : e.dump();
    if (msg.rfind("NO_USB", 0) == 0) return "No USB stick found. Plug one in and try again.";
    if (msg.rfind("USB_READ_ONLY", 0) == 0) return "The USB stick is read-only.";
    auto pos = msg.find(": ");
    return "Logs not saved: " + (pos == std::string::npos ? msg : msg.substr(pos + 2)) + ".";
  }
  const json &r = result_of(reply);
  std::string file = str_at(r, "/file"_json_pointer);
  if (file.empty()) return "Logs not saved: no answer from the printer.";
  *ok = true;
  long bytes = r.contains("bytes") && r["bytes"].is_number() ? r["bytes"].get<long>() : 0;
  std::string size = bytes < 1000000 ? std::to_string((bytes + 999) / 1000) + " KB"
                                     : human_bytes((double)bytes);
  return "Saved to the USB stick:\n" + file + " (" + size + ").\nYou can remove the stick now.";
}

std::vector<SystemNotice> system_notices(const json &info_reply) {
  std::vector<SystemNotice> out;
  const json &r = result_of(info_reply);
  if (!r.is_object() || !r.contains("notices") || !r["notices"].is_array()) return out;
  for (const auto &n : r["notices"]) {
    if (!n.is_object()) continue;
    SystemNotice sn;
    sn.id = str_at(n, "/id"_json_pointer);
    sn.text = str_at(n, "/text"_json_pointer);
    if (!sn.id.empty() && !sn.text.empty()) out.push_back(sn);
  }
  return out;
}

bool notice_waits_for_klipper(const SystemNotice &n) {
  return n.id == "mcu-unreachable";
}

// The level Verbose goes back to (logs.status "default", 1.0.5): Info in a
// release, Debug in a test build.
static std::string default_level_name(const json &r) {
  std::string d = str_at(r, "/default"_json_pointer);
  if (d == "warning") return "Warning";
  if (d == "debug") return "Debug";
  if (d == "verbose") return "Verbose";
  return "Info";
}

// 1.0.6 (Tim): Debug stays on until it is switched off - the page says so
// while it is on. Only Verbose (Moonraker's very large log) has an end time.
std::string debug_note(const json &status_reply) {
  const json &r = result_of(status_reply);
  std::string back = default_level_name(r);
  std::string level = str_at(r, "/level"_json_pointer);
  if (r.is_object() && r.contains("debug_until") && r["debug_until"].is_number()) {
    time_t t = (time_t)r["debug_until"].get<long>();
    struct tm tmv;
    char buf[32];
    gmtime_r(&t, &tmv);
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
    return std::string(level == "debug" ? "Debug" : "Verbose") + " switches back to " + back +
           " on " + buf + " (UTC).";
  }
  if (back == "Debug")
    return "This test build logs at Debug. Verbose (also Moonraker's large log) "
           "switches back to Debug after 24 hours.";
  if (level == "debug")
    return "Debug logging is on. It stays on until you set the log level back to " + back + ".";
  if (level == "verbose")
    return "Verbose switches back to " + back + " by itself after 24 hours.";
  // Neutral on purpose: a 1.0.6 screen can run on 1.0.5 firmware (Mainsail
  // "Update all apps"), where Debug still ends after 24 hours.
  return "Debug logs more detail for a problem report. Verbose also keeps Moonraker's very "
         "large log - only when we ask for it - and switches back to " + back +
         " after 24 hours.";
}

static double num_at(const json &j, const char *key) {
  return j.is_object() && j.contains(key) && j[key].is_number() ? j[key].get<double>() : 0;
}

std::string storage_text(const json &reply) {
  const json &r = result_of(reply);
  if (!r.is_object() || !r.contains("parts") || !r["parts"].is_array()) {
    std::string err = reply.is_object() && reply.contains("error") ? "no answer" : "unknown";
    return "Storage: " + err + ".";
  }
  std::string out = "Free " + human_bytes(num_at(r, "free_bytes")) + " of " +
                    human_bytes(num_at(r, "total_bytes"));
  for (const auto &p : r["parts"]) {
    std::string label = str_at(p, "/label"_json_pointer);
    if (label.empty()) continue;
    out += "\n" + label + ": " + human_bytes(num_at(p, "bytes"));
  }
  return out;
}

CleanupPlan cleanup_plan(const json &plan_reply) {
  CleanupPlan p;
  if (plan_reply.is_object() && plan_reply.contains("error")) {
    p.error = "The printer could not check the files.";
    return p;
  }
  const json &r = result_of(plan_reply);
  if (!r.is_object() || !r.contains("bytes")) {
    p.error = "No answer from the printer.";
    return p;
  }
  p.ok = true;
  p.bytes = num_at(r, "bytes");
  p.videos_bytes = num_at(r, "videos_bytes");
  p.other_is_creality = str_at(r, "/other_slot"_json_pointer) == "creality";
  return p;
}

std::string cleanup_text(const CleanupPlan &p, bool videos) {
  if (!p.ok) return p.error;
  double total = p.bytes + (videos ? p.videos_bytes : 0);
  if (total <= 0) return "There are no Creality files on this printer.";
  std::string out = "Frees " + human_bytes(total) + ".\n\n";
  if (p.other_is_creality) {
    out += "The other slot still contains the Creality system. After this cleanup:\n"
           "- Creality's settings, calibration and data are deleted\n"
           "- Creality will start like after a factory reset\n"
           "- NebulaOS and your NebulaOS settings are not affected";
  } else {
    out += "Deletes the Creality system's files and the helper script's add-ons from the "
           "data drive. NebulaOS, your print files and your settings are not affected.";
  }
  return out;
}

std::string cleanup_result_text(const json &reply) {
  if (reply.is_object() && reply.contains("error")) {
    const json &e = reply["error"];
    std::string msg = e.is_object() && e.contains("message") && e["message"].is_string()
      ? e["message"].get<std::string>() : "";
    if (msg.find("print") != std::string::npos) return "Not while a print is running.";
    return "The cleanup did not finish. Nothing NebulaOS needs was touched.";
  }
  const json &r = result_of(reply);
  std::string out = "Done. Freed " + human_bytes(num_at(r, "freed_bytes")) + ".";
  if (r.is_object() && r.contains("kept") && r["kept"].is_array() && !r["kept"].empty()) {
    out += "\nSome files were left in place (in use or on another drive).";
  }
  return out;
}

static std::string error_message(const json &reply) {
  if (!reply.is_object() || !reply.contains("error")) return "";
  const json &e = reply["error"];
  return e.is_object() && e.contains("message") && e["message"].is_string()
    ? e["message"].get<std::string>() : "";
}

FreeSpacePlan free_space_plan(const json &plan_reply) {
  FreeSpacePlan p;
  if (plan_reply.is_object() && plan_reply.contains("error")) {
    std::string msg = error_message(plan_reply);
    p.text = msg.rfind("Not now", 0) == 0 ? msg : "The printer could not check the files.";
    return p;
  }
  const json &r = result_of(plan_reply);
  if (!r.is_object() || !r.contains("bytes")) {
    p.text = "No answer from the printer.";
    return p;
  }
  p.ok = true;
  p.bytes = num_at(r, "bytes");
  if (p.bytes <= 0) {
    p.text = "Nothing to clean up - NebulaOS has no leftovers right now.";
    return p;
  }
  p.text = "Frees " + human_bytes(p.bytes) + ":\n";
  if (r.contains("items") && r["items"].is_array()) {
    for (const auto &i : r["items"]) {
      if (!i.is_object() || !i.contains("label") || !i["label"].is_string()) continue;
      p.text += "- " + i["label"].get<std::string>() + "  " + human_bytes(num_at(i, "bytes")) + "\n";
    }
  }
  p.text += "\nPrint files, settings, calibration and the Creality files stay.";
  return p;
}

std::string free_space_result_text(const json &reply) {
  if (reply.is_object() && reply.contains("error")) {
    std::string msg = error_message(reply);
    if (msg.rfind("Not now", 0) == 0) return msg;
    if (msg.find("print") != std::string::npos) return "Not while a print is running.";
    return "The cleanup did not finish. Nothing NebulaOS needs was touched.";
  }
  return "Done. Freed " + human_bytes(num_at(result_of(reply), "freed_bytes")) + ".";
}

bool database_has_namespace(const json &list_reply, const std::string &ns) {
  const json &r = result_of(list_reply);
  if (!r.is_object() || !r.contains("namespaces") || !r["namespaces"].is_array()) return false;
  for (const auto &n : r["namespaces"]) {
    if (n.is_string() && n.get<std::string>() == ns) return true;
  }
  return false;
}

std::string print_hours(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
  long minutes = (long)(seconds / 60.0 + 0.5);
  if (minutes < 60) return std::to_string(minutes) + " min";
  char buf[48];
  snprintf(buf, sizeof(buf), "%ld h %02ld min", minutes / 60, minutes % 60);
  return buf;
}

static std::string metres(double mm) {
  char buf[32];
  snprintf(buf, sizeof(buf), mm < 100000 ? "%.1f m" : "%.0f m", mm / 1000.0);
  return buf;
}

static std::string before_line(const char *name, const json &src) {
  std::string status = str_at(src, "/status"_json_pointer);
  if (status == "imported") {
    std::string line = std::string(name) + ": " + print_hours(num_at(src, "print_time"));
    double jobs = num_at(src, "jobs");
    if (jobs > 0) line += ", " + std::to_string((long)jobs) + " prints";
    return line;
  }
  return std::string(name) + ": " + (status == "unreadable" ? "could not be read" : "none found");
}

StatsText stats_text(const json &reply) {
  StatsText t;
  const json &r = result_of(reply);
  if (!r.is_object() || !r.contains("nebulaos") || !r["nebulaos"].is_object()) {
    t.summary = reply.is_object() && reply.contains("error")
      ? "The printer could not read the statistics." : "No answer from the printer.";
    return t;
  }
  t.ok = true;
  const json &n = r["nebulaos"];
  // "Prints" is the sum of the split below, so the two always agree. The
  // endpoint's "jobs" (Moonraker's job_totals) counts only prints Moonraker
  // saw finish: a print still running when Moonraker stopped (power loss)
  // becomes "interrupted" in the history without ever reaching the totals.
  // "jobs" is used only when there is no split.
  double completed = 0, cancelled = 0, failed = 0;
  bool split = false;
  if (n.contains("by_status") && n["by_status"].is_object()) {
    for (auto &kv : n["by_status"].items()) {
      double c = kv.value().is_number() ? kv.value().get<double>() : 0;
      if (kv.key() != "in_progress") split = true;
      if (kv.key() == "completed") completed += c;
      else if (kv.key() == "cancelled") cancelled += c;
      else if (kv.key() != "in_progress") failed += c;
    }
  }
  double prints = split ? completed + cancelled + failed : num_at(n, "jobs");
  double lifetime = r.contains("lifetime") ? num_at(r["lifetime"], "print_time") : 0;
  t.summary = "Total print time: " + print_hours(lifetime) +
    "\n\nSince NebulaOS\nPrint time: " + print_hours(num_at(n, "print_time")) +
    "\nPrints: " + std::to_string((long)prints) +
    "\n  " + std::to_string((long)completed) + " done, " + std::to_string((long)cancelled) +
    " cancelled, " + std::to_string((long)failed) + " failed" +
    "\nFilament: " + metres(num_at(n, "filament_mm")) +
    "\nLongest print: " + print_hours(num_at(n, "longest_print"));
  const json empty = json::object();
  const json &before = r.contains("before") && r["before"].is_object() ? r["before"] : empty;
  t.summary += "\n\nBefore NebulaOS\n" +
    before_line("Creality", before.contains("creality") ? before["creality"] : empty) + "\n" +
    before_line("Earlier Moonraker", before.contains("moonraker") ? before["moonraker"] : empty);

  t.recent = "Recent prints";
  if (!n.contains("recent") || !n["recent"].is_array() || n["recent"].empty()) {
    t.recent += "\nNone yet.";
  } else {
    int shown = 0;
    for (const auto &job : n["recent"]) {
      if (++shown > STATS_RECENT_SHOWN) break;
      std::string name = str_at(job, "/filename"_json_pointer);
      std::string status = str_at(job, "/status"_json_pointer);
      // LV_SYMBOL_OK / CLOSE / PLAY / WARNING (lv_symbol_def.h; no LVGL here)
      std::string mark = status == "completed" ? "\xEF\x80\x8C" : status == "cancelled"
        ? "\xEF\x80\x8D" : status == "in_progress" ? "\xEF\x81\x8B" : "\xEF\x81\xB1";
      t.prints.push_back({name, mark + " " + print_hours(num_at(job, "print_time"))});
    }
  }
  return t;
}

std::string mcu_running_version(const json &objects_reply) {
  return str_at(result_of(objects_reply), "/status/mcu/mcu_version"_json_pointer);
}

CpuSpeed cpu_speed(const json &info_reply) {
  CpuSpeed c;
  const json &r = result_of(info_reply);
  if (!r.is_object() || !r.contains("cpu") || !r["cpu"].is_object()) {
    return c;
  }
  const json &cpu = r["cpu"];
  c.available = true;
  if (cpu.contains("setting") && cpu["setting"].is_number_integer() &&
      cpu["setting"].get<int>() == 1200) {
    c.setting = 1200;
  }
  if (cpu.contains("running_mhz") && cpu["running_mhz"].is_number_integer() &&
      cpu["running_mhz"].get<int>() > 0) {
    c.running = cpu["running_mhz"].get<int>();
  }
  return c;
}

std::string cpu_speed_hint(const CpuSpeed &c) {
  std::string text = "Off: 912 MHz, recommended.";
  if (c.running > 0 && c.running != c.setting) {
    text += " Set to " + std::to_string(c.setting) + " MHz, running at " +
            std::to_string(c.running) + " MHz.";
  } else if (c.running > 0) {
    text += " Running at " + std::to_string(c.running) + " MHz.";
  }
  return text;
}

CpuSpeedConfirm cpu_speed_confirm(int target_mhz) {
  CpuSpeedConfirm c;
  if (target_mhz == 1200) {
    c.title = "CPU at 1200 MHz";
    c.text = "1200 MHz is the stock Creality speed. On some printers it causes wrong "
             "calculations and print errors - NebulaOS runs at 912 MHz for that reason.\n\n"
             "Switch to 1200 MHz? The printer restarts now.";
    c.button = "Yes, restart";
    c.danger = true;
  } else {
    c.title = "CPU at 912 MHz";
    c.text = "Back to 912 MHz, the recommended speed?\n\nThe printer restarts now.";
    c.button = "Restart";
  }
  return c;
}
