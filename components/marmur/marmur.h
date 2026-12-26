// The thin layer between ESPHome and core.h.
#pragma once

#include "esphome/components/api/api_server.h"
#include "esphome/components/nextion/nextion.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/application.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "core.h"

namespace esphome::marmur {

class Marmur : public Component {
 public:
  void set_display(nextion::Nextion *display) { this->display_ = display; }
  void set_time(time::RealTimeClock *time) { this->time_ = time; }
  void set_display_power(switch_::Switch *power) { this->power_ = power; }
  void set_relays(switch_::Switch *left, switch_::Switch *right) {
    this->left_ = left;
    this->right_ = right;
  }
  void set_version(const char *version) { this->core_.version = version; }
  void set_tft_baud_rate(uint32_t rate) { this->tft_baud_rate_ = rate; }
  template<typename F> void add_on_command(F &&callback) { this->core_.on_event = std::forward<F>(callback); }

  float get_setup_priority() const override { return setup_priority::LATE; }

  void setup() override {
    this->core_.on_relay_left = [this]() { this->left_->toggle(); };
    this->core_.on_relay_right = [this]() { this->right_->toggle(); };
    this->core_.on_relay_left_off = [this]() { this->left_->turn_off(); };
    this->core_.on_restart = []() { App.safe_reboot(); };
    this->core_.on_restart_screen = [this]() { this->restart_display(); };
    this->core_.on_upload = [this]() { this->upload(); };
  }

  void loop() override {
    if (this->busy_ || this->display_->is_updating())
      return;
    if (this->display_->is_setup() && !this->drawn_) {
      this->drawn_ = true;
      this->core_.display_ready();
    }
    ::marmur_core::Clock clock;
    auto now = this->time_->now();
    if (now.is_valid()) {
      clock.valid = true;
      clock.hour = now.hour;
      clock.minute = now.minute;
      clock.weekday = now.day_of_week - 1;
      clock.day = now.day_of_month;
      clock.month = now.month;
    }
    this->core_.set_online(api::global_api_server != nullptr &&
                           api::global_api_server->is_connected_with_state_subscription());
    this->core_.loop(millis(), clock);
    if (!this->drawn_) {
      this->core_.out.clear();
      return;
    }
    // The display confirms every command. A few on the way at a time never overflow its buffer.
    while (!this->core_.out.empty() && this->display_->queue_size() < 8) {
      this->display_->send_command(this->core_.out.front().c_str());
      this->core_.out.pop_front();
    }
    if (this->core_.out.empty())
      this->fast_.stop();
    else
      this->fast_.start();
  }

  void dump_config() override {
    ESP_LOGCONFIG("marmur", "NSPanel Marmur %s", this->core_.version.c_str());
  }

  void set(const std::string &key, const std::string &value) { this->core_.set(key, value); }

  // press "tp", drag "td", release "tu"; x * 1000 + y
  void touch(const std::string &kind, int value) {
    if (kind.size() == 2 && kind[0] == 't')
      this->core_.touch(kind[1], value / 1000, value % 1000);
  }

  void button(int side, bool pressed) { this->core_.button(side, pressed); }

  void set_local(bool left, bool right) {
    this->core_.local_left = left;
    this->core_.local_right = right;
  }

  void set_info(const std::string &wifi, const std::string &ip) {
    this->core_.wifi = wifi;
    this->core_.ip = ip;
  }

  void restart_display() {
    if (this->busy_)
      return;
    this->busy_ = true;
    this->power_->turn_off();
    this->set_timeout("on", 1500, [this]() { this->power_->turn_on(); });
    this->set_timeout("up", 4500, [this]() {
      // after a restart the display goes back to answering errors only
      this->display_->send_command("bkcmd=3");
      this->drawn_ = false;
      this->busy_ = false;
    });
  }

  // Downloads the screen file and writes it to the display. The panel restarts at the end, also after a failure.
  void upload() {
    if (this->busy_)
      return;
    this->busy_ = true;
    this->core_.out.clear();
    this->fast_.stop();
    this->power_->turn_on();
    ESP_LOGI("marmur", "Wgrywam ekran, to potrwa około 10 minut");
    this->set_timeout("upload", 3000, [this]() { this->try_upload_(1); });
  }

 protected:
#ifdef USE_NEXTION_TFT_UPLOAD
  void try_upload_(int attempt) {
    // returns only after a failure
    if (this->display_->upload_tft(this->tft_baud_rate_, this->display_->is_setup()))
      return;
    if (attempt >= 3) {
      ESP_LOGE("marmur", "Nie udało się wgrać ekranu. Naciśnij przycisk jeszcze raz po restarcie panelu.");
      App.safe_reboot();
      return;
    }
    ESP_LOGW("marmur", "Próba %d nieudana, włączam ekran od nowa", attempt);
    this->power_->turn_off();
    this->set_timeout("on", 2000, [this]() { this->power_->turn_on(); });
    this->set_timeout("upload", 8000, [this, attempt]() { this->try_upload_(attempt + 1); });
  }
#else
  void try_upload_(int) { this->busy_ = false; }
#endif

  ::marmur_core::Core core_;
  nextion::Nextion *display_{nullptr};
  time::RealTimeClock *time_{nullptr};
  switch_::Switch *power_{nullptr}, *left_{nullptr}, *right_{nullptr};
  uint32_t tft_baud_rate_{115200};
  HighFrequencyLoopRequester fast_;
  bool drawn_{false}, busy_{false};
};

class CommandTrigger : public Trigger<std::string, std::string, std::string> {
 public:
  explicit CommandTrigger(Marmur *parent) {
    parent->add_on_command([this](const std::string &cmd, const std::string &slot, const std::string &value) {
      this->trigger(cmd, slot, value);
    });
  }
};

}  // namespace esphome::marmur
