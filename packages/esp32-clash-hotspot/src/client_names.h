#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <freertos/FreeRTOS.h>

class ClientNames {
 public:
  using Name = std::array<char, 64>;

  void observe(const uint8_t* frame, size_t length);
  Name lookup(const uint8_t* mac);

 private:
  struct Entry {
    Name name{};
    uint8_t mac[6]{};
    uint32_t observed = 0;
  };

  portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
  Entry entries[8];
  uint32_t generation = 0;
};
