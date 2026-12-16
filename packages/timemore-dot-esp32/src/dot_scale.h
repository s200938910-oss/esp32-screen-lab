#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <Preferences.h>

#include "brew_state.h"
#include "dot_protocol.h"

class DotScale : private NimBLEScanCallbacks {
 public:
  bool begin();
  bool request(Command command, uint32_t id = 0);
  ScaleState snapshot() const;

 private:
  struct Request {
    Command command;
    uint32_t id;
  };
  struct Candidate {
    ble_addr_t address;
    bool knownDot;
  };
  struct SearchTarget {
    ble_addr_t address;
    bool manual;
  };
  struct Packet {
    uint32_t receivedAt;
    uint16_t size;
    uint8_t bytes[182];
  };

  QueueHandle_t requests_ = nullptr;
  QueueHandle_t modeRequests_ = nullptr;
  QueueHandle_t candidates_ = nullptr;
  QueueHandle_t searchTarget_ = nullptr;
  QueueHandle_t packets_ = nullptr;
  QueueHandle_t snapshots_ = nullptr;
  NimBLEScan* scan_ = nullptr;
  NimBLEClient* client_ = nullptr;
  NimBLERemoteCharacteristic* writer_ = nullptr;
  Preferences prefs_;
  dot::Parser parser_;
  ScaleState state_;
  ble_addr_t saved_{};
  bool hasSaved_ = false;
  bool selecting_ = false;
  bool modelReported_ = false;
  bool modelDot_ = false;
  uint8_t unit_ = 0;
  bool unitKnown_ = false;
  uint32_t receivedAt_ = 0;
  uint32_t lastPacketAt_ = 0;
  uint32_t scanAt_ = 0;
  uint32_t directAt_ = 0;
  uint32_t pairAt_ = 0;
  Candidate lastFailed_{};
  uint32_t retryAddressAt_ = 0;
  uint32_t commandAt_ = 0;
  uint32_t pendingId_ = 0;
  Command pendingCommand_ = Command::Tare;
  bool tareAcknowledged_ = false;
  bool tareHadLoad_ = false;
  bool espressoMode_ = true;

  void run();
  void onResult(const NimBLEAdvertisedDevice* device) override;
  void handleRequest(const Request& request);
  void applyMode();
  void setLink(Link link);
  void publish();
  void startScan();
  bool nextCandidate(Candidate& candidate);
  bool connect(const Candidate& candidate);
  void secureLink();
  void rememberPeer(const Candidate& candidate);
  void disconnect();
  void drain();
  void frame(uint8_t op, uint8_t command, const uint8_t* payload, size_t size);
  bool write(uint8_t op, uint8_t command, const uint8_t* payload = nullptr,
             uint8_t size = 0);
  void finish(uint32_t id, Outcome outcome);
};
