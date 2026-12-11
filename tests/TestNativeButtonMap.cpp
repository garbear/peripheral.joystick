/*
 * Copyright (C) 2026 Team Kodi
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "buttonmapper/ButtonMapper.h"
#include "buttonmapper/JoystickFamily.h"
#include "storage/xml/ButtonMapXml.h"
#include "storage/xml/DatabaseXml.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>

using namespace JOYSTICK;
using namespace kodi::addon;

namespace
{
class SingleFileDatabase : public CDatabaseXml
{
public:
  explicit SingleFileDatabase(const std::string& path)
    : CDatabaseXml("", false, nullptr, nullptr), file(path, nullptr) {}

  const ButtonMap& GetButtonMap(const Joystick&) override { return file.GetButtonMap(); }
  CButtonMapXml file;
};

JoystickFeature Button(const char* name, unsigned int index)
{
  JoystickFeature feature(name, JOYSTICK_FEATURE_TYPE_SCALAR);
  feature.SetPrimitive(JOYSTICK_SCALAR_PRIMITIVE, DriverPrimitive::CreateButton(index));
  return feature;
}

bool HasButton(const FeatureVector& features, const char* name, unsigned int index)
{
  return std::any_of(features.begin(), features.end(), [&](const JoystickFeature& feature) {
    return feature.Name() == name &&
           feature.Primitive(JOYSTICK_SCALAR_PRIMITIVE) == DriverPrimitive::CreateButton(index);
  });
}
} // namespace

void TestNativeButtonMap(const std::string& path)
{
  constexpr const char* standard = "game.controller.default";
  constexpr const char* other = "game.controller.other";
  std::ofstream(path) << R"(<buttonmap><device name="Pad" provider="GCController">
    <configuration><appearance id="game.controller.other"/></configuration></device></buttonmap>)";

  CJoystickFamilyManager families;
  CButtonMapper mapper(nullptr);
  assert(mapper.Initialize(families));
  auto database = std::make_shared<SingleFileDatabase>(path);
  mapper.RegisterDatabase(database);

  const Joystick joystick("GCController", "Pad");
  const FeatureVector defaults{Button("a", 0), Button("b", 1), Button("x", 2)};
  const ButtonMap profiles{{standard, {Button("a", 9), Button("b", 6), Button("x", 8)}},
                           {other, {Button("cross", 9), Button("circle", 6), Button("square", 8)}}};
  mapper.GetCallbacks()->OnAdd(std::make_shared<CDevice>(), profiles);

  auto resolve = [&](const char* profile) {
    FeatureVector features;
    assert(mapper.GetFeatures(joystick, profile, features, defaults));
    return features;
  };
  const auto native = resolve(standard);
  assert(native.size() == 3 && HasButton(native, "a", 0) && HasButton(native, "b", 1) &&
         HasButton(native, "x", 2));
  const auto derived = resolve(other);
  assert(derived.size() == 3 && HasButton(derived, "cross", 0) && HasButton(derived, "circle", 1) &&
         HasButton(derived, "square", 2));
  assert(database->file.GetButtonMap().empty());

  database->file.MapFeatures(standard, {Button("a", 2)});
  assert(database->file.SaveButtonMap());
  const auto mapped = resolve(standard);
  assert(mapped.size() == 2 && HasButton(mapped, "a", 2) && HasButton(mapped, "b", 1));
  const auto translated = resolve(other);
  assert(translated.size() == 2 && HasButton(translated, "cross", 2) &&
         HasButton(translated, "circle", 1));
  CButtonMapXml reloaded(path, nullptr);
  assert(reloaded.Refresh());
  const auto& explicitBindings = reloaded.GetButtonMap().at(standard);
  assert(explicitBindings.size() == 1 && HasButton(explicitBindings, "a", 2));
  std::remove(path.c_str());
}
