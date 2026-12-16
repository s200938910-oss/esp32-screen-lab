#pragma once

#include <stddef.h>
#include <stdint.h>

namespace UsbLink {
constexpr size_t Mtu = 1500;
enum class Frame : uint8_t { IPv4 = 1, ProxyReady = 2, ProxyDown = 3, Ack = 4, Hello = 5 };
enum class Status { Waiting, ProxyDown, Ready };
using PacketHandler = void (*)(const uint8_t*, size_t);

bool begin();
bool send(Frame type, const uint8_t* data, size_t size);
void poll(PacketHandler onPacket);
Status status();
}
