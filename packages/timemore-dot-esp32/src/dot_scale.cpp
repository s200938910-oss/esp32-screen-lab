#include "dot_scale.h"

namespace {
constexpr uint16_t Service = 0xfff0;
constexpr uint16_t Notifications = 0xfff1;
constexpr uint16_t Writes = 0xfff2;
constexpr uint32_t PairMs = 15000;
constexpr uint32_t ReplyMs = 1800;
constexpr uint32_t BondMs = 4200;
constexpr uint32_t DirectRetryMs = 6500;
constexpr float ZeroBand = 0.05f;

ble_addr_t identityAddress(ble_addr_t address) {
  // A resolved advertisement uses the identity address with an HCI identity type.
  if (address.type == BLE_ADDR_PUBLIC_ID || address.type == BLE_ADDR_RANDOM_ID) {
    address.type -= BLE_ADDR_PUBLIC_ID;
  }
  return address;
}

bool samePeer(ble_addr_t a, ble_addr_t b) {
  a = identityAddress(a);
  b = identityAddress(b);
  return ble_addr_cmp(&a, &b) == 0;
}
}

bool DotScale::begin() {
  requests_ = xQueueCreate(4, sizeof(Request));
  modeRequests_ = xQueueCreate(1, sizeof(bool));
  candidates_ = xQueueCreate(8, sizeof(Candidate));
  searchTarget_ = xQueueCreate(1, sizeof(SearchTarget));
  packets_ = xQueueCreate(14, sizeof(Packet));
  snapshots_ = xQueueCreate(1, sizeof(ScaleState));
  if (!requests_ || !modeRequests_ || !candidates_ || !searchTarget_ || !packets_ || !snapshots_)
    return false;
  publish();
  return xTaskCreate([](void* arg) { static_cast<DotScale*>(arg)->run(); },
                     "dot-ble", 6144, this, 2, nullptr) == pdPASS;
}

bool DotScale::request(Command command, uint32_t id) {
  if (command == Command::StandardMode || command == Command::EspressoMode) {
    const bool espresso = command == Command::EspressoMode;
    return modeRequests_ && xQueueOverwrite(modeRequests_, &espresso) == pdTRUE;
  }
  const Request item{command, id};
  return requests_ && xQueueSend(requests_, &item, 0) == pdTRUE;
}

ScaleState DotScale::snapshot() const {
  ScaleState view;
  if (snapshots_) xQueuePeek(snapshots_, &view, 0);
  return view;
}

void DotScale::publish() { xQueueOverwrite(snapshots_, &state_); }

void DotScale::setLink(Link link) {
  state_.link = link;
  publish();
}

void DotScale::run() {
  NimBLEDevice::init("");
  NimBLEDevice::setMTU(185);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  scan_ = NimBLEDevice::getScan();
  scan_->setScanCallbacks(this);
  scan_->setMaxResults(0);
  scan_->setInterval(96);
  scan_->setWindow(80);
  scan_->setScanResponseTimeout(300);
  if (prefs_.begin("dot-link", false)) {
    hasSaved_ = prefs_.isKey("peer") && prefs_.getBytesLength("peer") == sizeof(saved_)
             && prefs_.getBytes("peer", &saved_, sizeof(saved_)) == sizeof(saved_);
  }
  if (hasSaved_) {
    saved_ = identityAddress(saved_);
    Serial.println("DOT 已载入已保存的设备地址");
  }

  for (;;) {
    if (xQueueReceive(modeRequests_, &espressoMode_, 0) == pdTRUE && state_.link == Link::Ready) {
      applyMode();
    }
    Request request;
    if (xQueueReceive(requests_, &request, 0) == pdTRUE) handleRequest(request);
    drain();

    if (state_.link == Link::Ready && (!client_->isConnected() ||
        millis() - state_.sampledAt > 6000)) {
      disconnect();
      setLink(Link::Searching);
      scanAt_ = millis() + 600;
      directAt_ = scanAt_;
      retryAddressAt_ = scanAt_;
    }
    if (pendingId_ && millis() - commandAt_ >= ReplyMs) {
      finish(pendingId_, Outcome::Failed);
    }
    if (selecting_ && millis() - pairAt_ >= PairMs) {
      scan_->stop();
      xQueueReset(candidates_);
      selecting_ = false;
      scanAt_ = millis() + 4000;
      directAt_ = scanAt_;
      setLink(Link::Missed);
    }

    const bool looking = selecting_ || hasSaved_;
    if (looking && state_.link != Link::Ready &&
        int32_t(millis() - scanAt_) >= 0) {
      Candidate candidate;
      const bool discovered = nextCandidate(candidate);
      const bool direct = !discovered && !selecting_ &&
                          int32_t(millis() - directAt_) >= 0;
      if (discovered || direct) {
        if (direct) candidate = {saved_, true};
        if (!connect(candidate)) {
          lastFailed_ = candidate;
          const uint32_t failedAt = millis();
          retryAddressAt_ = failedAt + (selecting_ ? 3500 : 450);
          scanAt_ = failedAt + 300;
          directAt_ = failedAt + DirectRetryMs;
          setLink(Link::Searching);
        }
      } else if (!scan_->isScanning()) {
        startScan();
      }
    }
    delay(8);
  }
}

