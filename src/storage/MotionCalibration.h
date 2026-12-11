/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <array>

namespace JOYSTICK
{
  enum class CalibrationReadResult { FOUND, NOT_FOUND, FAILED };

  struct MotionCalibration
  {
    // Unit quaternion (w, x, y, z) from resting body axes to a gravity-aligned frame.
    std::array<double, 4> neutralOrientation;
    // Stationary angular rate in sensor axes (x, y, z), in rad/s.
    std::array<double, 3> gyroBias;
    // RMS magnitude of fluctuations about each sensor's mean, in m/s² and rad/s.
    double accelerometerNoise;
    double gyroNoise;

    bool IsValid() const;
  };
}
