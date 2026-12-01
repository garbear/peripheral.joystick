/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "api/udev/DualSenseInputReport.h"

#include <array>
#include <chrono>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <zlib.h>

int main()
{
  int sockets[2];
  assert(socketpair(AF_UNIX, SOCK_DGRAM, 0, sockets) == 0);
  assert(fcntl(sockets[1], F_SETFL, O_NONBLOCK) == 0);

  JOYSTICK::CDualSenseInputReport reader;
  std::array<uint8_t, 13> buttons{};
  std::array<float, 8> axes{};
  JOYSTICK_INPUT_REPORT report{0, 13, buttons.data(), 0, nullptr, 8, axes.data()};
  std::array<uint8_t, 64> packet{1, 127, 127, 126, 122, 0, 0, 178, 8};
  const auto sendPacket = [&] { assert(write(sockets[0], packet.data(), packet.size()) == 64); };

  assert(!reader.Read(sockets[1], report));
  const int64_t lastEmptyUs = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  sendPacket();
  assert(reader.Read(sockets[1], report));
  assert(report.timestamp_us <= lastEmptyUs);
  assert(report.timestamp_us > 0 && buttons[0] == 0 && axes[5] == -1.0f);
  packet[6] = 255;
  packet[8] = 0x28;
  for (int i = 0; i < 100; ++i)
  {
    ++packet[7];
    sendPacket();
    assert(reader.Read(sockets[1], report));
    assert(buttons[0] == 1 && axes[5] == 1.0f);
  }
  sendPacket(); // An unchanged sequence is a replay, even with a new read.
  assert(!reader.Read(sockets[1], report));
  assert(report.timestamp_us == 0);
  assert(!reader.Read(sockets[1], report));

  ++packet[7];
  packet[6] = 0;
  packet[8] = 8;
  sendPacket();
  assert(reader.Read(sockets[1], report));
  assert(buttons[0] == 0 && axes[5] == -1.0f);

  packet[0] = 2;
  ++packet[7];
  sendPacket();
  assert(!reader.Read(sockets[1], report));
  assert(report.timestamp_us == 0);
  JOYSTICK::CDualSenseInputReport wireless(JOYSTICK::CDualSenseInputReport::Transport::Bluetooth);
  std::array<uint8_t, 78> bt{};
  bt[0] = 0x31;
  bt[7] = 255; // R2
  bt[8] = 1;   // This byte stays constant on the Bluetooth controller.
  bt[9] = 0x28; // Cross and neutral d-pad
  const auto sendBluetooth = [&](bool valid) {
    const uint8_t prefix = 0xa1;
    const auto crc = crc32(crc32(0, &prefix, 1), bt.data(), bt.size() - 4);
    for (size_t i = 0; i < 4; ++i)
      bt[bt.size() - 4 + i] = static_cast<uint8_t>(crc >> (8 * i));
    if (!valid)
      bt.back() ^= 1;
    assert(write(sockets[0], bt.data(), bt.size()) == static_cast<ssize_t>(bt.size()));
  };
  assert(!wireless.Read(sockets[1], report));
  for (int seq = 0; seq < 32; ++seq)
  {
    bt[1] = static_cast<uint8_t>((seq << 4) | 1);
    sendBluetooth(true);
    assert(wireless.Read(sockets[1], report));
    assert(buttons[0] == 1 && axes[5] == 1.0f && report.timestamp_us > 0);
  }
  sendBluetooth(true);
  assert(!wireless.Read(sockets[1], report)); // Duplicate
  bt[1] = 1;
  bt[7] = 0;
  bt[9] = 8;
  sendBluetooth(false);
  assert(!wireless.Read(sockets[1], report) && report.timestamp_us == 0);
  sendBluetooth(true);
  assert(wireless.Read(sockets[1], report) && buttons[0] == 0 && axes[5] == -1.0f);
  assert(!wireless.Read(sockets[1], report) && report.timestamp_us == 0);
  close(sockets[0]);
  close(sockets[1]);
  assert(!reader.Read(sockets[1], report));
  assert(report.timestamp_us == 0);
}
