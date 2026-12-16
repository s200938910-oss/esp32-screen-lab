#pragma once

#include <array>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>

class DeviceRates {
 public:
  static constexpr uint8_t Capacity = 4;
  enum class Direction { Upload, Download };

  struct Reading {
    uint8_t count = 0;
    uint8_t device = 0;
    std::array<uint8_t, 6> mac{};
    uint32_t upload = 0;
    uint32_t download = 0;
  };

  void record(const uint8_t* mac, Direction direction, size_t bytes);
  void updateStations(const wifi_sta_list_t& stations, uint32_t now);
  void nextDevice();
  Reading reading() const;

 private:
  struct Device {
    uint8_t mac[6]{};
    bool connected = false;
    uint32_t uploaded = 0;
    uint32_t downloaded = 0;
    uint32_t lastUploaded = 0;
    uint32_t lastDownloaded = 0;
    uint32_t sampledAt = 0;
    uint32_t upload = 0;
    uint32_t download = 0;
  };

  Device* find(const uint8_t* mac);

  portMUX_TYPE countersLock = portMUX_INITIALIZER_UNLOCKED;
  Device devices[Capacity];
  uint8_t selected = 0;
};