void DotScale::startScan() {
  const SearchTarget target{saved_, selecting_};
  xQueueOverwrite(searchTarget_, &target);
  scan_->setActiveScan(selecting_);
  setLink(Link::Searching);
  if (!scan_->start(3000)) scanAt_ = millis() + 500;
}

void DotScale::onResult(const NimBLEAdvertisedDevice* device) {
  SearchTarget target;
  if (xQueuePeek(searchTarget_, &target, 0) != pdTRUE || !device->isConnectable()) return;
  const ble_addr_t address = *device->getAddress().getBase();

  if (!target.manual) {
    // Reconnect advertisements can omit the fields used when discovering new scales.
    if (samePeer(target.address, address)) {
      const Candidate found{address, true};
      xQueueSend(candidates_, &found, 0);
    }
    return;
  }

  bool knownDot = false;
  for (uint8_t i = 0; i < device->getManufacturerDataCount(); ++i) {
    const auto data = device->getManufacturerData(i);
    if (data.size() < 4 || uint8_t(data[0]) != 0xff || uint8_t(data[1]) != 0xff)
      continue;
    if (data[2] == 1 || data[2] == 2) {
      if (data[3] != 1) return;
      knownDot = true;
    }
  }
  if (!knownDot && !device->isAdvertisingService(NimBLEUUID(Service))) return;
  const Candidate found{address, knownDot};
  xQueueSend(candidates_, &found, 0);
}

bool DotScale::nextCandidate(Candidate& candidate) {
  bool found = false;
  Candidate incoming;
  while (xQueueReceive(candidates_, &incoming, 0) == pdTRUE) {
    if (!selecting_ && (!hasSaved_ || !samePeer(saved_, incoming.address)))
      continue;
    if (int32_t(millis() - retryAddressAt_) < 0 &&
        samePeer(lastFailed_.address, incoming.address))
      continue;
    if (!found || incoming.knownDot) candidate = incoming;
    found = true;
    if (incoming.knownDot) break;
  }
  return found;
}

void DotScale::handleRequest(const Request& request) {
  if (request.command == Command::Pair) {
    if (selecting_) return;
    disconnect();
    xQueueReset(candidates_);
    selecting_ = true;
    pairAt_ = scanAt_ = millis();
    retryAddressAt_ = pairAt_;
    setLink(Link::Searching);
    return;
  }
  if (!state_.fresh(millis()) || state_.overload || pendingId_) {
    finish(request.id, Outcome::Failed);
    return;
  }

  pendingId_ = request.id;
  pendingCommand_ = request.command;
  commandAt_ = millis();
  tareAcknowledged_ = false;
  tareHadLoad_ = std::fabs(state_.grams) > ZeroBand;
  if (request.command == Command::Tare) {
    const uint8_t zero[2]{};
    if (!write(3, dot::Tare, zero, sizeof(zero))) finish(request.id, Outcome::Failed);
    return;
  }

  const uint8_t timer = request.command == Command::Start ? 1 :
                        request.command == Command::Pause ? 2 : 3;
  if (!write(3, dot::Timer, &timer, 1)) finish(request.id, Outcome::Failed);
}

