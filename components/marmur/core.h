// NSPanel Marmur: everything the panel does, without any ESPHome code, so it can be tested on a computer.
//
// The TFT holds pictures and fonts only. This class turns the values sent by Home Assistant into Nextion
// drawing commands and the touches into events. See docs/PROTOKOL.md.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "glyphs.h"

namespace marmur_core {

constexpr uint16_t rgb(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

static constexpr uint16_t WHITE = 0xFFFF, CREAM = rgb(0xF6ECD2), GOLD = rgb(0xE8C983), GOLD_TEXT = rgb(0xE2C987),
                          BRIGHT = rgb(0xF0CF86), DARK = rgb(0x191204), GREY = rgb(0xA89F8A), PALE = rgb(0xC9C0AB),
                          LINE = rgb(0x4A3D22), SAND = rgb(0xCBB98C);

enum Picture : uint8_t {
  P_SPLASH = 0, P_BACK = 1, P_START = 2, P_LIGHTS = 10, P_SCENES = 12, P_LAMP = 14, P_ROOM = 16, P_COLOR = 18,
  P_CLIMATE = 19, P_HEATER = 21, P_AC = 23, P_TV = 25, P_TV_OFF = 26, P_PC_OFF = 27, P_PC = 28, P_CHART = 29,
  P_SERVICE = 30, P_ICONS = 31, P_DIGITS = 32,
};

enum class Screen : uint8_t {
  SPLASH, SAVER, START, LIGHTS, LAMP, ROOM, COLOR, SCENES, CLIMATE, HEATER, AC, TV, PC, CHART, SERVICE,
};

struct Clock {
  bool valid{false};
  uint8_t hour{0}, minute{0}, weekday{0}, day{1}, month{1};  // weekday: 0 = Sunday
};

class Core {
 public:
  // ---- set by the owner
  std::function<void(const std::string &cmd, const std::string &slot, const std::string &value)> on_event;
  std::function<void()> on_relay_left, on_relay_right, on_relay_left_off;
  std::function<void()> on_restart, on_restart_screen, on_upload;
  bool local_left{false}, local_right{false};
  std::string wifi, ip, version;

  // Commands waiting for the display, oldest first.
  std::deque<std::string> out;

  Screen screen() const { return this->screen_; }

  // The display has (re)started, so nothing drawn before is there any more.
  void display_ready() { this->go_(this->screen_ == Screen::SAVER ? Screen::START : this->screen_); }

  void set_online(bool online) {
    if (online == this->online_)
      return;
    this->online_ = online;
    this->ready_at_ = this->now_ + (online ? 1500 : 0);
    this->answered_ = false;
    this->dirty_ = true;
  }

  void set(const std::string &key, const std::string &value) {
    if (key == "history") {
      this->history_ = value;
      this->history_ok_ = true;
    } else if (key == "proto") {
      this->proto_ = atoi(value.c_str());
      this->answered_ = true;
      if (this->screen_ == Screen::SPLASH)
        this->go_(Screen::START);
    } else {
      this->vals_[key] = value;
      auto it = this->guess_.find(key);
      // while a finger or a batch of taps is in progress our own guess is newer than the answer
      if (it != this->guess_.end() && !this->busy_(key))
        this->guess_.erase(it);
      if (key == "screen")
        this->last_dim_ = -1;
    }
    this->dirty_ = true;
  }

  void touch(char kind, int x, int y) {
    if (kind == 'p')
      this->press_(x, y);
    else if (kind == 'd')
      this->drag_(x, y);
    else
      this->release_();
  }

  // The physical buttons. side: 0 left, 1 right
  void button(int side, bool pressed) {
    Button &b = this->buttons_[side];
    if (pressed) {
      b.down = true;
      b.held = false;
      b.since = this->now_;
      return;
    }
    if (!b.down)
      return;
    b.down = false;
    if (b.held)
      return;
    if (b.clicks == 1) {
      b.clicks = 0;
      this->button_event_(side, "double");
    } else if (field(this->raw_("buttons"), side) == "1") {
      b.clicks = 1;
      b.since = this->now_;
    } else {
      this->button_event_(side, "short");
    }
  }

  void loop(uint32_t now, const Clock &clock) {
    this->now_ = now;
    if (clock.valid != this->clock_.valid || clock.minute != this->clock_.minute || clock.hour != this->clock_.hour ||
        clock.day != this->clock_.day) {
      this->clock_ = clock;
      this->dirty_ = true;
    }
    this->ask_();
    this->loop_buttons_();
    this->loop_touch_();
    this->loop_steps_();
    this->loop_timers_();
    if (this->dirty_ && this->out.empty()) {
      this->dirty_ = false;
      this->render_();
    }
  }

  // ---- text helpers, public for the tests

  static std::string field(const std::string &value, int index, char separator = '|') {
    size_t from = 0;
    while (index-- > 0) {
      from = value.find(separator, from);
      if (from == std::string::npos)
        return "";
      ++from;
    }
    size_t to = value.find(separator, from);
    return value.substr(from, to == std::string::npos ? to : to - from);
  }

  // Shortens the text to the given width and drops what the font or the display cannot take.
  static std::string fit(const std::string &text, int font, int width) {
    std::string done;
    size_t safe = 0;  // the longest beginning that still leaves room for the ellipsis
    int used = 0;
    const int dots = glyph_width(0x2026, font);
    for (size_t i = 0; i < text.size();) {
      uint8_t c = text[i];
      int size = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
      uint32_t code = size == 1 ? c : c & (0xFF >> (size + 1));
      for (int k = 1; k < size && i + k < text.size(); k++)
        code = (code << 6) | (text[i + k] & 0x3F);
      std::string glyph = text.substr(i, size);
      i += size;
      if (code == '"')
        glyph = "'";
      else if (code == '\\')
        glyph = "/";
      int w = glyph_width(code, font);
      if (w == 0)
        continue;
      if (used + w > width) {
        done.resize(safe);
        while (!done.empty() && done.back() == ' ')
          done.pop_back();
        return done + "\xE2\x80\xA6";
      }
      done += glyph;
      used += w;
      if (used + dots <= width)
        safe = done.size();
    }
    return done;
  }

  static int glyph_width(uint32_t code, int font) {
    int lo = 0, hi = sizeof(GLYPHS) / sizeof(GLYPHS[0]) - 1;
    while (lo <= hi) {
      int mid = (lo + hi) / 2;
      if (GLYPHS[mid].code == code)
        return GLYPHS[mid].width[font];
      if (GLYPHS[mid].code < code)
        lo = mid + 1;
      else
        hi = mid - 1;
    }
    return 0;
  }

 protected:
  struct Button {
    bool down{false}, held{false};
    int clicks{0};
    uint32_t since{0};
  };
  struct Zone {
    int x, y, w, h;
    std::function<void()> tap;
    std::function<void()> hold;
    uint32_t hold_ms;
    bool bar;                                      // show the progress of holding
    std::function<void(int, int, bool)> slide;     // x, y, finger lifted
  };
  struct Guess {
    std::string value;
    uint32_t until;
  };
  struct Steps {
    int count{0};
    uint32_t at{0};
  };
  using Cmds = std::string;  // commands separated by \n

  // ------------------------------------------------------------------ values

  std::string raw_(const std::string &key) const {
    auto it = this->vals_.find(key);
    return it == this->vals_.end() ? "" : it->second;
  }

  // What the screen shows: our own guess right after a touch, otherwise what Home Assistant said.
  std::string val_(const std::string &key) const {
    auto it = this->guess_.find(key);
    return it == this->guess_.end() ? this->raw_(key) : it->second.value;
  }

  std::string f_(const std::string &key, int index) const { return field(this->val_(key), index); }

  void guess_field_(const std::string &key, int index, const std::string &value, uint32_t ms = 4000) {
    std::string text = this->val_(key), done;
    for (int i = 0;; i++) {
      size_t bar = text.find('|');
      done += i == index ? value : text.substr(0, bar);
      if (bar == std::string::npos)
        break;
      done += '|';
      text = text.substr(bar + 1);
    }
    this->guess_[key] = {done, this->now_ + ms};
    this->dirty_ = true;
  }

  bool busy_(const std::string &key) const {
    return (this->sliding_ && key == this->slide_key_) || (key == "heater" && this->steps_[0].count != 0) ||
           (key == "ac" && this->steps_[1].count != 0);
  }

  void event_(const std::string &cmd, const std::string &slot = "", const std::string &value = "") {
    if (this->on_event)
      this->on_event(cmd, slot, value);
  }

  void ask_() {
    if (this->online_ && !this->answered_ && this->past_(this->ready_at_)) {
      this->event_("ready", "", this->version);
      this->ready_at_ = this->now_ + 10000;
      if (this->proto_ == 0)
        this->dirty_ = true;
      this->tries_++;
    }
  }

  bool past_(uint32_t at) const { return static_cast<int32_t>(this->now_ - at) >= 0; }

  // ------------------------------------------------------------------ physical buttons

  void button_event_(int side, const std::string &what) {
    // The relay switches here, so the light works without Wi-Fi and Home Assistant.
    bool local = side == 0 ? this->local_left : this->local_right;
    if (what == "short" && local) {
      auto &relay = side == 0 ? this->on_relay_left : this->on_relay_right;
      if (relay)
        relay();
      return;
    }
    if (what == "long" && side == 0 && local && !this->online_ && this->on_relay_left_off)
      this->on_relay_left_off();
    this->event_("button", std::string(side == 0 ? "left_" : "right_") + what);
  }

  void loop_buttons_() {
    for (int side = 0; side < 2; side++) {
      Button &b = this->buttons_[side];
      if (b.down && !b.held && this->now_ - b.since >= 700) {
        b.held = true;
        b.clicks = 0;
        this->button_event_(side, "long");
      } else if (!b.down && b.clicks == 1 && this->now_ - b.since >= 300) {
        b.clicks = 0;
        this->button_event_(side, "short");
      }
    }
  }

  // ------------------------------------------------------------------ touch

  void press_(int x, int y) {
    this->last_touch_ = this->now_;
    this->down_ = true;
    this->moved_ = this->used_ = this->sliding_ = false;
    this->x0_ = this->x_ = x;
    this->y0_ = this->y_ = y;
    this->t0_ = this->now_;
    this->zone_ = -1;
    if (this->screen_ == Screen::SAVER) {
      this->used_ = true;
      this->go_(this->proto_ ? Screen::START : Screen::SPLASH);
      return;
    }
    if (this->locked_()) {
      this->used_ = true;
      return;
    }
    for (int i = static_cast<int>(this->zones_.size()) - 1; i >= 0; i--) {
      const Zone &z = this->zones_[i];
      if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) {
        this->zone_ = i;
        break;
      }
    }
    if (this->zone_ >= 0 && this->zones_[this->zone_].slide) {
      this->sliding_ = true;
      this->slide_ = this->zones_[this->zone_].slide;
      this->slide_(x, y, false);
    } else if (this->zone_ >= 0) {
      this->held_ = this->zones_[this->zone_];
    }
  }

  void drag_(int x, int y) {
    this->last_touch_ = this->now_;
    if (!this->down_)
      return;
    this->x_ = x;
    this->y_ = y;
    if (this->sliding_)
      this->slide_(x, y, false);
    else if (std::abs(x - this->x0_) > 18 || std::abs(y - this->y0_) > 18)
      this->moved_ = true;
  }

  void release_() {
    this->last_touch_ = this->now_;
    if (!this->down_)
      return;
    this->down_ = false;
    if (this->progress_ > 0) {
      this->progress_ = 0;
      this->dirty_ = true;
    }
    if (this->sliding_) {
      this->sliding_ = false;
      this->slide_(this->x_, this->y_, true);
      return;
    }
    if (this->used_)
      return;
    if (this->moved_) {
      int dx = this->x_ - this->x0_, dy = this->y_ - this->y0_;
      if (std::abs(dx) > 60 && std::abs(dx) > std::abs(dy) * 3 / 2)
        this->swipe_(dx < 0 ? 1 : -1);
      else if (std::abs(dy) > 50 && std::abs(dy) > std::abs(dx) * 3 / 2)
        this->page_by_(dy < 0 ? 1 : -1);
      return;
    }
    if (this->zone_ >= 0 && this->held_.tap)
      this->held_.tap();
  }

  void loop_touch_() {
    if (!this->down_ || this->used_ || this->moved_ || this->sliding_ || this->zone_ < 0 || !this->held_.hold)
      return;
    uint32_t t = this->now_ - this->t0_;
    if (t >= this->held_.hold_ms) {
      this->used_ = true;
      this->progress_ = 0;
      this->dirty_ = true;
      auto hold = this->held_.hold;
      hold();
    } else if (this->held_.bar && t > 200) {
      int step = static_cast<int>(t * 12 / this->held_.hold_ms) + 1;
      if (step != this->progress_) {
        this->progress_ = step;
        this->dirty_ = true;
      }
    }
  }

  bool locked_() const { return this->lock_until_ != 0 && !this->past_(this->lock_until_); }

  // Order when swiping sideways: start, then the menu from its second page on, its first page last.
  std::vector<Screen> ring_() const {
    std::vector<Screen> all{Screen::START};
    for (int i = 1; i <= 4; i++)
      all.push_back(this->page_screen_(this->menu_(i % 4)));
    return all;
  }

  void swipe_(int by) {
    Screen here = this->screen_ == Screen::PC ? Screen::TV : this->screen_;
    auto all = this->ring_();
    for (int i = 0; i < static_cast<int>(all.size()); i++) {
      if (all[i] == here) {
        this->go_(all[(i + by + all.size()) % all.size()]);
        return;
      }
    }
    if (by < 0)
      this->back_();
  }

  void page_by_(int by) {
    if (this->screen_ == Screen::TV || this->screen_ == Screen::PC) {
      this->go_(this->screen_ == Screen::TV ? Screen::PC : Screen::TV);
      return;
    }
    int per = this->screen_ == Screen::LIGHTS ? 6 : this->screen_ == Screen::SCENES ? 9 : 0;
    if (per == 0)
      return;
    int pages = this->pages_(per == 6 ? "lights" : "scenes", per), next = this->page_ + by;
    if (next < 0 || next >= pages)
      return;
    this->page_ = next;
    this->dirty_ = true;
  }

  int pages_(const char *key, int per) const {
    return std::max(1, (atoi(this->raw_(key).c_str()) + per - 1) / per);
  }

  std::string menu_(int i) const {
    static const char *const ALL[] = {"lights", "climate", "media", "scenes"};
    std::string name = field(this->raw_("menu"), i);
    return name.empty() ? ALL[i] : name;
  }

  Screen page_screen_(const std::string &name) const {
    if (name == "climate")
      return Screen::CLIMATE;
    if (name == "media")
      return atoi(field(this->raw_("media"), 1).c_str()) > 0 ? Screen::TV : Screen::PC;
    return name == "scenes" ? Screen::SCENES : Screen::LIGHTS;
  }

  void back_() {
    switch (this->screen_) {
      case Screen::LAMP:
        this->go_(Screen::LIGHTS, this->page_);
        break;
      case Screen::COLOR:
        this->go_(this->lamp_ < 0 ? Screen::ROOM : Screen::LAMP, this->page_);
        break;
      case Screen::HEATER:
      case Screen::AC:
        this->go_(Screen::CLIMATE);
        break;
      default:
        this->go_(Screen::START);
    }
  }

  void go_(Screen screen, int page = 0) {
    if (this->screen_ == Screen::SPLASH)
      this->last_touch_ = this->now_;  // the screensaver counts from here
    this->screen_ = screen;
    this->page_ = page;
    this->shown_.clear();
    this->zones_.clear();
    this->out.clear();
    this->picture_ = -1;
    this->last_dim_ = -1;
    this->progress_ = 0;
    this->dirty_ = true;
    if (screen == Screen::CHART) {
      this->history_ok_ = false;
      this->event_("history");
    }
  }

  // ------------------------------------------------------------------ timers

  void loop_timers_() {
    for (auto it = this->guess_.begin(); it != this->guess_.end();) {
      if (!this->busy_(it->first) && this->past_(it->second.until)) {
        it = this->guess_.erase(it);
        this->dirty_ = true;
      } else {
        ++it;
      }
    }
    if (this->flash_ >= 0 && this->past_(this->flash_until_)) {
      this->flash_ = -1;
      this->dirty_ = true;
    }
    if (this->pc_wait_ != 0 && this->past_(this->pc_wait_)) {
      this->pc_wait_ = 0;
      this->dirty_ = true;
    }
    if (this->lock_until_ != 0) {
      int left = this->locked_() ? static_cast<int>((this->lock_until_ - this->now_ + 999) / 1000) : 0;
      if (left != this->lock_left_) {
        this->lock_left_ = left;
        this->dirty_ = true;
      }
      this->last_touch_ = this->now_;
      if (left == 0)
        this->lock_until_ = 0;
    }
    if (this->screen_ == Screen::SERVICE && this->now_ - this->info_at_ > 2000) {
      this->info_at_ = this->now_;
      this->dirty_ = true;
    }
    int saver = atoi(this->f_("screen", 0).c_str());
    if (saver > 0 && !this->down_ && this->screen_ != Screen::SAVER && this->screen_ != Screen::SPLASH &&
        this->now_ - this->last_touch_ >= static_cast<uint32_t>(saver) * 1000)
      this->go_(Screen::SAVER);
  }

  // Quick taps on - and + travel as one message, so none of them is lost.
  void loop_steps_() {
    for (int i = 0; i < 2; i++) {
      Steps &s = this->steps_[i];
      if (s.at != 0 && this->past_(s.at)) {
        int count = s.count;
        s.count = 0;
        s.at = 0;
        const char *key = i == 0 ? "heater" : "ac";
        if (count != 0)
          this->event_("climate_step", key, std::to_string(count));
        auto it = this->guess_.find(key);
        if (it != this->guess_.end())
          it->second.until = this->now_ + 5000;
      }
    }
  }

  void step_(int which, int by) {
    const char *key = which == 0 ? "heater" : "ac";
    std::string target = this->f_(key, 2);
    if (target.empty())
      return;
    float step = number_(this->f_(key, 8), 0.5f), low = number_(this->f_(key, 9), 5), high = number_(this->f_(key, 10), 35);
    float now = number_(target, 20), next = std::min(high, std::max(low, now + step * by));
    if (std::fabs(next - now) < 0.01f)
      return;
    this->steps_[which].count += by;
    this->steps_[which].at = this->now_ + 700;
    this->guess_field_(key, 2, degrees_(next), 6000);
  }

  static float number_(std::string text, float otherwise) {
    size_t comma = text.find(',');
    if (comma != std::string::npos)
      text[comma] = '.';
    char *end = nullptr;
    float value = strtof(text.c_str(), &end);
    return end == text.c_str() ? otherwise : value;
  }

  static std::string degrees_(float value) {
    char text[16];
    int tenths = static_cast<int>(std::lround(value * 10));
    snprintf(text, sizeof(text), "%s%d,%d", tenths < 0 ? "-" : "", std::abs(tenths) / 10, std::abs(tenths) % 10);
    return text;
  }

  // "22,0" -> "22°", "21,4" -> "21,4°"
  static std::string short_deg_(std::string text) {
    if (text.empty())
      return "\xE2\x80\x93";
    if (text.size() > 2 && text.compare(text.size() - 2, 2, ",0") == 0)
      text.resize(text.size() - 2);
    if (text == "-0")
      text = "0";
    return text + "\xC2\xB0";
  }

  static std::string whole_deg_(const std::string &text) {
    return text.empty() ? "" : std::to_string(static_cast<int>(std::lround(number_(text, 0)))) + "\xC2\xB0";
  }

  static std::string deg_(const std::string &text) { return text.empty() ? "\xE2\x80\x93" : text + "\xC2\xB0"; }

  // ------------------------------------------------------------------ drawing

  static Cmds fmt_(const char *format, ...) __attribute__((format(printf, 1, 2))) {
    char buffer[200];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    return std::string(buffer) + "\n";
  }

  // A piece of another picture, at the same place.
  static Cmds crop_(int x, int y, int w, int h, int picture) {
    if (w <= 0 || h <= 0)
      return "";
    return fmt_("xpic %d,%d,%d,%d,%d,%d,%d", x, y, w, h, x, y, picture);
  }

  // align: 0 left, 1 center, 2 right. The background comes from the picture, so old text disappears.
  static Cmds text_(int x, int y, int w, int h, int font, uint16_t color, int picture, int align,
                    const std::string &text) {
    std::string shown = fit(text, font, w);
    if (shown.empty())
      return crop_(x, y, w, h, picture);
    std::string head = fmt_("xstr %d,%d,%d,%d,%d,%u,%d,%d,1,0,", x, y, w, h, font, color, picture, align);
    head.back() = '"';
    return head + shown + "\"\n";
  }

  static Cmds icon_(int x, int y, int icon, int row) {
    if (icon < 0)
      return "";
    return fmt_("xpic %d,%d,44,40,%d,%d,%d", x, y, icon % 9 * 44, row * 80 + icon / 9 * 40, P_ICONS);
  }

  static int icon_index_(const std::string &name) {
    static const char *const ICONS[] = {"bulb", "ceiling", "lamp", "desk", "strip", "wall", "tvled", "tv", "pc",
                                        "play", "star", "moon", "wave", "fire", "all", "power", "timer", "sofa"};
    for (int i = 0; i < 18; i++) {
      if (name == ICONS[i])
        return i;
    }
    return 0;
  }

  void base_(int picture) {
    if (this->picture_ == picture)
      return;
    this->picture_ = picture;
    this->shown_.clear();
    this->out.push_back("pic 0,0," + std::to_string(picture));
  }

  // One part of the screen. It is sent only when it differs from what is already there.
  void put_(const std::string &id, const Cmds &cmds) {
    std::string &old = this->shown_[id];
    if (old == cmds)
      return;
    old = cmds;
    for (size_t from = 0; from < cmds.size();) {
      size_t to = cmds.find('\n', from);
      this->out.push_back(cmds.substr(from, to - from));
      from = to + 1;
    }
  }

  void zone_add_(int x, int y, int w, int h, std::function<void()> tap, std::function<void()> hold = nullptr,
                 uint32_t hold_ms = 600, bool bar = false) {
    this->zones_.push_back({x, y, w, h, std::move(tap), std::move(hold), hold_ms, bar, nullptr});
  }

  void head_(int picture, const std::string &title, const std::string &right = "") {
    if (!title.empty())
      this->put_("title", text_(56, 10, 170, 34, 1, CREAM, picture, 0, title));
    this->put_("right", text_(228, 14, 206, 26, 0, GOLD_TEXT, picture, 2, right));
    this->zone_add_(0, 0, 200, 52, [this]() { this->back_(); });
  }

  // Bottom dots: where this screen is when swiping sideways. Right dots: pages up and down.
  void dots_(int picture, int page = 0, int pages = 1) {
    auto all = this->ring_();
    Screen here = this->screen_ == Screen::PC ? Screen::TV : this->screen_;
    Cmds side, up;
    // drawn in the order of the swipe with the start screen in the middle
    static const int ORDER[] = {3, 4, 0, 1, 2};
    int x = 226 - (4 * 13 + 18) / 2;
    for (int i : ORDER) {
      Screen s = all[i] == Screen::PC ? Screen::TV : all[i];
      bool on = s == here;
      side += fmt_("fill %d,311,%d,5,%u", x, on ? 18 : 6, on ? BRIGHT : rgb(0x6B604A));
      x += (on ? 18 : 6) + 7;
    }
    this->put_("dots", side);
    if (pages > 1) {
      int y = 179 - (pages * 13 + 5) / 2;
      up = crop_(440, 90, 8, 180, picture);
      for (int i = 0; i < pages; i++) {
        up += fmt_("fill 441,%d,5,%d,%u", y, i == page ? 18 : 6, i == page ? BRIGHT : rgb(0x6B604A));
        y += (i == page ? 18 : 6) + 7;
      }
      this->put_("pages", up);
    }
  }

  void render_() {
    if (this->screen_ == Screen::SPLASH && this->proto_)
      this->screen_ = Screen::START;
    this->zones_.clear();
    switch (this->screen_) {
      case Screen::SPLASH: this->draw_splash_(); break;
      case Screen::SAVER: this->draw_saver_(); break;
      case Screen::START: this->draw_start_(); break;
      case Screen::LIGHTS: this->draw_lights_(); break;
      case Screen::LAMP: this->draw_lamp_(); break;
      case Screen::ROOM: this->draw_room_(); break;
      case Screen::COLOR: this->draw_color_(); break;
      case Screen::SCENES: this->draw_scenes_(); break;
      case Screen::CLIMATE: this->draw_climate_(); break;
      case Screen::HEATER: this->draw_heater_(); break;
      case Screen::AC: this->draw_ac_(); break;
      case Screen::TV: this->draw_tv_(); break;
      case Screen::PC: this->draw_pc_(); break;
      case Screen::CHART: this->draw_chart_(); break;
      case Screen::SERVICE: this->draw_service_(); break;
    }
    this->draw_progress_();
    int dim = 100;
    if (!this->raw_("screen").empty())
      dim = this->screen_ == Screen::SAVER ? atoi(this->f_("screen", 3).c_str())
                                           : std::max(5, atoi(this->f_("screen", 2).c_str()));
    if (dim != this->last_dim_) {
      this->last_dim_ = dim;
      this->out.push_back("dim=" + std::to_string(std::min(100, dim)));
    }
  }

  // The gold bar that grows while a button has to be held.
  void draw_progress_() {
    if (this->progress_ > 0) {
      const Zone &z = this->held_;
      int w = (z.w - 28) * std::min(12, this->progress_) / 12;
      this->progress_area_ = crop_(z.x + 14, z.y + z.h - 9, z.w - 28, 4, this->picture_);
      this->put_("progress", fmt_("fill %d,%d,%d,4,%u", z.x + 14, z.y + z.h - 9, w, BRIGHT));
    } else if (!this->progress_area_.empty()) {
      if (this->shown_.count("progress"))
        this->put_("progress", this->progress_area_);
      this->shown_.erase("progress");
      this->progress_area_.clear();
    }
  }

  void draw_splash_() {
    this->base_(P_SPLASH);
    if (this->tries_ > 3)
      this->put_("help", text_(30, 214, 392, 28, 0, GOLD_TEXT, P_SPLASH, 1, "Sprawdź NSPanel Marmur w Home Assistancie"));
    this->zone_add_(0, 0, 452, 320, nullptr, [this]() { this->go_(Screen::SERVICE); }, 5000);
  }

  std::string date_() const {
    static const char *const DAYS[] = {"niedziela", "poniedziałek", "wtorek", "środa", "czwartek", "piątek", "sobota"};
    static const char *const MONTHS[] = {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca",
                                         "lipca", "sierpnia", "września", "października", "listopada", "grudnia"};
    if (!this->clock_.valid)
      return "";
    return std::string(DAYS[this->clock_.weekday % 7]) + ", " + std::to_string(this->clock_.day) + " " +
           MONTHS[(this->clock_.month + 11) % 12];
  }

  void draw_saver_() {
    if (this->picture_ != 255) {
      this->picture_ = 255;
      this->shown_.clear();
      this->out.push_back("fill 0,0,480,320,0");
    }
    if (!this->clock_.valid)
      return;
    int digits[4] = {this->clock_.hour / 10, this->clock_.hour % 10, this->clock_.minute / 10, this->clock_.minute % 10};
    static const int AT[4] = {10, 106, 250, 346};
    bool date = this->f_("screen", 1) != "0";
    int y = date ? 58 : 85;
    for (int i = 0; i < 4; i++) {
      int d = digits[i];
      this->put_("d" + std::to_string(i), fmt_("xpic %d,%d,96,150,%d,%d,%d", AT[i], y, d % 5 % 4 * 96, d % 5 / 4 * 150,
                                              P_DIGITS + d / 5));
    }
    this->put_("colon", fmt_("xpic 202,%d,48,150,96,150,%d", y, P_DIGITS));
    if (date)
      this->put_("date", fmt_("xstr 0,220,452,36,1,%u,0,1,1,1,\"%s\"", rgb(0xD9C48F), this->date_().c_str()));
  }

  static int weather_(const std::string &state) {
    if (state == "sunny") return 1;
    if (state == "clear-night") return 2;
    if (state == "partlycloudy") return 3;
    if (state == "rainy" || state == "pouring" || state == "hail" || state == "snowy-rainy") return 4;
    if (state == "snowy") return 5;
    if (state.compare(0, 9, "lightning") == 0) return 6;
    if (state == "fog") return 7;
    return 0;
  }

  void draw_start_() {
    std::string sky = this->f_("start", 2);
    const int pic = P_START + weather_(sky);
    // the weather only changes one icon, so the first picture stays and the icon comes from the other one
    if (this->picture_ < P_START || this->picture_ >= P_LIGHTS)
      this->base_(pic);
    const int bg = this->picture_;
    this->put_("sky", sky.empty() ? fmt_("xpic 320,94,34,34,358,94,%d", bg) : crop_(320, 94, 34, 34, pic));
    for (int i = 0; i < 4; i++) {
      std::string page = this->menu_(i);
      int k = page == "climate" ? 1 : page == "media" ? 2 : page == "scenes" ? 3 : 0;
      int x = 14 + i * 1086 / 10;
      this->put_("menu" + std::to_string(i), crop_(x, 155, 99, 91, P_START + k));
      this->zone_add_(x - 4, 146, 107, 106, [this, page]() { this->go_(this->page_screen_(page)); },
                      page == "lights" && this->raw_("room").size() > 2
                          ? std::function<void()>([this]() { this->go_(Screen::ROOM); })
                          : nullptr,
                      page == "lights" ? 1500 : 600);
    }
    char time[8] = "--:--";
    if (this->clock_.valid)
      snprintf(time, sizeof(time), "%d:%02d", this->clock_.hour % 100u, this->clock_.minute % 100u);
    // a line higher than its box starts at the top of the box, so the box starts above the digits
    this->put_("time", text_(18, 0, 262, 99, 3, WHITE, bg, 1, time));
    this->put_("date", text_(24, 101, 250, 28, 0, GOLD_TEXT, bg, 1,
                             this->online_ ? this->date_() : "Brak połączenia z HA"));
    this->put_("in", text_(298, 8, 136, 55, 2, WHITE, bg, 1, deg_(this->f_("start", 0))));
    std::string outside = whole_deg_(this->f_("start", 1));
    this->put_("out", text_(356, 95, 66, 32, 1, GOLD_TEXT, bg, 0, outside));
    this->zone_add_(14, 0, 270, 140, nullptr, [this]() { this->go_(Screen::SERVICE); }, 5000);
    this->zone_add_(290, 0, 160, 140, [this]() { this->go_(Screen::CHART); });
    for (int side = 0; side < 2; side++) {
      const char *key = side ? "right" : "left";
      int x = side ? 231 : 14;
      std::string name = this->f_(key, 0);
      bool on = this->f_(key, 1) == "1";
      this->put_(key, text_(x + 6, 266, 195, 26, 0, on ? CREAM : PALE, bg, 1, name) +
                          (name.empty() ? crop_(x + 43, 297, 121, 5, bg)
                                        : fmt_("fill %d,298,120,3,%u", x + 43, on ? BRIGHT : rgb(0x5A4E36))));
      if (!name.empty())
        this->zone_add_(x, 254, 207, 66, [this, side, key, on]() {
          this->guess_field_(key, 1, on ? "0" : "1");
          this->button_event_(side, "short");
        });
    }
  }

  void draw_lights_() {
    this->base_(P_LIGHTS);
    int count = atoi(this->raw_("lights").c_str()), pages = this->pages_("lights", 6);
    this->page_ = std::min(this->page_, pages - 1);
    this->head_(P_LIGHTS, "", count ? "Przytrzymaj: ustawienia" : "Dodaj światła w menu HA");
    for (int k = 0; k < 6; k++) {
      int i = this->page_ * 6 + k, x = 16 + k % 3 * 1427 / 10, y = 54 + k / 3 * 130;
      std::string id = "t" + std::to_string(k), key = "light" + std::to_string(i);
      if (i >= count) {
        this->put_(id, crop_(x - 1, y - 1, 135, 122, P_BACK));
        continue;
      }
      bool on = this->f_(key, 0) == "1";
      std::string level = this->f_(key, 1);
      int pic = on ? P_LIGHTS + 1 : P_LIGHTS;
      this->put_(id, crop_(x - 1, y - 1, 135, 122, pic) +
                         icon_(x + 44, y + 13, icon_index_(this->f_(key, 3)), on ? 1 : 0) +
                         text_(x + 5, y + 57, 123, 24, 0, on ? rgb(0xFFF6DF) : PALE, pic, 1, this->f_(key, 4)) +
                         text_(x + 5, y + 83, 123, 24, 0, on ? BRIGHT : GREY, pic, 1,
                               !on ? "Wył." : level.empty() || level == "0" ? "Wł." : level + "%"));
      bool more = !level.empty() || this->f_(key, 6) == "1";
      this->zone_add_(x, y, 137, 124, [this, key, i, on]() {
        this->guess_field_(key, 0, on ? "0" : "1");
        this->event_("light_toggle", std::to_string(i));
      }, more ? std::function<void()>([this, i]() {
        this->lamp_ = i;
        this->go_(Screen::LAMP, this->page_);
      }) : nullptr);
    }
    this->dots_(P_LIGHTS, this->page_, pages);
  }

  std::string lamp_key_() const { return this->lamp_ < 0 ? "room" : "light" + std::to_string(this->lamp_); }

  void send_level_(int level, bool last) {
    std::string key = this->lamp_key_();
    this->guess_field_(key, 1, std::to_string(level));
    this->guess_field_(key, 0, "1");
    if (!last && !this->past_(this->level_at_))
      return;
    this->level_at_ = this->now_ + 300;
    this->event_(this->lamp_ < 0 ? "room_level" : "light_level", this->lamp_ < 0 ? "" : std::to_string(this->lamp_),
                 std::to_string(level));
  }

  void send_color_(uint32_t color) {
    char text[8];
    snprintf(text, sizeof(text), "%06x", static_cast<unsigned>(color & 0xFFFFFF));
    this->guess_field_(this->lamp_key_(), 2, text);
    this->guess_field_(this->lamp_key_(), 0, "1");
    this->event_(this->lamp_ < 0 ? "room_color" : "light_color", this->lamp_ < 0 ? "" : std::to_string(this->lamp_), text);
  }

  void slider_(int x, int y, int w, int h, int left, int width) {
    Zone z{x, y, w, h, nullptr, nullptr, 0, false, nullptr};
    this->slide_key_ = this->lamp_key_();
    z.slide = [this, left, width](int at, int, bool last) {
      this->send_level_(std::min(100, std::max(1, (at - left) * 100 / width)), last);
    };
    this->zones_.push_back(z);
  }

  // Five ready colors and the rainbow button. The gold line marks the current one.
  void swatches_(int y, int h, int picture) {
    static const uint32_t COLORS[5] = {0xFFD38A, 0xF4F6FF, 0xFF9A2E, 0xE5383B, 0x8A4DFF};
    std::string now = this->f_(this->lamp_key_(), 2);
    long value = now.empty() ? -1 : strtol(now.c_str(), nullptr, 16);
    int chosen = -1, best = 60;
    for (int i = 0; i < 5 && value >= 0; i++) {
      int d = std::abs(static_cast<int>((value >> 16) & 255) - static_cast<int>((COLORS[i] >> 16) & 255)) +
              std::abs(static_cast<int>((value >> 8) & 255) - static_cast<int>((COLORS[i] >> 8) & 255)) +
              std::abs(static_cast<int>(value & 255) - static_cast<int>(COLORS[i] & 255));
      if (d < best) {
        best = d;
        chosen = i;
      }
    }
    Cmds line = crop_(20, y + h + 3, 412, 4, picture);
    if (chosen >= 0)
      line += fmt_("fill %d,%d,33,3,%u", 20 + chosen * 702 / 10 + 14, y + h + 4, BRIGHT);
    this->put_("chosen", line);
    for (int i = 0; i < 5; i++) {
      uint32_t c = COLORS[i];
      this->zone_add_(16 + i * 702 / 10, y - 6, 70, h + 12, [this, c]() { this->send_color_(c); });
    }
    this->zone_add_(367, y - 6, 76, h + 12, [this]() {
      this->pick_x_ = 50;
      this->pick_y_ = 60;
      this->go_(Screen::COLOR, this->page_);
    });
  }

  void draw_lamp_() {
    std::string key = this->lamp_key_(), level = this->f_(key, 1);
    if (level.empty() != this->lamp_plain_) {
      this->lamp_plain_ = level.empty();
      this->picture_ = -1;  // the slider and the colors appear or disappear
    }
    this->base_(P_LAMP);
    bool on = this->f_(key, 0) == "1";
    this->head_(P_LAMP, this->f_(key, 4), on ? "Włączone" : "Wyłączone");
    this->zone_add_(300, 0, 152, 52, [this, key, on]() {
      this->guess_field_(key, 0, on ? "0" : "1");
      this->event_("light_toggle", std::to_string(this->lamp_));
    });
    if (level.empty()) {
      this->put_("bar", crop_(10, 50, 432, 154, P_BACK));
    } else {
      int percent = on ? std::min(100, atoi(level.c_str())) : 0, w = 268 * percent / 100;
      this->put_("level", text_(16, 52, 144, 66, 2, on ? WHITE : GREY, P_LAMP, 0, std::to_string(percent) + "%"));
      this->put_("bar", crop_(164, 56, w, 58, P_LAMP + 1) + crop_(164 + w, 56, 268 - w, 58, P_LAMP));
      this->slider_(156, 50, 296, 74, 164, 268);
      this->swatches_(146, 48, P_LAMP);
    }
    if (this->f_(key, 6) == "1") {
      this->put_("preset", text_(112, 254, 228, 34, 1, CREAM, P_LAMP, 1, this->f_(key, 5)));
      auto change = [this](const char *by) { this->event_("light_preset", std::to_string(this->lamp_), by); };
      this->zone_add_(14, 212, 88, 92, [change]() { change("-1"); });
      this->zone_add_(350, 212, 88, 92, [change]() { change("1"); });
    } else {
      this->put_("preset", crop_(16, 212, 420, 92, P_BACK));
    }
  }

  void draw_room_() {
    this->lamp_ = -1;
    this->base_(P_ROOM);
    bool on = this->f_("room", 0) == "1";
    int percent = on ? std::min(100, atoi(this->f_("room", 1).c_str())) : 0, at = 26 + 4 * percent;
    this->head_(P_ROOM, "", on ? "Włączone" : "Wyłączone");
    this->put_("level", text_(76, 45, 300, 104, 3, on ? WHITE : GREY, P_ROOM, 1, std::to_string(percent) + "%"));
    int from = std::max(0, (this->knob_ < 0 ? at : this->knob_) - 23);
    this->put_("bar", (this->knob_ == at ? "" : crop_(from, 157, 47, 46, P_ROOM)) + crop_(26, 168, 4 * percent, 24, P_ROOM + 1) +
                          crop_(at, 168, 400 - 4 * percent, 24, P_ROOM) + fmt_("cirs %d,180,21,%u", at, rgb(0xFFF6DF)) +
                          fmt_("cirs %d,180,18,%u", at, rgb(0xD9AE5C)));
    this->knob_ = at;
    this->slider_(0, 146, 452, 72, 26, 400);
    this->swatches_(232, 60, P_ROOM);
  }

  uint32_t picked_() const {
    // the same gradient as in the picture: the rainbow from left to right, fading to white downwards
    float hue = this->pick_x_ / 452.0f * 6, white = this->pick_y_ / 244.0f;
    float x = 1 - std::fabs(std::fmod(hue, 2.0f) - 1), r = 0, g = 0, b = 0;
    switch (static_cast<int>(hue) % 6) {
      case 0: r = 1; g = x; break;
      case 1: r = x; g = 1; break;
      case 2: g = 1; b = x; break;
      case 3: g = x; b = 1; break;
      case 4: r = x; b = 1; break;
      default: r = 1; b = x;
    }
    auto mix = [white](float c) { return static_cast<uint32_t>(std::lround((c + (1 - c) * white) * 255)); };
    return (mix(r) << 16) | (mix(g) << 8) | mix(b);
  }

  void draw_color_() {
    this->base_(P_COLOR);
    uint32_t color = this->picked_();
    int x = this->pick_x_, y = this->pick_y_;
    Cmds erase;
    if (this->mark_x_ >= 0 && this->shown_.count("mark"))
      erase = crop_(std::max(0, this->mark_x_ - 18), std::max(0, this->mark_y_ - 18), 37, 37, P_COLOR);
    this->put_("mark", erase + fmt_("cirs %d,%d,17,%u", x, y, rgb(0x0A0A0B)) + fmt_("cirs %d,%d,15,65535", x, y) +
                           fmt_("cirs %d,%d,11,%u", x, y, rgb(color)));
    this->mark_x_ = x;
    this->mark_y_ = y;
    this->put_("sample", fmt_("fill 103,261,178,42,%u", rgb(color)));
    Zone z{0, 0, 452, 246, nullptr, nullptr, 0, false, nullptr};
    z.slide = [this](int at_x, int at_y, bool) {
      this->pick_x_ = std::min(433, std::max(18, at_x));
      this->pick_y_ = std::min(225, std::max(18, at_y));
      this->dirty_ = true;
    };
    this->slide_key_.clear();
    this->zones_.push_back(z);
    this->zone_add_(0, 248, 92, 72, [this]() { this->back_(); });
    this->zone_add_(292, 248, 160, 72, [this]() {
      this->send_color_(this->picked_());
      this->back_();
    });
  }

  void draw_scenes_() {
    this->base_(P_SCENES);
    int count = atoi(this->raw_("scenes").c_str()), pages = this->pages_("scenes", 9);
    this->page_ = std::min(this->page_, pages - 1);
    this->head_(P_SCENES, "", count ? "" : "Dodaj sceny w menu HA");
    for (int k = 0; k < 9; k++) {
      int i = this->page_ * 9 + k, x = 14 + k % 3 * 1417 / 10, y = 54 + k / 3 * 86;
      std::string id = "t" + std::to_string(k), key = "scene" + std::to_string(i);
      if (i >= count) {
        this->put_(id, crop_(x - 1, y - 1, 135, 80, P_BACK));
        continue;
      }
      bool lit = this->flash_ == i;
      int pic = lit ? P_SCENES + 1 : P_SCENES;
      this->put_(id, crop_(x - 1, y - 1, 135, 80, pic) + icon_(x + 44, y + 7, icon_index_(this->f_(key, 0)), lit ? 3 : 2) +
                         text_(x + 5, y + 47, 123, 24, 0, lit ? DARK : CREAM, pic, 1, this->f_(key, 1)));
      this->zone_add_(x, y, 137, 82, [this, i]() {
        this->flash_start_(i);
        this->event_("scene", std::to_string(i));
      });
    }
    this->dots_(P_SCENES, this->page_, pages);
  }

  void flash_start_(int what) {
    this->flash_ = what;
    this->flash_until_ = this->now_ + 700;
    this->dirty_ = true;
  }

  // mode + action in words
  std::string climate_text_(const std::string &key) const {
    std::string mode = this->f_(key, 0), action = this->f_(key, 1);
    if (mode == "off" || mode.empty()) return "wył.";
    if (action == "heating" || action == "preheating") return "grzeje";
    if (action == "cooling") return "chłodzi";
    if (action == "drying") return "osusza";
    if (action == "fan") return "wentylator";
    if (action == "idle") return "czeka";
    if (mode == "heat") return "grzanie";
    if (mode == "cool") return "chłodzenie";
    if (mode == "dry") return "osuszanie";
    if (mode == "fan_only") return "wentylator";
    return "auto";
  }

  void draw_climate_() {
    this->base_(P_CLIMATE);
    std::string inside = this->f_("start", 0);
    this->head_(P_CLIMATE, "", inside.empty() ? "" : inside + "\xC2\xB0 w pokoju");
    for (int i = 0; i < 2; i++) {
      const char *key = i ? "ac" : "heater";
      int y = i ? 182 : 52;
      std::string id = key;
      if (this->raw_(key).empty()) {
        this->put_(id, crop_(12, y - 2, 426, 126, P_BACK));
        continue;
      }
      bool on = this->f_(key, 0) != "off";
      int pic = on ? P_CLIMATE + 1 : P_CLIMATE;
      this->put_(id, crop_(14, y, 150, 122, pic) +
                         text_(25, y + 56, 132, 32, 1, on ? DARK : rgb(0xE6DCC4), pic, 0, this->f_(key, 6)) +
                         text_(25, y + 87, 132, 24, 0, on ? DARK : PALE, pic, 0, this->climate_text_(key)));
      this->put_(id + "v", text_(245, y + 26, 112, 70, 2, on ? WHITE : PALE, P_CLIMATE, 1, short_deg_(this->f_(key, 2))));
      this->zone_add_(10, y, 156, 124, [this, i]() { this->go_(i ? Screen::AC : Screen::HEATER); });
      this->zone_add_(168, y, 80, 124, [this, i]() { this->step_(i, -1); });
      this->zone_add_(354, y, 90, 124, [this, i]() { this->step_(i, 1); });
    }
    this->dots_(P_CLIMATE);
  }

  static bool in_list_(const std::string &list, const std::string &what) {
    return ("," + list + ",").find("," + what + ",") != std::string::npos;
  }

  void mode_(const char *key, const std::string &mode) {
    this->guess_field_(key, 1, "");
    this->guess_field_(key, 0, mode);
    this->event_("climate_mode", key, mode);
  }

  void draw_heater_() {
    this->base_(P_HEATER);
    std::string mode = this->f_("heater", 0), target = this->f_("heater", 2), current = this->f_("heater", 3);
    bool on = mode != "off";
    this->head_(P_HEATER, this->f_("heater", 6), current.empty() ? "" : "teraz " + current + "\xC2\xB0");
    float low = number_(this->f_("heater", 9), 5), high = number_(this->f_("heater", 10), 30);
    int gold = !on || target.empty() || high <= low
                   ? 0
                   : static_cast<int>(std::lround((number_(target, low) - low) / (high - low) * 44)) + 1;
    for (int k = 0; k < 45; k++) {
      float a = (-135 + k * 6) * 3.14159265f / 180, s = std::sin(a), c = std::cos(a);
      uint16_t color = k < gold ? BRIGHT : LINE;
      Cmds tick;
      for (int side = -1; side <= 1; side++)
        tick += fmt_("line %d,%d,%d,%d,%u", static_cast<int>(std::lround(226 + 71 * s + side * 0.8f * c)),
                     static_cast<int>(std::lround(141 - 71 * c + side * 0.8f * s)),
                     static_cast<int>(std::lround(226 + 84 * s + side * 0.8f * c)),
                     static_cast<int>(std::lround(141 - 84 * c + side * 0.8f * s)), color);
      this->put_("k" + std::to_string(k), tick);
    }
    this->put_("target", text_(171, 98, 110, 58, 2, on ? WHITE : GREY, P_HEATER, 1, short_deg_(target)));
    this->put_("state", text_(176, 156, 100, 24, 0, GOLD_TEXT, P_HEATER, 1, this->climate_text_("heater")));
    this->zone_add_(8, 70, 118, 140, [this]() { this->step_(0, -1); });
    this->zone_add_(326, 70, 126, 140, [this]() { this->step_(0, 1); });
    static const char *const MODES[3] = {"auto", "heat", "off"};
    for (int i = 0; i < 3; i++) {
      std::string m = MODES[i];
      int x = 14 + i * 1447 / 10;
      bool there = in_list_(this->f_("heater", 4), m);
      this->put_("m" + m, crop_(x, 246, 135, 63, !there ? P_BACK : mode == m ? P_HEATER + 1 : P_HEATER));
      if (there)
        this->zone_add_(x - 4, 240, 143, 80, [this, m]() { this->mode_("heater", m); });
    }
  }

  static std::string fan_(const std::string &fan) {
    static const char *const NAMES[][2] = {{"auto", "Auto"}, {"low", "Niski"}, {"medium", "Średni"}, {"mid", "Średni"},
                                           {"high", "Wysoki"}, {"quiet", "Cichy"}, {"silent", "Cichy"},
                                           {"turbo", "Turbo"}, {"max", "Maks."}, {"full", "Maks."}, {"min", "Min."}, {"off", "Wył."}};
    std::string low;
    for (char c : fan)
      low += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    for (auto &name : NAMES) {
      if (low == name[0])
        return name[1];
    }
    return fan;
  }

  void draw_ac_() {
    this->base_(P_AC);
    std::string mode = this->f_("ac", 0), modes = this->f_("ac", 4), fan = this->f_("ac", 5), current = this->f_("ac", 3);
    bool on = mode != "off";
    this->head_(P_AC, this->f_("ac", 6), current.empty() ? this->climate_text_("ac") : "teraz " + current + "\xC2\xB0");
    this->put_("target", text_(110, 58, 104, 70, 2, on ? WHITE : GREY, P_AC, 1, short_deg_(this->f_("ac", 2))));
    this->zone_add_(8, 52, 98, 88, [this]() { this->step_(1, -1); });
    this->zone_add_(218, 52, 98, 88, [this]() { this->step_(1, 1); });
    bool turbo = this->f_("ac", 7) == "1";
    this->put_("turbo", crop_(318, 52, 120, 82, !turbo ? P_BACK : this->flash_ == 99 ? P_AC + 1 : P_AC));
    if (turbo)
      this->zone_add_(318, 52, 134, 88, [this]() {
        this->flash_start_(99);
        this->event_("turbo");
      });
    static const char *const MODES[5] = {"auto", "cool", "dry", "heat", "fan_only"};
    for (int i = 0; i < 5; i++) {
      std::string m = MODES[i];
      if (i == 0 && !in_list_(modes, m))
        m = "heat_cool";
      int x = 14 + i * 862 / 10;
      bool there = in_list_(modes, m);
      this->put_("m" + std::to_string(i), crop_(x, 144, 80, 89, !there ? P_BACK : mode == m ? P_AC + 1 : P_AC));
      if (there)
        this->zone_add_(x - 3, 141, 86, 95, [this, m]() { this->mode_("ac", m); });
    }
    if (fan.empty()) {
      this->put_("fan", crop_(14, 242, 297, 65, P_BACK));
    } else {
      this->put_("fan", text_(90, 269, 144, 32, 1, CREAM, P_AC, 1, fan_(fan)));
      this->zone_add_(8, 238, 74, 82, [this]() { this->event_("climate_fan", "ac", "-1"); });
      this->zone_add_(242, 238, 72, 82, [this]() { this->event_("climate_fan", "ac", "1"); });
    }
    this->put_("off", crop_(318, 242, 120, 65, on ? P_AC : P_BACK));
    if (on)
      this->zone_add_(316, 238, 136, 82, [this]() { this->mode_("ac", "off"); });
  }

  void tabs_() {
    this->zone_add_(0, 0, 56, 54, [this]() { this->go_(Screen::START); });
    this->zone_add_(58, 0, 188, 54, [this]() {
      if (this->screen_ != Screen::TV)
        this->go_(Screen::TV);
    });
    this->zone_add_(248, 0, 204, 54, [this]() {
      if (this->screen_ != Screen::PC)
        this->go_(Screen::PC);
    });
  }

  void draw_tv_() {
    bool on = this->f_("media", 0) == "1";
    int sources = atoi(this->f_("media", 1).c_str());
    std::string name = this->f_("media", 2);
    if (on) {
      this->base_(P_TV);
      std::string line = this->f_("media", 6) == "1" ? "Wyciszony" : this->f_("media", 3);
      if (line.empty() && !this->f_("media", 5).empty())
        line = "Głośność " + this->f_("media", 5) + "%";
      this->put_("name", text_(88, 60, 274, 32, 1, CREAM, P_TV, 1, name));
      this->put_("line", text_(88, 92, 274, 25, 0, GOLD_TEXT, P_TV, 1, line));
      static const char *const TOP[3] = {"prev", "play", "next"}, *const LOW[4] = {"quieter", "louder", "mute", "power"};
      for (int i = 0; i < 3; i++) {
        std::string c = std::string("media_") + TOP[i];
        this->zone_add_(16 + i * 142, 126, 138, 90, [this, c]() { this->event_(c); });
      }
      for (int i = 0; i < 4; i++) {
        std::string c = std::string("media_") + LOW[i];
        this->zone_add_(14 + i * 1065 / 10, 218, 104, 88, [this, c, i]() {
          if (i == 2)
            this->guess_field_("media", 6, this->f_("media", 6) == "1" ? "0" : "1");
          this->event_(c);
        });
      }
      this->put_("arrows", crop_(16, 58, 56, 62, sources > 1 ? P_TV : P_BACK) +
                               crop_(378, 58, 56, 62, sources > 1 ? P_TV : P_BACK));
    } else {
      this->base_(P_TV_OFF);
      this->put_("name", text_(80, 182, 292, 24, 0, GOLD_TEXT, P_TV_OFF, 1, sources ? name : "Dodaj telewizor w menu HA"));
      this->put_("arrows", crop_(16, 58, 56, 62, sources > 1 ? P_TV : P_TV_OFF) +
                               crop_(378, 58, 56, 62, sources > 1 ? P_TV : P_TV_OFF));
      bool can = this->f_("media", 7) == "1";
      this->put_("power", crop_(104, 204, 244, 83, can ? P_TV_OFF : P_BACK));
      if (can)
        this->zone_add_(100, 200, 252, 100, [this]() {
          this->guess_field_("media", 2, "Włączam…", 8000);
          this->event_("media_power");
        });
    }
    if (sources > 1) {
      this->zone_add_(6, 54, 72, 70, [this]() { this->event_("media_prev_source"); });
      this->zone_add_(372, 54, 80, 70, [this]() { this->event_("media_next_source"); });
    }
    this->tabs_();
    this->dots_(this->picture_);
  }

  // This label is a part of the picture, so it has to be painted over first.
  static Cmds wait_text_() {
    return fmt_("fill 98,241,256,32,%u", rgb(0x0A0A0B)) +
           fmt_("xstr 98,241,256,32,1,%u,%u,1,1,1,\"Włączam…\"", BRIGHT, rgb(0x0A0A0B));
  }

  void draw_pc_() {
    if (this->f_("pc", 0) == "1") {
      this->pc_wait_ = 0;
      this->base_(P_PC);
      static const char *const CMDS[3] = {"pc_restart", "pc_logout", "pc_off"};
      for (int i = 0; i < 3; i++) {
        std::string c = CMDS[i];
        int x = 18 + i * 141;
        bool there = this->f_("pc", 2 + i) == "1";
        this->put_(c, crop_(x, 130, 131, 116, there ? P_PC : P_BACK));
        if (there)
          this->zone_add_(x, 130, 131, 116, nullptr, [this, c]() { this->event_(c); }, 1200, true);
      }
    } else {
      this->base_(P_PC_OFF);
      bool can = this->f_("pc", 1) == "1";
      this->put_("text", this->pc_wait_ != 0 ? this->wait_text_()
                         : can              ? crop_(94, 238, 264, 38, P_PC_OFF)
                                            : crop_(94, 238, 264, 38, P_BACK));
      if (can)
        this->zone_add_(130, 56, 192, 230, [this]() {
          this->pc_wait_ = this->now_ + 30000;
          this->dirty_ = true;
          this->event_("pc_on");
        });
    }
    this->tabs_();
    this->dots_(this->picture_);
  }

  void draw_chart_() {
    this->base_(P_CHART);
    this->head_(P_CHART, "");
    float v[48];
    bool have[48];
    float low = 1000, high = -1000;
    int count = 0;
    for (int i = 0; i < 48; i++) {
      std::string one = field(this->history_, i, ',');
      have[i] = this->history_ok_ && !one.empty();
      v[i] = have[i] ? atoi(one.c_str()) / 10.0f : 0;
      if (have[i]) {
        low = std::min(low, v[i]);
        high = std::max(high, v[i]);
        count++;
      }
    }
    static const int BOX_X = 44, BOX_Y = 56, BOX_W = 384, BOX_H = 156;
    if (count < 2) {
      this->put_("graph", text_(50, 116, 372, 34, 1, GOLD_TEXT, P_CHART, 1, this->history_ok_ ? "Brak danych" : "Wczytuję…"));
    } else {
      int bottom = static_cast<int>(std::floor(low - 0.2f)), top = static_cast<int>(std::ceil(high + 0.2f));
      int step = top - bottom > 8 ? 4 : top - bottom > 4 ? 2 : 1;
      auto at_y = [&](float value) {
        return BOX_Y + BOX_H - 4 - static_cast<int>(std::lround((value - bottom) / (top - bottom) * (BOX_H - 8)));
      };
      auto at_x = [&](int i) { return BOX_X + 2 + i * (BOX_W - 8) / 47; };
      Cmds g = crop_(BOX_X, BOX_Y, BOX_W, BOX_H, P_CHART);
      for (int i = 1; i < 48; i++) {
        if (have[i - 1] && have[i]) {
          int y = at_y((v[i - 1] + v[i]) / 2);
          g += fmt_("fill %d,%d,%d,%d,%u", at_x(i - 1), y, at_x(i) - at_x(i - 1), BOX_Y + BOX_H - y, rgb(0x231D12));
        }
      }
      for (int t = bottom; t <= top; t += step)
        g += fmt_("fill %d,%d,%d,1,%u", BOX_X, at_y(t), BOX_W, rgb(0x3B352A));
      for (int i = 1; i < 48; i++) {
        if (!have[i - 1] || !have[i])
          continue;
        for (int k = 0; k < 3; k++)
          g += fmt_("line %d,%d,%d,%d,%u", at_x(i - 1), at_y(v[i - 1]) + k - 1, at_x(i), at_y(v[i]) + k - 1, BRIGHT);
      }
      if (have[47])
        g += fmt_("cirs %d,%d,5,65535", at_x(47), at_y(v[47]));
      this->put_("graph", g);
      Cmds left;
      for (int t = bottom; t <= top; t += step)
        left += text_(2, std::max(50, at_y(t) - 12), 40, 24, 0, SAND, P_CHART, 2, std::to_string(t) + "\xC2\xB0");
      this->put_("scale", left);
      Cmds hours;
      for (int i = 0; i < 5; i++) {
        int hour = (this->clock_.hour + 24 - (4 - i) * 6) % 24, w = i == 0 ? 70 : 48;
        int x = i == 4 ? BOX_X + BOX_W - w + 6 : i == 0 ? BOX_X - 6 : BOX_X + i * BOX_W / 4 - w / 2;
        hours += text_(x, 216, w, 24, 0, SAND, P_CHART, i == 4 ? 2 : i == 0 ? 0 : 1,
                       i == 4 ? "teraz" : i == 0 ? "wczoraj" : std::to_string(hour) + ":00");
      }
      if (this->clock_.valid)
        this->put_("hours", hours);
      this->put_("min", text_(74, 262, 70, 34, 1, WHITE, P_CHART, 1, degrees_(low) + "\xC2\xB0"));
      this->put_("max", text_(368, 262, 66, 34, 1, WHITE, P_CHART, 1, degrees_(high) + "\xC2\xB0"));
    }
    this->put_("now", text_(222, 262, 68, 34, 1, WHITE, P_CHART, 1, deg_(this->f_("start", 0))));
  }

  void draw_service_() {
    this->base_(P_SERVICE);
    this->head_(P_SERVICE, "", this->locked_() ? "Dotyk wróci za " + std::to_string(this->lock_left_) + " s" : "");
    this->put_("wifi", text_(30, 268, 124, 26, 0, CREAM, P_SERVICE, 0, this->wifi));
    this->put_("ip", text_(160, 268, 154, 26, 0, CREAM, P_SERVICE, 0, this->ip));
    this->put_("version", text_(320, 268, 112, 26, 0, CREAM, P_SERVICE, 0, this->version));
    this->zone_add_(14, 54, 207, 83, nullptr, [this]() { if (this->on_restart) this->on_restart(); }, 2000, true);
    this->zone_add_(231, 54, 207, 83, [this]() { if (this->on_restart_screen) this->on_restart_screen(); });
    this->zone_add_(14, 147, 207, 83, nullptr, [this]() { if (this->on_upload) this->on_upload(); }, 2000, true);
    this->zone_add_(231, 147, 207, 83, [this]() {
      this->lock_until_ = this->now_ + 30000;
      this->dirty_ = true;
    });
  }

  std::map<std::string, std::string> vals_;
  std::map<std::string, Guess> guess_;
  std::map<std::string, std::string> shown_;  // commands already on the screen, by part
  std::vector<Zone> zones_;
  Button buttons_[2];
  Steps steps_[2];
  Clock clock_;
  Screen screen_{Screen::SPLASH};
  Zone held_{};
  std::function<void(int, int, bool)> slide_;
  std::string slide_key_, history_, progress_area_;
  uint32_t now_{0}, t0_{0}, last_touch_{0}, ready_at_{0}, level_at_{0}, flash_until_{0}, lock_until_{0}, pc_wait_{0},
      info_at_{0};
  int proto_{0}, page_{0}, lamp_{0}, picture_{-1}, zone_{-1}, progress_{0}, flash_{-1}, last_dim_{-1}, knob_{-1},
      lock_left_{0}, tries_{0};
  int x0_{0}, y0_{0}, x_{0}, y_{0}, pick_x_{50}, pick_y_{60}, mark_x_{-1}, mark_y_{-1};
  bool online_{false}, dirty_{true}, down_{false}, moved_{false}, used_{false}, sliding_{false},
      history_ok_{false}, answered_{false}, lamp_plain_{false};
};

}  // namespace marmur_core
