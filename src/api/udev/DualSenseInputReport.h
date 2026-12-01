/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <kodi/c-api/addon-instance/peripheral.h>

namespace JOYSTICK
{
class CDualSenseInputReport
{
public:
  enum class Transport { USB, Bluetooth };
  explicit CDualSenseInputReport(Transport transport = Transport::USB) : m_transport(transport) {}
  bool Read(int fd, JOYSTICK_INPUT_REPORT& report);

private:
  Transport m_transport;
  int64_t m_lastDrainUs{0};
  int m_sequence{-1};
};
}