bool DotScale::connect(const Candidate& candidate) {
  scan_->stop();
  setLink(Link::Connecting);
  xQueueReset(candidates_);
  xQueueReset(packets_);
  parser_.reset();
  modelReported_ = modelDot_ = unitKnown_ = false;
  unit_ = 0;
  state_.sample = 0;

  if (!client_) client_ = NimBLEDevice::createClient();
  if (!client_) return false;
  client_->setConnectTimeout(2500);
  if (!client_->connect(NimBLEAddress(candidate.address))) return false;

  auto service = client_->getService(NimBLEUUID(Service));
  if (service && candidate.knownDot) secureLink();
  if (!client_->isConnected()) {
    disconnect();
    return false;
  }
  auto notify = service ? service->getCharacteristic(NimBLEUUID(Notifications)) : nullptr;
  writer_ = service ? service->getCharacteristic(NimBLEUUID(Writes)) : nullptr;
  if (!notify || !notify->canNotify() || !writer_ ||
      !(writer_->canWrite() || writer_->canWriteNoResponse()) ||
      !notify->subscribe(true, [this](NimBLERemoteCharacteristic*, uint8_t* bytes,
                                      size_t size, bool) {
        if (size == 0 || size > sizeof(Packet::bytes)) return;
        Packet packet{millis(), uint16_t(size), {}};
        memcpy(packet.bytes, bytes, size);
        xQueueSend(packets_, &packet, 0);
      })) {
    disconnect();
    return false;
  }

  write(2, dot::Model);
  write(2, dot::Unit);
  const uint32_t sentAt = millis();
  while (client_->isConnected() && millis() - sentAt < 2400) {
    drain();
    if (modelReported_ && !modelDot_) break;
    if ((modelDot_ || candidate.knownDot) && state_.sample &&
        (unitKnown_ || millis() - sentAt >= 700)) {
      if (!candidate.knownDot) {
        secureLink();
        if (!client_->isConnected()) break;
      }
      xQueueReceive(modeRequests_, &espressoMode_, 0);
      applyMode();
      rememberPeer(candidate);
      selecting_ = false;
      setLink(Link::Ready);
      Serial.println("DOT 已连接");
      return true;
    }
    delay(12);
  }
  disconnect();
  return false;
}

void DotScale::applyMode() {
  state_.espresso = EspressoStage::Idle;
  const uint8_t* payload = espressoMode_ ? dot::EspressoWait : dot::StandardMode;
  if (!write(3, dot::BrewMode, payload, sizeof(dot::StandardMode))) {
    Serial.println("DOT 模式发送失败");
  }
  write(2, dot::BrewMode);
  write(2, dot::Timer);
  publish();
}

void DotScale::secureLink() {
  if (!client_->isConnected()) return;
  if (!client_->getConnInfo().isEncrypted() && !client_->secureConnection(true)) {
    Serial.println("DOT 无法开始蓝牙绑定");
    return;
  }
  const uint32_t startedAt = millis();
  while (client_->isConnected() && millis() - startedAt < BondMs) {
    const auto connection = client_->getConnInfo();
    if (connection.isBonded() &&
        NimBLEDevice::isBonded(NimBLEAddress(identityAddress(*connection.getIdAddress().getBase())))) {
      return;
    }
    drain();
    delay(25);
  }
}

void DotScale::rememberPeer(const Candidate& candidate) {
  const auto connection = client_->getConnInfo();
  const ble_addr_t address = identityAddress(candidate.address);
  const NimBLEAddress identity(identityAddress(*connection.getIdAddress().getBase()));
  const bool bonded = connection.isBonded() && NimBLEDevice::isBonded(identity);
  const bool stable = !identity.isNull() && (identity.isPublic() || identity.isStatic());
  const ble_addr_t peer = bonded && stable ? *identity.getBase() : address;
  if (!hasSaved_ || !samePeer(saved_, peer)) {
    saved_ = peer;
    hasSaved_ = true;
    if (prefs_.putBytes("peer", &saved_, sizeof(saved_)) != sizeof(saved_)) {
      Serial.println("DOT 保存设备地址失败");
    }
  }
  Serial.println(bonded ? "DOT 已保存蓝牙绑定" : "DOT 已连接，蓝牙绑定尚未完成");
}

void DotScale::disconnect() {
  scan_->stop();
  writer_ = nullptr;
  if (client_ && client_->isConnected()) client_->disconnect();
  state_.sample = 0;
  state_.running = false;
  state_.seconds = 0;
  state_.overload = false;
  state_.espresso = EspressoStage::Idle;
  if (pendingId_) finish(pendingId_, Outcome::Failed);
  xQueueReset(packets_);
  parser_.reset();
}

