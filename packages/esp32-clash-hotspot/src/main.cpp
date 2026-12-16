#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <atomic>
#include <dhcpserver/dhcpserver.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <freertos/ringbuf.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>

#include "client_names.h"
#include "device_rates.h"
#include "name_label.h"
#include "touch_panel.h"
#include "usb_link.h"

namespace {
constexpr char Ssid[] = "ESP32-Clash";
constexpr char Password[] = "sun123456";
constexpr int ScreenRotation = 1;
const IPAddress Gateway(192, 168, 73, 1);
const IPAddress Netmask(255, 255, 255, 0);
constexpr uint16_t EthernetHeader = 14;
constexpr uint16_t IPv4Header = 20;
constexpr uint16_t Background = 0x0863;
constexpr uint16_t Panel = 0x10e6;
constexpr uint16_t Muted = 0x9cf4;
constexpr uint16_t Accent = 0x4719;
constexpr uint16_t Yellow = 0xfe68;
constexpr int RateX = 208;
constexpr int RateY = 50;
constexpr int RateWidth = 98;
constexpr int RateHeight = 79;

TFT_eSPI lcd;
ClientNames clientNames;
DeviceRates deviceRates;
TouchPanel touchPanel;
netif* apNetif = nullptr;
std::atomic<esp_netif_t*> apInterface{nullptr};
RingbufHandle_t upstream = nullptr;
std::atomic<bool> macReady{false};
std::atomic<UsbLink::Status> linkStatus{UsbLink::Status::Waiting};
bool ready = false;
bool touchReady = false;

bool clientAddress(const uint8_t* ip) {
  return ip[0] == Gateway[0] && ip[1] == Gateway[1] && ip[2] == Gateway[2] &&
         ip[3] >= 2 && ip[3] < 255;
}

bool unicastIPv4(const uint8_t* frame, size_t length) {
  return frame && length >= EthernetHeader + IPv4Header && !(frame[0] & 1) &&
         frame[12] == 0x08 && frame[13] == 0x00;
}

bool capturePacket(const uint8_t* frame, size_t length) {
  if (!unicastIPv4(frame, length)) return false;
  const uint8_t* ip = frame + EthernetHeader;
  const uint8_t* to = ip + 16;
  if (to[0] == Gateway[0] && to[1] == Gateway[1] && to[2] == Gateway[2]) {
    return false;
  }

  const size_t size = (ip[2] << 8) | ip[3];
  const size_t headerSize = (ip[0] & 15) * 4;
  if (macReady.load() && (ip[0] >> 4) == 4 && headerSize >= IPv4Header &&
      size >= headerSize && size <= UsbLink::Mtu && size <= length - EthernetHeader &&
      clientAddress(ip + 12) && to[0] > 0 && to[0] < 224 && to[0] != 127) {
    if (xRingbufferSend(upstream, ip, size, 0) == pdTRUE) {
      deviceRates.record(frame + 6, DeviceRates::Direction::Upload, size);
    }
  }
  return true;
}

void countDownload(const uint8_t* frame, size_t length) {
  if (!unicastIPv4(frame, length)) return;
  const uint8_t* ip = frame + EthernetHeader;
  const size_t size = (ip[2] << 8) | ip[3];
  if (size >= IPv4Header && size <= length - EthernetHeader && clientAddress(ip + 16) &&
      !(ip[12] == Gateway[0] && ip[13] == Gateway[1] && ip[14] == Gateway[2])) {
    deviceRates.record(frame, DeviceRates::Direction::Download, size);
  }
}

void deliverOnTcpipThread(void* context) {
  auto* packet = static_cast<pbuf*>(context);
  if (macReady.load()) {
    const auto* ip = static_cast<const uint8_t*>(packet->payload);
    ip4_addr_t destination;
    IP4_ADDR(&destination, ip[16], ip[17], ip[18], ip[19]);
    etharp_output(apNetif, packet, &destination);
  }
  pbuf_free(packet);
}

void receivePacket(const uint8_t* ip, size_t size) {
  if (size < IPv4Header || (ip[0] >> 4) != 4 || size != size_t((ip[2] << 8) | ip[3]) ||
      !clientAddress(ip + 16)) return;
  pbuf* packet = pbuf_alloc(PBUF_LINK, size, PBUF_RAM);
  if (!packet) return;
  if (pbuf_take(packet, ip, size) != ERR_OK ||
      tcpip_try_callback(deliverOnTcpipThread, packet) != ERR_OK) pbuf_free(packet);
}

void usbWorker(void*) {
  for (;;) {
    UsbLink::poll(receivePacket);
    const auto status = UsbLink::status();
    macReady.store(status == UsbLink::Status::Ready);
    linkStatus.store(status);
    for (int sent = 0; sent < 8; ++sent) {
      size_t size = 0;
      auto* packet = static_cast<uint8_t*>(xRingbufferReceive(upstream, &size, 0));
      if (!packet) break;
      if (status == UsbLink::Status::Ready) UsbLink::send(UsbLink::Frame::IPv4, packet, size);
      vRingbufferReturnItem(upstream, packet);
    }
    vTaskDelay(1);
  }
}

bool configureAp() {
  WiFi.persistent(false);
  if (!WiFi.softAP(Ssid, Password, 1, false, DeviceRates::Capacity)) return false;
  if (!WiFi.softAPConfig(Gateway, Gateway, Netmask)) return false;
  esp_netif_t* interface = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (!interface) return false;
  for (int tries = 0; tries < 50 && !esp_netif_is_netif_up(interface); ++tries) delay(20);
  if (!esp_netif_is_netif_up(interface)) return false;
  apNetif = static_cast<netif*>(esp_netif_get_netif_impl(interface));
  if (!apNetif) return false;

  uint8_t offer = OFFER_DNS;
  esp_netif_dns_info_t dns{};
  dns.ip.type = ESP_IPADDR_TYPE_V4;
  esp_netif_set_ip4_addr(&dns.ip.u_addr.ip4, 1, 1, 1, 1);
  if (esp_netif_dhcps_stop(interface) != ESP_OK ||
      esp_netif_dhcps_option(interface, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                            &offer, sizeof(offer)) != ESP_OK ||
      esp_netif_set_dns_info(interface, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
      esp_netif_dhcps_start(interface) != ESP_OK) return false;

  apInterface.store(interface);
  return true;
}

void drawBase() {
  lcd.fillScreen(Background);
  lcd.setTextColor(TFT_WHITE, Background);
  lcd.drawString("Wi-Fi Hotspot", 43, 10, 4);
  lcd.drawFastHLine(14, 43, 292, Panel);
  lcd.fillRoundRect(14, 50, RateX - 22, 79, 8, Panel);
  lcd.fillRoundRect(RateX, RateY, RateWidth, RateHeight, 8, Panel);
  lcd.setTextColor(Muted, Panel);
  lcd.drawString("Wi-Fi name", 25, 52, 2);
  lcd.drawString("Password", 25, 87, 2);
  lcd.setTextColor(TFT_WHITE, Panel);
  lcd.drawString(Ssid, 25, 66, 4);
  lcd.drawString(Password, 25, 101, 4);
}

void drawDeviceCount(uint8_t count) {
  char digit[] = {char('0' + count), '\0'};
  lcd.fillRect(14, 9, 24, 28, Background);
  lcd.setTextColor(count ? Accent : Muted, Background);
  lcd.drawCentreString(digit, 24, 10, 4);
}

void drawRate(uint32_t bitsPerSecond, int y, bool upload, uint16_t color) {
  char value[18];
  if (bitsPerSecond >= 1000000) {
    const unsigned long tenths = (bitsPerSecond + 50000) / 100000;
    snprintf(value, sizeof(value), "%lu.%lu Mb/s", tenths / 10, tenths % 10);
  } else {
    const unsigned long rate = (bitsPerSecond + 500) / 1000;
    snprintf(value, sizeof(value), "%lu kb/s", rate);
  }

  const int tip = y + (upload ? 4 : 12);
  const int shoulder = y + 8;
  lcd.drawFastVLine(RateX + 12, y + 4, 9, color);
  lcd.drawLine(RateX + 8, shoulder, RateX + 12, tip, color);
  lcd.drawLine(RateX + 16, shoulder, RateX + 12, tip, color);
  lcd.setTextColor(color, Panel);
  lcd.drawString(value, RateX + 22, y, 2);
}

ClientNames::Name deviceName(const DeviceRates::Reading& reading) {
  if (!reading.device) return {};
  auto label = clientNames.lookup(reading.mac.data());
  if (!label[0]) {
    snprintf(label.data(), label.size(), "MAC %02X:%02X:%02X", unsigned(reading.mac[3]),
             unsigned(reading.mac[4]), unsigned(reading.mac[5]));
  }
  return label;
}

void drawRates(const DeviceRates::Reading& reading, const ClientNames::Name& name) {
  lcd.fillRect(RateX + 6, RateY + 5, RateWidth - 12, RateHeight - 10, Panel);
  lcd.setTextColor(Muted, Panel);
  drawNameLabel(lcd, name[0] ? name.data() : "Speed", RateX + RateWidth / 2,
                RateY + 6, RateWidth - 12, Muted);
  const uint16_t color = reading.device ? TFT_WHITE : Muted;
  drawRate(reading.download, RateY + 27, false, color);
  drawRate(reading.upload, RateY + 49, true, color);
}

void handleTouch(uint32_t now) {
  static uint32_t lastSample = 0;
  static uint32_t lastContact = 0;
  static bool held = false;
  if (!touchReady || now - lastSample < 8) return;
  lastSample = now;
  int x, y;
  if (touchPanel.sample(x, y)) {
    lastContact = now;
    if (!held && x >= RateX && x < RateX + RateWidth && y >= RateY && y < RateY + RateHeight) {
      deviceRates.nextDevice();
    }
    held = true;
  } else if (now - lastContact >= 39) {
    held = false;
  }
}

void showStatus(UsbLink::Status status) {
  const char* label = "Waiting for Mac bridge";
  uint16_t color = Muted;
  if (!ready) {
    label = "Startup failed";
    color = Yellow;
  } else if (status == UsbLink::Status::Ready) {
    label = "Clash connected";
    color = Accent;
  } else if (status == UsbLink::Status::ProxyDown) {
    label = "Clash port unavailable";
    color = Yellow;
  }
  lcd.fillRect(14, 138, 292, 24, Background);
  lcd.fillCircle(20, 149, 4, color);
  lcd.setTextColor(color, Background);
  lcd.drawString(label, 31, 141, 2);
}
}

extern "C" esp_err_t __real_esp_netif_receive(esp_netif_t*, void*, size_t, void*);
extern "C" esp_err_t __real_esp_netif_transmit_wrap(esp_netif_t*, void*, size_t, void*);

extern "C" esp_err_t __wrap_esp_netif_receive(esp_netif_t* interface, void* frame,
                                             size_t length, void* driverBuffer) {
  // Keep ARP, DHCP and local traffic on ESP-NETIF. Only take routed IPv4 frames
  // from the AP receive callback, before lwIP decides how to handle them.
  if (interface == apInterface.load()) {
    const auto* bytes = static_cast<const uint8_t*>(frame);
    clientNames.observe(bytes, length);
    if (capturePacket(bytes, length)) {
      if (driverBuffer) esp_netif_free_rx_buffer(interface, driverBuffer);
      return ESP_OK;
    }
  }
  return __real_esp_netif_receive(interface, frame, length, driverBuffer);
}

extern "C" esp_err_t __wrap_esp_netif_transmit_wrap(esp_netif_t* interface, void* frame,
                                                  size_t length, void* stackBuffer) {
  const esp_err_t result = __real_esp_netif_transmit_wrap(interface, frame, length, stackBuffer);
  if (result == ESP_OK && interface == apInterface.load()) {
    countDownload(static_cast<const uint8_t*>(frame), length);
  }
  return result;
}

void setup() {
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, LOW);
  lcd.init();
  lcd.setRotation(ScreenRotation);
  drawBase();
  drawDeviceCount(0);
  drawRates({}, {});
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);

  touchReady = touchPanel.begin();
  upstream = xRingbufferCreate(16384, RINGBUF_TYPE_NOSPLIT);
  ready = upstream && UsbLink::begin() && configureAp() &&
          xTaskCreate(usbWorker, "hotspot_usb", 4096, nullptr, 2, nullptr) == pdPASS;
  if (!ready) WiFi.mode(WIFI_OFF);
  showStatus(UsbLink::Status::Waiting);
}

void loop() {
  static auto displayed = UsbLink::Status::Waiting;
  static DeviceRates::Reading previous;
  static ClientNames::Name previousName{};
  static uint32_t lastStationRead = 0;
  const uint32_t now = millis();
  const bool refresh = ready && now - lastStationRead >= 200;
  if (refresh) {
    lastStationRead = now;
    wifi_sta_list_t stations{};
    if (esp_wifi_ap_get_sta_list(&stations) == ESP_OK) deviceRates.updateStations(stations, now);
  }
  handleTouch(now);
  const auto reading = deviceRates.reading();
  const auto name = refresh || reading.mac != previous.mac ? deviceName(reading) : previousName;
  if (reading.count != previous.count) drawDeviceCount(reading.count);
  if (reading.count != previous.count || reading.mac != previous.mac || name != previousName ||
      reading.download != previous.download || reading.upload != previous.upload) {
    drawRates(reading, name);
    previous = reading;
    previousName = name;
  }
  const auto status = linkStatus.load();
  if (status != displayed) {
    showStatus(status);
    displayed = status;
  }
  delay(2);
}
