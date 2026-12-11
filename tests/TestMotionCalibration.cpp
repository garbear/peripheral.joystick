/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "storage/Device.h"
#include "storage/xml/ButtonMapXml.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include <tinyxml2.h>

AddonGlobalInterface* kodi::addon::CPrivateBase::m_interface = nullptr;

using namespace JOYSTICK;

void TestNativeButtonMap(const std::string& path);

int main(int argc, char** argv)
{
  if (argc == 3 && std::string(argv[2]) == "native")
  {
    TestNativeButtonMap(argv[1]);
    return 0;
  }
  assert(argc == 2);
  const std::string path = argv[1];
  constexpr const char* profile = "game.controller.default";
  std::ofstream(path) << R"(<buttonmap><device name="Pad" provider="GCController">
    <configuration><appearance id="game.controller.default"/></configuration>
    <controller id="game.controller.default"><feature name="a" button="5"/></controller>
    </device></buttonmap>)";

  CButtonMapXml map(path, nullptr);
  assert(map.Refresh());
  assert(!map.Device()->Configuration().GetMotionCalibration());
  const MotionCalibration calibration{{0.8, 0, -0.6, 0}, {0.12345678901234567, -0.1, 0.2},
                                      0.019876543210987654, 0.0012345678901234567};

  // Opening an existing map and saving it upgrades the motion element.
  std::ofstream(path) << R"(<buttonmap><device name="Pad" provider="GCController">
    <configuration><appearance id="game.controller.default"/>
    <motion neutral="0.8 0 -0.6 0" gyro_bias="0.12345678901234567 -0.1 0.2"
            accelerometer_noise="0.019876543210987654" gyro_noise="0.0012345678901234567"/>
    </configuration>
    <controller id="game.controller.default"><feature name="a" button="5"/></controller>
    </device></buttonmap>)";
  CButtonMapXml legacy(path, nullptr);
  assert(legacy.Refresh());
  const auto& old = legacy.Device()->Configuration().GetMotionCalibration();
  assert(old && old->neutralOrientation == calibration.neutralOrientation &&
         old->gyroBias == calibration.gyroBias &&
         old->accelerometerNoise == calibration.accelerometerNoise && old->gyroNoise == calibration.gyroNoise);
  assert(legacy.SaveButtonMap());
  tinyxml2::XMLDocument xml;
  assert(xml.LoadFile(path.c_str()) == tinyxml2::XML_SUCCESS);
  const auto* motion = xml.RootElement()->FirstChildElement("device")
                           ->FirstChildElement("configuration")->FirstChildElement("motion");
  assert(motion && !motion->FirstAttribute());
  const auto* neutral = motion->FirstChildElement("neutral");
  assert(neutral && neutral->DoubleAttribute("w") == 0.8 && neutral->DoubleAttribute("y") == -0.6);
  assert(motion->FirstChildElement("gyro_bias")->DoubleAttribute("x") == calibration.gyroBias[0]);
  assert(motion->FirstChildElement("accelerometer_noise")->DoubleAttribute("rms") ==
         calibration.accelerometerNoise);
  assert(motion->FirstChildElement("gyro_noise")->DoubleAttribute("rms") == calibration.gyroNoise);

  kodi::addon::JoystickFeature button("b", JOYSTICK_FEATURE_TYPE_SCALAR);
  button.SetPrimitive(JOYSTICK_SCALAR_PRIMITIVE, kodi::addon::DriverPrimitive::CreateButton(7));
  map.MapFeatures(profile, {button});
  map.SetAppearance("game.controller.test");
  map.SetIgnoredPrimitives({kodi::addon::DriverPrimitive::CreateButton(8)});
  assert(map.SaveMotionCalibration(calibration));

  CButtonMapXml reloaded(path, nullptr);
  assert(reloaded.Refresh());
  const auto& stored = reloaded.Device()->Configuration().GetMotionCalibration();
  assert(stored && stored->neutralOrientation == calibration.neutralOrientation &&
         stored->gyroBias == calibration.gyroBias &&
         stored->accelerometerNoise == calibration.accelerometerNoise &&
         stored->gyroNoise == calibration.gyroNoise);
  assert(reloaded.Device()->Configuration().GetAppearance() == profile);
  assert(reloaded.GetButtonMap().at(profile).size() == 1);
  assert(reloaded.Device()->Configuration().GetIgnoredPrimitives().empty());
  assert(map.RevertButtonMap());
  assert(map.Device()->Configuration().GetMotionCalibration());
  assert(map.GetButtonMap().at(profile).size() == 1);
  assert(map.Device()->Configuration().GetAppearance() == profile);
  assert(map.Device()->Configuration().GetIgnoredPrimitives().empty());
  map.MapFeatures(profile, {button});
  assert(map.SaveButtonMap());
  CButtonMapXml saved(path, nullptr);
  assert(saved.Refresh());
  assert(saved.GetButtonMap().at(profile).size() == 2);
  assert(saved.Device()->Configuration().GetMotionCalibration());
  assert(saved.ResetButtonMap(profile));
  CButtonMapXml reset(path, nullptr);
  assert(reset.Refresh());
  assert(reset.GetButtonMap().empty() && reset.Device()->Configuration().GetMotionCalibration());
  assert(reset.SaveMotionCalibration(std::nullopt));
  CButtonMapXml cleared(path, nullptr);
  assert(cleared.Refresh());
  assert(!cleared.Device()->Configuration().GetMotionCalibration());

  // An interrupted write must leave both the connection and the saved calibration intact.
  assert(cleared.SaveMotionCalibration(calibration));
  const std::string temporary = path + ".tmp";
  std::filesystem::create_directory(temporary);
  std::ofstream(temporary + "/occupied").close();
  assert(!cleared.SaveMotionCalibration(std::nullopt));
  assert(cleared.Device()->Configuration().GetMotionCalibration());
  CButtonMapXml afterFailure(path, nullptr);
  assert(afterFailure.Refresh());
  assert(afterFailure.Device()->Configuration().GetMotionCalibration());
  std::filesystem::remove(temporary + "/occupied");
  std::filesystem::remove(temporary);

  const auto device = std::make_shared<CDevice>();
  device->SetProvider("GCController");
  device->SetName("Second pad");
  device->SetButtonCount(16);
  CButtonMapXml motionOnly(path, device, nullptr);
  motionOnly.MapFeatures(profile, {button});
  assert(motionOnly.SaveMotionCalibration(calibration));
  CButtonMapXml fresh(path, nullptr);
  assert(fresh.Refresh());
  assert(fresh.GetButtonMap().empty());
  assert(fresh.Device()->Name() == "Second pad");
  assert(fresh.Device()->Configuration().GetAppearance().empty());
  assert(fresh.Device()->Configuration().GetMotionCalibration());
  assert(motionOnly.RevertButtonMap());
  assert(motionOnly.GetButtonMap().empty());
  assert(motionOnly.Device()->Configuration().GetMotionCalibration());

  for (const char* attributes : {
           R"(neutral="0 0 0 0" gyro_bias="0 0 0" accelerometer_noise="0" gyro_noise="0")",
           R"(neutral="1 0 0 0" gyro_bias="0 0 0" accelerometer_noise="-1" gyro_noise="0")",
           R"(neutral="1 0 0 0" gyro_bias="0 0 NaN" accelerometer_noise="0" gyro_noise="0")",
           R"(neutral="1 0 0 0" gyro_bias="0 0 0junk" accelerometer_noise="0" gyro_noise="0")",
           R"(neutral="1 0 0 0" gyro_bias="0 0 0" gyro_noise="0")"})
  {
    std::ofstream(path) << R"(<buttonmap><device name="Pad" provider="GCController">
      <configuration><appearance id="game.controller.default"/><motion )" << attributes <<
      R"(/></configuration></device></buttonmap>)";
    CButtonMapXml invalid(path, nullptr);
    assert(invalid.Refresh());
    assert(!invalid.Device()->Configuration().GetMotionCalibration());
    assert(invalid.Device()->Configuration().GetAppearance() == profile);
    assert(invalid.GetButtonMap().empty());
  }

  std::ofstream(path) << R"(<buttonmap><device name="Pad" provider="GCController">
    <configuration><appearance id="game.controller.default"/><motion>
      <neutral w="1" x="0" y="0" z="0"/><gyro_bias x="0" y="0"/>
      <accelerometer_noise rms="0"/><gyro_noise rms="0"/>
    </motion></configuration></device></buttonmap>)";
  CButtonMapXml missingAxis(path, nullptr);
  assert(missingAxis.Refresh());
  assert(!missingAxis.Device()->Configuration().GetMotionCalibration());
  assert(missingAxis.Device()->Configuration().GetAppearance() == profile);

  std::remove(path.c_str());
}
