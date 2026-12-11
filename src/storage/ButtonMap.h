/*
 *  Copyright (C) 2015-2021 Garrett Brown
 *  Copyright (C) 2015-2021 Team Kodi
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */

#pragma once

#include "MotionCalibration.h"
#include "StorageTypes.h"
#include "buttonmapper/ButtonMapTypes.h"

#include <chrono>
#include <optional>
#include <set>
#include <stdint.h>
#include <string>

namespace JOYSTICK
{
  class IControllerHelper;

  class CButtonMap
  {
  public:
    CButtonMap(const std::string& strResourcePath, IControllerHelper *controllerHelper);
    CButtonMap(const std::string& strResourcePath, const DevicePtr& device, IControllerHelper *controllerHelper);

    virtual ~CButtonMap(void) { }

    const std::string& Path(void) const { return m_strResourcePath; }

    const DevicePtr& Device(void) const { return m_device; }

    bool IsValid(void) const;

    const ButtonMap& GetButtonMap();

    void MapFeatures(const std::string& controllerId, const FeatureVector& features);

    void SetAppearance(const std::string& controllerId);
    void SetIgnoredPrimitives(const PrimitiveVector& primitives);
    bool SaveMotionCalibration(const std::optional<MotionCalibration>& motion);

    bool SaveButtonMap();

    bool RevertButtonMap();

    bool ResetButtonMap(const std::string& controllerId);

    bool Refresh(void);

  protected:
    virtual bool Load(void) = 0;
    virtual bool Save(const CDevice& device, const ButtonMap& buttonMap) const = 0;

    static void MergeFeature(const kodi::addon::JoystickFeature& feature, FeatureVector& features, const std::string& controllerId);

    static void Sanitize(FeatureVector& features, const std::string& controllerId);

    // Construction parameter
    IControllerHelper *const m_controllerHelper;

    const std::string m_strResourcePath;
    DevicePtr         m_device;
    DevicePtr         m_originalDevice;
    ButtonMap         m_buttonMap;
    ButtonMap         m_originalButtonMap;

  private:
    void BeginEdit();

    std::chrono::steady_clock::time_point m_timestamp;
  };
}
