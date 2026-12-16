#include "usb_link.h"

#include <Arduino.h>
#include <esp_log.h>
#include <esp_rom_crc.h>
#include <string.h>

namespace {
using UsbLink::Frame;
using UsbLink::Status;
constexpr uint8_t Boundary = 0x7e;
constexpr uint8_t Escape = 0x7d;
constexpr uint8_t EscapeMask = 0x20;
constexpr uint8_t ProtocolId[] = "C3HOTSPOT/1";
constexpr size_t ProtocolIdSize = sizeof(ProtocolId) - 1;
constexpr size_t CrcSize = 4;
constexpr size_t MaxBody = 1 + UsbLink::Mtu + CrcSize;
constexpr uint32_t HeartbeatTimeoutMs = 3500;
uint8_t received[MaxBody];
uint8_t encoded[2 * MaxBody + 2];
size_t receivedSize = 0;
bool inFrame = false;
bool escaped = false;
Status macStatus = Status::Waiting;
uint32_t lastHeartbeat = 0;
uint32_t lastHello = 0;

void handleFrame(UsbLink::PacketHandler onPacket) {
  if (receivedSize < 1 + CrcSize || escaped) return;
  const size_t bodySize = receivedSize - CrcSize;
  const uint32_t crc = esp_rom_crc32_le(0, received, bodySize);
  for (size_t i = 0; i < CrcSize; ++i) {
    if (received[bodySize + i] != uint8_t(crc >> (8 * i))) return;
  }

  const auto type = static_cast<Frame>(received[0]);
  const uint8_t* data = received + 1;
  const size_t size = bodySize - 1;
  if (type == Frame::IPv4 && UsbLink::status() == Status::Ready) {
    onPacket(data, size);
  } else if ((type == Frame::ProxyReady || type == Frame::ProxyDown) &&
             size == ProtocolIdSize && memcmp(data, ProtocolId, ProtocolIdSize) == 0) {
    lastHeartbeat = millis();
    macStatus = type == Frame::ProxyReady ? Status::Ready : Status::ProxyDown;
    UsbLink::send(Frame::Ack, ProtocolId, ProtocolIdSize);
  }
}

void decodeByte(uint8_t byte, UsbLink::PacketHandler onPacket) {
  if (byte == Boundary) {
    if (inFrame) handleFrame(onPacket);
    receivedSize = 0;
    inFrame = true;
    escaped = false;
  } else if (inFrame) {
    if (!escaped && byte == Escape) {
      escaped = true;
    } else if (receivedSize == MaxBody) {
      inFrame = false;
    } else {
      received[receivedSize++] = escaped ? byte ^ EscapeMask : byte;
      escaped = false;
    }
  }
}
}

bool UsbLink::begin() {
  esp_log_level_set("*", ESP_LOG_NONE);
  if (!USBSerial.setRxBufferSize(8192) || !USBSerial.setTxBufferSize(8192)) return false;
  USBSerial.setTxTimeoutMs(0);
  USBSerial.begin(115200);
  return true;
}

bool UsbLink::send(Frame type, const uint8_t* data, size_t size) {
  const uint8_t frameType = static_cast<uint8_t>(type);
  const uint32_t crc = esp_rom_crc32_le(esp_rom_crc32_le(0, &frameType, 1), data, size);
  size_t written = 0;
  encoded[written++] = Boundary;
  const auto append = [&written](uint8_t byte) {
    if (byte == Boundary || byte == Escape) {
      encoded[written++] = Escape;
      byte ^= EscapeMask;
    }
    encoded[written++] = byte;
  };
  append(frameType);
  for (size_t i = 0; i < size; ++i) append(data[i]);
  for (size_t i = 0; i < CrcSize; ++i) append(uint8_t(crc >> (8 * i)));
  encoded[written++] = Boundary;
  return USBSerial.availableForWrite() >= int(written) &&
         USBSerial.write(encoded, written) == written;
}

void UsbLink::poll(PacketHandler onPacket) {
  uint8_t bytes[512];
  // Keep the packet worker responsive when USB is busy in both directions.
  for (int chunk = 0; chunk < 8; ++chunk) {
    const size_t count = USBSerial.read(bytes, sizeof(bytes));
    if (count == 0) break;
    for (size_t i = 0; i < count; ++i) decodeByte(bytes[i], onPacket);
  }
  const uint32_t now = millis();
  if (status() == Status::Waiting && now - lastHello >= 1000) {
    lastHello = now;
    send(Frame::Hello, ProtocolId, ProtocolIdSize);
  }
}

Status UsbLink::status() {
  return millis() - lastHeartbeat < HeartbeatTimeoutMs ? macStatus : Status::Waiting;
}
