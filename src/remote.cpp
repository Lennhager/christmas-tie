#include "remote.h"

#include <Arduino.h>
#include <BLE.h>

#include "config.h"

namespace {

constexpr uint32_t END_OF_COMMAND_MS = 50;
// Bluefruit Connect's control pad sends "!B", button, 1 or 0, checksum.
constexpr size_t PAD_MESSAGE_LENGTH = 5;

BLEStream uart;

}  // namespace

bool bleBegin() {
  const BTStatus status = uart.begin(BLE_NAME);
  if (!status) Serial.printf("Bluetooth failed: %s\n", status.toString());
  return (bool)status;
}

bool bleIsConnected() { return uart.isConnected(); }

bool bleReadCommand(char *command, size_t size) {
  static char buf[16];
  static size_t len = 0;
  static uint32_t lastByteMs = 0;

  bool complete = false;
  while (!complete && uart.available()) {
    const char ch = uart.read();
    lastByteMs = millis();
    if (ch == '\n' || ch == '\r') {
      complete = len > 0;
    } else {
      if (len < sizeof(buf) - 1) buf[len++] = ch;
      // These come without a newline and may arrive back to back.
      complete = buf[0] == '!' && len == PAD_MESSAGE_LENGTH;
    }
  }
  if (!complete && len > 0 && millis() - lastByteMs >= END_OF_COMMAND_MS) complete = true;
  if (!complete) return false;

  buf[len] = '\0';
  len = 0;
  strlcpy(command, buf, size);
  return true;
}

void blePrint(const char *text) {
  if (uart.isConnected()) uart.write((const uint8_t *)text, strlen(text));
}