void DotScale::drain() {
  Packet packet;
  while (xQueueReceive(packets_, &packet, 0) == pdTRUE) {
    if (packet.receivedAt - lastPacketAt_ > SampleGapMs) parser_.reset();
    lastPacketAt_ = receivedAt_ = packet.receivedAt;
    parser_.feed(packet.bytes, packet.size, [this](uint8_t op, uint8_t command,
                 const uint8_t* payload, size_t size) { frame(op, command, payload, size); });
  }
}

void DotScale::frame(uint8_t op, uint8_t command, const uint8_t* payload, size_t size) {
  if (command == dot::Model && op != 3 && size) {
    modelReported_ = true;
    modelDot_ = dot::isDotModel(payload, size);
  } else if (command == dot::Unit && op != 3 && size == 1 && payload[0] < 2) {
    if (unit_ != payload[0]) state_.sample = 0;
    unitKnown_ = true;
    unit_ = payload[0];
  } else if (command == dot::BrewMode) {
    if (op == 3 && size == 1) {
      Serial.println(payload[0] == 1 ? "DOT 模式写入成功" : "DOT 模式设置失败");
    } else if (op != 3 && size >= 2) {
      if (payload[0] == dot::EspressoWait[0] && payload[1] <= uint8_t(EspressoStage::Finished)) {
        state_.espresso = static_cast<EspressoStage>(payload[1]);
        state_.espressoResultGrams = state_.espresso == EspressoStage::Finished && size >= 6 ?
            dot::decodeGrams(payload + 2, unit_) : NAN;
      } else {
        state_.espresso = EspressoStage::Idle;
      }
      publish();
    }
  } else if (command == dot::Weight && op != 3 && size >= 8) {
    const auto data = dot::decodeWeight(payload, size, unit_);
    state_.grams = data.grams;
    state_.flow = data.flow;
    state_.seconds = data.clock;
    state_.overload = data.overload;
    state_.sampledAt = receivedAt_;
    ++state_.sample;
    const bool tarePending = pendingId_ && pendingCommand_ == Command::Tare;
    if (tarePending && !state_.overload && std::fabs(state_.grams) <= ZeroBand &&
        (tareAcknowledged_ || tareHadLoad_) && receivedAt_ - commandAt_ < ReplyMs &&
        int32_t(receivedAt_ - commandAt_) >= 0) {
      finish(pendingId_, Outcome::Success);
    } else {
      publish();
    }
  } else if (command == dot::Tare && pendingId_ && pendingCommand_ == Command::Tare &&
             int32_t(receivedAt_ - commandAt_) >= 0) {
    if (size == 1) {
      tareAcknowledged_ = payload[0] == 1;
      if (!tareAcknowledged_) finish(pendingId_, Outcome::Failed);
    }
  } else if (command == dot::Timer && size == 1) {
    const uint8_t response = payload[0];
    if (op != 3 && response <= 3) {
      state_.running = response == 1;
      if (response == 3) state_.seconds = 0;
      publish();
    }
    if (pendingId_ && pendingCommand_ != Command::Tare &&
        int32_t(receivedAt_ - commandAt_) >= 0) {
      const uint8_t expected = pendingCommand_ == Command::Start ? 1 :
                               pendingCommand_ == Command::Pause ? 2 : 3;
      if ((op == 3 && response == 1) || (op != 3 && response == expected)) {
        state_.running = pendingCommand_ == Command::Start;
        if (pendingCommand_ == Command::Reset) state_.seconds = 0;
        finish(pendingId_, Outcome::Success);
      } else if (op == 3) {
        finish(pendingId_, Outcome::Failed);
      }
    }
  }
}

bool DotScale::write(uint8_t op, uint8_t command, const uint8_t* payload, uint8_t size) {
  if (!writer_) return false;
  uint8_t out[10];
  const size_t count = dot::encode(out, op, command, payload, size);
  return writer_->writeValue(out, count, op == 2 ? writer_->canWrite()
                                               : !writer_->canWriteNoResponse());
}

void DotScale::finish(uint32_t id, Outcome outcome) {
  if (pendingId_ == id) pendingId_ = 0;
  state_.resultId = id;
  state_.outcome = outcome;
  publish();
}
