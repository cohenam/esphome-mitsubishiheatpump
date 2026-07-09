/**
 * mitsubishi_cn105_ex.h
 *
 * Thin extension of ESPHome's native mitsubishi_cn105 climate component.
 * Adds the features the native component doesn't expose yet:
 *   - vertical + horizontal vane position select entities (7 positions each)
 *   - per-mode (cool/heat/auto) setpoint persistence
 *   - 0.5 degC visual setpoint step
 *   - hvac_action (heating/cooling/idle) from the compressor operating flag
 *
 * No protocol code of its own: everything rides the native component's
 * public/protected API. hvac_action needs the fork's vendored copy of
 * mitsubishi_cn105 (see ../mitsubishi_cn105/UPSTREAM.md), which polls the
 * 0x06 operating packet the upstream driver skips. Requires ESPHome
 * 2026.6.0 or greater.
 *
 * License: BSD
 */

#pragma once

#include <array>
#include <cmath>
#include <optional>

#include "esphome/components/mitsubishi_cn105/mitsubishi_cn105_climate.h"
#include "esphome/components/select/select.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"

namespace esphome::mitsubishi_cn105_ex {

class MitsubishiCN105ExClimate;

class VerticalVaneSelect : public select::Select, public Component, public Parented<MitsubishiCN105ExClimate> {
 protected:
  void control(size_t index) override;
};

class HorizontalVaneSelect : public select::Select, public Component, public Parented<MitsubishiCN105ExClimate> {
 protected:
  void control(size_t index) override;
};

class MitsubishiCN105ExClimate : public mitsubishi_cn105::MitsubishiCN105Climate {
 public:
  using VaneMode = mitsubishi_cn105::MitsubishiCN105::VaneMode;
  using WideVaneMode = mitsubishi_cn105::MitsubishiCN105::WideVaneMode;
  using HpMode = mitsubishi_cn105::MitsubishiCN105::Mode;

  void setup() override;
  void loop() override;
  void dump_config() override;

  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;

  void set_vertical_vane_select(VerticalVaneSelect *s) { this->vertical_vane_select_ = s; }
  void set_horizontal_vane_select(HorizontalVaneSelect *s) { this->horizontal_vane_select_ = s; }

  // Called by the selects; index order must match the option lists in climate.py
  void on_vertical_vane_index(size_t index);
  void on_horizontal_vane_index(size_t index);

 protected:
  void sync_vane_selects_();
  void sync_action_();
  void persist_setpoint_if_changed_();
  std::optional<float> *setpoint_for_mode_(HpMode mode);
  ESPPreferenceObject *storage_for_mode_(HpMode mode);

  static void save_(float value, ESPPreferenceObject &storage);
  static std::optional<float> load_(ESPPreferenceObject &storage);

  VerticalVaneSelect *vertical_vane_select_{nullptr};
  HorizontalVaneSelect *horizontal_vane_select_{nullptr};

  // last vane values published to the selects, to publish only on change
  VaneMode last_published_vane_{VaneMode::UNKNOWN};
  WideVaneMode last_published_wide_vane_{WideVaneMode::UNKNOWN};

  // per-mode setpoint persistence (same key scheme as the legacy
  // mitsubishi_heatpump component, so values carry over for an entity
  // with the same object id)
  ESPPreferenceObject cool_storage_;
  ESPPreferenceObject heat_storage_;
  ESPPreferenceObject auto_storage_;
  std::optional<float> cool_setpoint_;
  std::optional<float> heat_setpoint_;
  std::optional<float> auto_setpoint_;
};

}  // namespace esphome::mitsubishi_cn105_ex
