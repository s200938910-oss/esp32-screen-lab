#include "client_names.h"

#include <cstring>

namespace {
constexpr size_t EthernetHeader = 14;
constexpr size_t UdpHeader = 8;
constexpr size_t BootpHeader = 236;
constexpr size_t DnsHeader = 12;

uint16_t read16(const uint8_t* data) {
  return (uint16_t(data[0]) << 8) | data[1];
}

bool same(const uint8_t* a, const uint8_t* b, size_t size) {
  return std::memcmp(a, b, size) == 0;
}

bool copyLabel(ClientNames::Name& name, const uint8_t* label, size_t length) {
  while (length && label[length - 1] == ' ') --length;
  if (!length || length >= name.size() || label[0] == ' ') return false;
  for (size_t i = 0; i < length; ++i) {
    if (label[i] < ' ' || label[i] == 127) return false;
  }
  name.fill('\0');
  std::memcpy(name.data(), label, length);
  return true;
}

bool dhcpName(const uint8_t* data, size_t size, const uint8_t* mac, ClientNames::Name& name) {
  constexpr uint8_t Cookie[] = {0x63, 0x82, 0x53, 0x63};
  if (size < BootpHeader + sizeof(Cookie) || data[0] != 1 || data[1] != 1 || data[2] != 6 ||
      !same(data + 28, mac, 6) || !same(data + BootpHeader, Cookie, sizeof(Cookie))) return false;

  ClientNames::Name fqdn{};
  bool foundFqdn = false;
  for (size_t offset = BootpHeader + sizeof(Cookie); offset < size;) {
    const uint8_t option = data[offset++];
    if (option == 255) break;
    if (option == 0) continue;
    if (offset == size) return false;
    const size_t length = data[offset++];
    if (length > size - offset) return false;
    const uint8_t* value = data + offset;
    if (option == 12 && copyLabel(name, value, length)) return true;
    if (option == 81 && length > 3) {
      if (value[0] & 4) {
        const size_t labelLength = value[3];
        if (labelLength < 64 && labelLength <= length - 4) {
          foundFqdn = copyLabel(fqdn, value + 4, labelLength);
        }
      } else {
        const auto* dot = static_cast<const uint8_t*>(std::memchr(value + 3, '.', length - 3));
        foundFqdn = copyLabel(fqdn, value + 3, dot ? size_t(dot - (value + 3)) : length - 3);
      }
    }
    offset += length;
  }
  if (foundFqdn) name = fqdn;
  return foundFqdn;
}

struct DnsName {
  const uint8_t* firstLabel = nullptr;
  uint8_t firstLength = 0;
  bool local = false;
};

bool decodeDnsName(const uint8_t* data, size_t size, size_t& offset, DnsName& name) {
  size_t cursor = offset;
  bool jumped = false;
  unsigned labels = 0;
  size_t decodedLength = 0;
  for (unsigned steps = 0; steps < 128 && cursor < size; ++steps) {
    const size_t labelOffset = cursor;
    const uint8_t length = data[cursor++];
    if (length == 0) {
      if (!jumped) offset = cursor;
      name.local = name.local && labels == 2;
      return true;
    }
    if ((length & 0xc0) == 0xc0) {
      if (cursor >= size) return false;
      const size_t pointer = (size_t(length & 0x3f) << 8) | data[cursor];
      if (pointer < DnsHeader || pointer >= labelOffset) return false;
      if (!jumped) offset = cursor + 1;
      jumped = true;
      cursor = pointer;
      continue;
    }
    if (length > 63 || length > size - cursor || decodedLength + length + 1 >= 255) return false;
    decodedLength += length + 1;
    if (labels == 0) {
      name.firstLabel = data + cursor;
      name.firstLength = length;
    } else if (labels == 1 && length == 5) {
      name.local = true;
      for (size_t i = 0; i < 5; ++i) {
        if ((data[cursor + i] | 0x20) != "local"[i]) name.local = false;
      }
    }
    ++labels;
    cursor += length;
  }
  return false;
}

bool multicastDnsName(const uint8_t* data, size_t size, const uint8_t* source,
                      size_t addressSize, ClientNames::Name& name) {
  if (size < DnsHeader || !(data[2] & 0x80)) return false;
  size_t offset = DnsHeader;
  const unsigned questions = read16(data + 4);
  const unsigned records = unsigned(read16(data + 6)) + read16(data + 8) + read16(data + 10);
  for (unsigned i = 0; i < questions; ++i) {
    DnsName query;
    if (!decodeDnsName(data, size, offset, query) || size - offset < 4) return false;
    offset += 4;
  }
  for (unsigned i = 0; i < records; ++i) {
    DnsName host;
    if (!decodeDnsName(data, size, offset, host) || size - offset < 10) return false;
    const uint16_t type = read16(data + offset);
    const uint16_t klass = read16(data + offset + 2) & 0x7fff;
    const size_t length = read16(data + offset + 8);
    offset += 10;
    if (length > size - offset) return false;
    const uint16_t addressType = addressSize == 4 ? 1 : 28;
    if (type == addressType && klass == 1 && host.local && length == addressSize &&
        same(data + offset, source, addressSize) && copyLabel(name, host.firstLabel, host.firstLength)) {
      return true;
    }
    offset += length;
  }
  return false;
}

bool frameName(const uint8_t* frame, size_t size, ClientNames::Name& name) {
  if (!frame || size < EthernetHeader + 20 + UdpHeader || (frame[6] & 1)) return false;
  const uint8_t* ip = frame + EthernetHeader;
  size -= EthernetHeader;
  const uint16_t etherType = read16(frame + 12);
  const uint8_t* source;
  size_t addressSize, header, total;
  if (etherType == 0x0800 && ip[9] == 17 && (read16(ip + 6) & 0x3fff) == 0) {
    source = ip + 12;
    addressSize = 4;
    header = (ip[0] & 15) * 4;
    total = read16(ip + 2);
    if ((ip[0] >> 4) != 4 || header < 20) return false;
  } else if (etherType == 0x86dd && size >= 40 + UdpHeader && ip[6] == 17) {
    if ((ip[0] >> 4) != 6) return false;
    source = ip + 8;
    addressSize = 16;
    header = 40;
    total = header + read16(ip + 4);
  } else {
    return false;
  }
  if (total > size || total < header + UdpHeader) return false;
  const uint8_t* udp = ip + header;
  const size_t length = read16(udp + 4);
  if (length < UdpHeader || length > total - header) return false;
  const uint16_t sourcePort = read16(udp);
  const uint16_t destPort = read16(udp + 2);
  const uint8_t* payload = udp + UdpHeader;
  if (addressSize == 4 && sourcePort == 68 && destPort == 67) {
    return dhcpName(payload, length - UdpHeader, frame + 6, name);
  }
  if (sourcePort == 5353 && destPort == 5353) {
    return multicastDnsName(payload, length - UdpHeader, source, addressSize, name);
  }
  return false;
}
}

void ClientNames::observe(const uint8_t* frame, size_t length) {
  Name name{};
  if (!frameName(frame, length, name)) return;
  const uint8_t* mac = frame + 6;
  portENTER_CRITICAL(&lock);
  Entry* chosen = &entries[0];
  for (auto& entry : entries) {
    if (entry.name[0] && same(entry.mac, mac, sizeof(entry.mac))) {
      chosen = &entry;
      break;
    }
    if (!entry.name[0] || (chosen->name[0] && generation - entry.observed > generation - chosen->observed)) {
      chosen = &entry;
    }
  }
  chosen->name = name;
  std::memcpy(chosen->mac, mac, sizeof(chosen->mac));
  chosen->observed = ++generation;
  portEXIT_CRITICAL(&lock);
}

ClientNames::Name ClientNames::lookup(const uint8_t* mac) {
  Name found{};
  portENTER_CRITICAL(&lock);
  for (const auto& entry : entries) {
    if (entry.name[0] && same(entry.mac, mac, sizeof(entry.mac))) {
      found = entry.name;
      break;
    }
  }
  portEXIT_CRITICAL(&lock);
  return found;
}
