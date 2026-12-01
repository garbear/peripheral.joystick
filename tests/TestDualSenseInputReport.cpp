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
  close(sockets[0]);
  close(sockets[1]);
  assert(!reader.Read(sockets[1], report));
  assert(report.timestamp_us == 0);
}
