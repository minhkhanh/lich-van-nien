#include "crash_report.h"

#include <esp_app_desc.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <fcntl.h>
#include <lwip/sockets.h>

#include "esphome/components/esp32/crash_handler.h"
#include "esphome/components/logger/logger.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace crash_report {

static const char *const TAG = "crash_report";
// Set only while the record is being logged; the callback itself can't be removed again
static std::string *capture = nullptr;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

// How long this run has lasted, kept in RTC memory over a reset (not over a power cycle)
static constexpr uint32_t RUN_MAGIC = 0x52554E31;
struct RunRecord {
  uint32_t magic;
  uint32_t ms;
  uint32_t stage;
};
static RTC_NOINIT_ATTR RunRecord run_record;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

void mark(uint32_t stage) {
  run_record.stage = stage;
  run_record.ms = millis();
}

CrashReport::CrashReport() {
  this->previous_run_known_ = run_record.magic == RUN_MAGIC;
  this->previous_run_ms_ = run_record.ms;
  this->previous_stage_ = run_record.stage;
  mark(0);
  run_record.magic = RUN_MAGIC;
}

void CrashReport::setup() {
  char line[96];
  const esp_app_desc_t *app = esp_app_get_description();
  // esp_reset_reason(): 1 power on, 3 software, 4 panic, 5-7 watchdogs, 9 brownout
  snprintf(line, sizeof(line), "reset reason %d, elf %02x%02x%02x%02x\n", (int) esp_reset_reason(),
           app->app_elf_sha256[0], app->app_elf_sha256[1], app->app_elf_sha256[2], app->app_elf_sha256[3]);
  this->report_ = line;
  if (this->previous_run_known_) {
    snprintf(line, sizeof(line), "previous run: stage %lu, last seen at %lu ms\n", (unsigned long) this->previous_stage_,
             (unsigned long) this->previous_run_ms_);
    this->report_ += line;
  }
#ifdef USE_ESP32_CRASH_HANDLER
  if (esp32::crash_handler_has_data()) {
    logger::global_logger->add_log_callback(
        this, [](void *, uint8_t, const char *tag, const char *message, size_t len) {
          if (capture != nullptr && strcmp(tag, esp32::CRASH_LOG_TAG) == 0) {
            capture->append(message, len);
            capture->push_back('\n');
          }
        });
    capture = &this->report_;
    esp32::crash_handler_log();
    capture = nullptr;
  } else {
    this->report_ += "no crash record\n";
  }
#endif

  this->server_ = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(this->port_);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (this->server_ < 0 || bind(this->server_, (sockaddr *) &addr, sizeof(addr)) != 0 ||
      listen(this->server_, 1) != 0) {
    ESP_LOGE(TAG, "Can't listen on port %u", this->port_);
    this->mark_failed();
    return;
  }
  fcntl(this->server_, F_SETFL, O_NONBLOCK);
}

void CrashReport::loop() {
  run_record.ms = millis();
  int client = accept(this->server_, nullptr, nullptr);
  if (client < 0)
    return;
  char line[48];
  snprintf(line, sizeof(line), "uptime %lu s\n", (unsigned long) (millis() / 1000));
  std::string text = line + this->report_;
  send(client, text.data(), text.size(), MSG_DONTWAIT);
  shutdown(client, SHUT_WR);
  close(client);
}

}  // namespace crash_report
}  // namespace esphome
