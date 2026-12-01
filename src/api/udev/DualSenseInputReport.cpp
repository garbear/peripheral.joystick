/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "DualSenseInputReport.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <unistd.h>
#include <zlib.h>

namespace
{
constexpr size_t USB_REPORT_SIZE = 64;
constexpr size_t BT_REPORT_SIZE = 78;
constexpr uint8_t HID_INPUT_PREFIX = 0xa1;
constexpr unsigned int BUTTON_COUNT = 13;
constexpr unsigned int AXIS_COUNT = 8;

// Linux hid-playstation exposes buttons in ascending evdev keycode order.
constexpr std::array<std::pair<unsigned int, unsigned int>, BUTTON_COUNT> BUTTON_BITS{{
    {8, 5}, {8, 6}, {8, 7}, {8, 4}, {9, 0}, {9, 1}, {9, 2},
    {9, 3}, {9, 4}, {9, 5}, {10, 0}, {9, 6}, {9, 7},
}};
constexpr std::array<unsigned int, 6> AXIS_BYTES{{1, 2, 5, 3, 4, 6}};
constexpr std::array<int, 9> HAT_X{{0, 1, 1, 1, 0, -1, -1, -1, 0}};
constexpr std::array<int, 9> HAT_Y{{-1, -1, 0, 1, 1, 1, 0, -1, 0}};

bool ValidBluetoothReport(const uint8_t* packet)
{
  if (packet[0] != 0x31)
    return false;
  const size_t payload = BT_REPORT_SIZE - 4;
  const uLong crc = crc32(crc32(0, &HID_INPUT_PREFIX, 1), packet, payload);
  for (size_t i = 0; i < 4; ++i)
    if (packet[payload + i] != ((crc >> (8 * i)) & 0xff))
      return false;
  return true;
}
}

bool JOYSTICK::CDualSenseInputReport::Read(int fd, JOYSTICK_INPUT_REPORT& report)
{
  report.timestamp_us = 0;
  if (report.button_count != BUTTON_COUNT || !report.buttons || report.hat_count != 0 ||
      report.axis_count != AXIS_COUNT || !report.axes)
    return false;

  // A hidraw read has no timestamp. A packet received after an empty queue
  // is at least as recent as our previous nonblocking read of that queue.
  const int64_t earliestUs = m_lastDrainUs;
  std::array<uint8_t, BT_REPORT_SIZE + 1> packet{};
  std::array<uint8_t, USB_REPORT_SIZE> latest{};
  bool hasReport = false;
  for (;;)
  {
    const auto beforeRead = std::chrono::system_clock::now();
    const ssize_t size = read(fd, packet.data(), packet.size());
    if (size < 0 && errno == EINTR)
      continue;
    if (size < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
    {
      m_lastDrainUs = std::chrono::duration_cast<std::chrono::microseconds>(
                          beforeRead.time_since_epoch()).count();
      break;
    }
    if (size <= 0)
    {
      m_lastDrainUs = 0;
      return false;
    }
    // The Bluetooth header adds a byte ahead of the common controls. Its
    // rolling report number is in the high nibble of that extra byte.
    const bool bluetooth = m_transport == Transport::Bluetooth;
    const auto controls = packet.begin() + (bluetooth ? 1 : 0);
    if ((bluetooth && (size != BT_REPORT_SIZE || !ValidBluetoothReport(packet.data()))) ||
        (!bluetooth && (size != USB_REPORT_SIZE || packet[0] != 1)) ||
        (controls[8] & 0x0f) > 8)
    {
      hasReport = false;
      continue;
    }
    const int sequence = bluetooth ? packet[1] >> 4 : packet[7];
    if (sequence == m_sequence)
      continue;
    m_sequence = sequence;
    std::copy_n(controls, latest.size(), latest.begin());
    hasReport = true;
  }
  if (!hasReport || earliestUs == 0)
    return false;

  for (size_t i = 0; i < BUTTON_BITS.size(); ++i)
    report.buttons[i] = (latest[BUTTON_BITS[i].first] >> BUTTON_BITS[i].second) & 1;
  for (size_t i = 0; i < AXIS_BYTES.size(); ++i)
    report.axes[i] = std::min(1.0f, (latest[AXIS_BYTES[i]] - 127) / 127.0f);
  const unsigned int hat = latest[8] & 0x0f;
  report.axes[6] = static_cast<float>(HAT_X[hat]);
  report.axes[7] = static_cast<float>(HAT_Y[hat]);
  report.timestamp_us = earliestUs;
  return true;
}
