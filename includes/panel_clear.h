#pragma once

#include <driver/gpio.h>
#include <esp_rom_sys.h>

// Clears the HUB75 panel's shift registers with the LEDs off, before the driver takes the pins over.
// A soft reset (OTA, restart, watchdog) leaves the panel powered, so its registers still hold the last row.
// The driver's pin setup pulls OE low before any data is sent, which lights that row continuously at full
// current; on this clock the supply dipped and the ESP32 reset with a brownout, on every boot, until safe mode
// left the panel black. Only a power cycle got it out.
namespace panel_clear {

inline void out(int pin, int level) {
  gpio_set_level((gpio_num_t) pin, level);  // before the direction, so the pin never glitches
  gpio_reset_pin((gpio_num_t) pin);
  gpio_set_level((gpio_num_t) pin, level);
  gpio_set_direction((gpio_num_t) pin, GPIO_MODE_OUTPUT);
}

inline void run(int oe, int lat, int clk, std::initializer_list<int> zero_pins, int columns) {
  out(oe, 1);
  out(lat, 0);
  out(clk, 0);
  for (int pin : zero_pins)
    out(pin, 0);
  for (int i = 0; i < columns; i++) {
    gpio_set_level((gpio_num_t) clk, 1);
    esp_rom_delay_us(1);
    gpio_set_level((gpio_num_t) clk, 0);
    esp_rom_delay_us(1);
  }
  gpio_set_level((gpio_num_t) lat, 1);
  esp_rom_delay_us(1);
  gpio_set_level((gpio_num_t) lat, 0);
}

}  // namespace panel_clear
