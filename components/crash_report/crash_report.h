#pragma once

#include <string>

#include "esphome/core/component.h"

namespace esphome {
namespace crash_report {

/// Remember how far start-up got; the next boot reports it
void mark(uint32_t stage);

class CrashReport : public Component {
 public:
  CrashReport();
  void set_port(uint16_t port) { this->port_ = port; }
  void setup() override;
  void loop() override;
  // After Wi-Fi: lwIP must be running before the socket is opened
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

 protected:
  uint16_t port_{8090};
  int server_{-1};
  uint32_t previous_run_ms_{0};
  uint32_t previous_stage_{0};
  bool previous_run_known_{false};
  std::string report_;
};

}  // namespace crash_report
}  // namespace esphome
