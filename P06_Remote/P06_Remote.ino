#include <Arduino.h>
#include <BLE.h>
#include "Board.h"

// 两份 HID 报告。1 是键盘的翻页键，2 是多媒体控制键。
static const uint8_t keymap[] = {
  0x05,0x01, 0x09,0x06, 0xa1,0x01, 0x85,0x01,
  0x05,0x07, 0x19,0xe0, 0x29,0xe7, 0x15,0, 0x25,1,
  0x75,1, 0x95,8, 0x81,2, 0x75,8, 0x95,1, 0x81,1,
  0x19,0, 0x29,0x65, 0x15,0, 0x25,0x65, 0x75,8, 0x95,6, 0x81,0, 0xc0,
  0x05,0x0c, 0x09,0x01, 0xa1,1, 0x85,2, 0x15,0, 0x25,1,
  0x75,1, 0x95,4, 0x09,0xe9, 0x09,0xea, 0x09,0xb6, 0x09,0xb5,
  0x81,2, 0x75,4, 0x95,1, 0x81,1, 0xc0
};

BLECharacteristic keyboard, media;
volatile bool paired = false;
bool slideMode = true;

void setup() {
  Serial.begin(115200);
  board::beginKeys();
  if (!BLE.begin("ESP32-Clicker")) {
    Serial.println("BLE init failed");
    return;
  }
  auto security = BLE.getSecurity();
  security.setAuthenticationMode(true, false, true);
  auto server = BLE.createServer();
  server.onConnect([](BLEServer, const BLEConnInfo &) { paired = true; });
  server.onDisconnect([](BLEServer, const BLEConnInfo &, uint8_t) {
    paired = false;
    BLE.startAdvertising();
  });
  BLEHIDDevice hid(server);
  hid.manufacturer("Desk Lab");
  hid.hidInfo(0,1);
  hid.reportMap(keymap, sizeof(keymap));
  keyboard = hid.inputReport(1);
  media = hid.inputReport(2);
  server.start();
  auto ad = BLE.getAdvertising();
  ad.setAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  ad.setScanResponse(true);
  ad.start();
  Serial.println("Pair ESP32-Clicker. Mode: slides");
}

void sendButton(int i) {
  bool asKey = slideMode && i < 2;
  uint8_t data[8] = {};
  if (asKey) data[2] = i == 0 ? 0x4b : 0x4e;
  else data[0] = uint8_t(1 << ((i + 2) % 4));
  auto &report = asKey ? keyboard : media;
  size_t length = asKey ? 8 : 1;
  report.setValue(data, length);
  report.notify();
  delay(45);
  memset(data, 0, length);
  report.setValue(data, length);
  report.notify();
}

void loop() {
  static bool combo = false;
  if (board::down(2) && board::down(3)) {
    if (!combo) {
      delay(30);
      if (board::down(2) && board::down(3)) {
        slideMode = !slideMode;
        combo = true;
        Serial.println(slideMode ? "Mode: slides" : "Mode: music");
        board::beep(slideMode ? 900 : 1600, 90);
      }
    }
  } else if (!board::down(2) && !board::down(3)) {
    combo = false;
  }
  for (int i = 0; i < 4; ++i) {
    if (board::pressed(i) && paired && !combo) sendButton(i);
  }
  delay(5);
}
