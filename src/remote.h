// Bluetooth LE remote control. The tie shows up as a "UART" (Nordic UART Service), so
// any BLE serial app works, and so will a web page in Chrome on Android.
// Not called ble.h: on Windows that is the same file name as the library's BLE.h.
#pragma once

#include <stddef.h>

bool bleBegin();  // false if Bluetooth could not start

bool bleIsConnected();  // only one phone at a time; the tie is hidden while connected

// Fetches the next command, if a complete one has arrived. Never blocks. Commands end
// with a newline, or a short pause for apps that do not send one.
bool bleReadCommand(char *command, size_t size);

void blePrint(const char *text);  // does nothing when no phone is connected
