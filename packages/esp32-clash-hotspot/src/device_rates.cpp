#include "device_rates.h"

#include <cstring>

DeviceRates::Device* DeviceRates::find(const uint8_t* mac) {
  for (auto& device : devices) {
    if (device.connected && std::memcmp(device.mac, mac, sizeof(device.mac)) == 0) {
      return &device;
    }
  }
  return nullptr;
}

void DeviceRates::record(const uint8_t* mac, Direction direction, size_t bytes) {
  portENTER_CRITICAL(&countersLock);
  if (auto* device = find(mac)) {
    auto& counter = direction == Direction::Upload ? device->uploaded : device->downloaded;
    counter += bytes;
  }
  portEXIT_CRITICAL(&countersLock);
}

void DeviceRates::updateStations(const wifi_sta_list_t& stations, uint32_t now) {
  portENTER_CRITICAL(&countersLock);
  bool present[Capacity]{};
  for (int i = 0; i < stations.num; ++i) {
    if (const auto* device = find(stations.sta[i].mac)) present[device - devices] = true;
  }
  for (uint8_t i = 0; i < Capacity; ++i) {
    if (devices[i].connected && !present[i]) devices[i] = {};
  }
  for (int i = 0; i < stations.num; ++i) {
    const auto* mac = stations.sta[i].mac;
    if (find(mac)) continue;
    for (auto& device : devices) {
      if (device.connected) continue;
      std::memcpy(device.mac, mac, sizeof(device.mac));
      device.connected = true;
      device.sampledAt = now;
      break;
    }
  }
  for (auto& device : devices) {
    const uint32_t elapsed = now - device.sampledAt;
    if (!device.connected || elapsed < 1000) continue;
    const uint32_t uploaded = device.uploaded - device.lastUploaded;
    const uint32_t downloaded = device.downloaded - device.lastDownloaded;
    device.upload = uint64_t(uploaded) * 8000 / elapsed;
    device.download = uint64_t(downloaded) * 8000 / elapsed;
    device.lastUploaded = device.uploaded;
    device.lastDownloaded = device.downloaded;
    device.sampledAt = now;
  }
  portEXIT_CRITICAL(&countersLock);

  if (!devices[selected].connected) nextDevice();
}

void DeviceRates::nextDevice() {
  for (uint8_t offset = 1; offset <= Capacity; ++offset) {
    const uint8_t slot = (selected + offset) % Capacity;
    if (devices[slot].connected) {
      selected = slot;
      return;
    }
  }
}

DeviceRates::Reading DeviceRates::reading() const {
  Reading result;
  for (uint8_t i = 0; i < Capacity; ++i) {
    if (!devices[i].connected) continue;
    ++result.count;
    if (i == selected) {
      result.device = result.count;
      std::memcpy(result.mac.data(), devices[i].mac, result.mac.size());
      result.upload = devices[i].upload;
      result.download = devices[i].download;
    }
  }
  return result;
}
