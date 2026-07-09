#include "mitsubishi_cn105_ex.h"
#include "esphome/core/log.h"

namespace esphome::mitsubishi_cn105_ex {

static const char *const TAG = "mitsubishi_cn105_ex";

static constexpr float MIN_TEMPERATURE = 16.0f;
static constexpr float MAX_TEMPERATURE = 31.0f;
static constexpr float TEMPERATURE_STEP = 0.5f;

// NOTE: order must match VERTICAL_VANE_OPTIONS in climate.py
static constexpr std::array<MitsubishiCN105ExClimate::VaneMode, 7> VERTICAL_VANE_MODES{
    MitsubishiCN105ExClimate::VaneMode::SWING,       // "swing"
    MitsubishiCN105ExClimate::VaneMode::AUTO,        // "auto"
    MitsubishiCN105ExClimate::VaneMode::POSITION_1,  // "up"
    MitsubishiCN105ExClimate::VaneMode::POSITION_2,  // "up_center"
    MitsubishiCN105ExClimate::VaneMode::POSITION_3,  // "center"
    MitsubishiCN105ExClimate::VaneMode::POSITION_4,  // "down_center"
    MitsubishiCN105ExClimate::VaneMode::POSITION_5,  // "down"
};

// NOTE: order must match HORIZONTAL_VANE_OPTIONS in climate.py.
// "auto" keeps the legacy component's label for the spread ("<>")
// position, which the native protocol calls LEFT_RIGHT.
static constexpr std::array<MitsubishiCN105ExClimate::WideVaneMode, 7> HORIZONTAL_VANE_MODES{
    MitsubishiCN105ExClimate::WideVaneMode::LEFT_RIGHT,  // "auto"
    MitsubishiCN105ExClimate::WideVaneMode::SWING,       // "swing"
    MitsubishiCN105ExClimate::WideVaneMode::FAR_LEFT,    // "left"
    MitsubishiCN105ExClimate::WideVaneMode::LEFT,        // "left_center"
    MitsubishiCN105ExClimate::WideVaneMode::CENTER,      // "center"
    MitsubishiCN105ExClimate::WideVaneMode::RIGHT,       // "right_center"
    MitsubishiCN105ExClimate::WideVaneMode::FAR_RIGHT,   // "right"
};

template<typename T, size_t N> static std::optional<size_t> index_of(const std::array<T, N> &values, T value) {
  for (size_t i = 0; i < values.size(); i++) {
    if (values[i] == value)
      return i;
  }
  return std::nullopt;
}

void VerticalVaneSelect::control(size_t index) { this->parent_->on_vertical_vane_index(index); }

void HorizontalVaneSelect::control(size_t index) { this->parent_->on_horizontal_vane_index(index); }

void MitsubishiCN105ExClimate::setup() {
  // same keys as the legacy mitsubishi_heatpump component
  this->cool_storage_ = this->make_entity_preference<uint8_t>(1);
  this->heat_storage_ = this->make_entity_preference<uint8_t>(2);
  this->auto_storage_ = this->make_entity_preference<uint8_t>(3);
  this->cool_setpoint_ = load_(this->cool_storage_);
  this->heat_setpoint_ = load_(this->heat_storage_);
  this->auto_setpoint_ = load_(this->auto_storage_);

  MitsubishiCN105Climate::setup();
}

void MitsubishiCN105ExClimate::loop() {
  MitsubishiCN105Climate::loop();
  this->sync_vane_selects_();
  this->sync_action_();
  this->persist_setpoint_if_changed_();
}

climate::ClimateTraits MitsubishiCN105ExClimate::traits() {
  auto traits = MitsubishiCN105Climate::traits();
  traits.set_visual_temperature_step(TEMPERATURE_STEP);
  traits.add_feature_flags(climate::CLIMATE_SUPPORTS_ACTION);
  return traits;
}

void MitsubishiCN105ExClimate::control(const climate::ClimateCall &call) {
  const bool has_temp = call.get_target_temperature().has_value();

  MitsubishiCN105Climate::control(call);

  // On a mode-only change, restore the remembered setpoint for that mode
  // (mirrors how the IR remote keeps one setpoint per mode).
  if (const auto mode = call.get_mode(); mode.has_value() && !has_temp) {
    HpMode hp_mode = HpMode::UNKNOWN;
    switch (*mode) {
      case climate::CLIMATE_MODE_COOL:
        hp_mode = HpMode::COOL;
        break;
      case climate::CLIMATE_MODE_HEAT:
        hp_mode = HpMode::HEAT;
        break;
      case climate::CLIMATE_MODE_HEAT_COOL:
        hp_mode = HpMode::AUTO;
        break;
      default:
        break;
    }
    auto *setpoint = this->setpoint_for_mode_(hp_mode);
    if (setpoint != nullptr && setpoint->has_value()) {
      this->hp_.set_target_temperature(setpoint->value());
      this->target_temperature = setpoint->value();
      this->publish_state();
    }
  }
}

void MitsubishiCN105ExClimate::on_vertical_vane_index(size_t index) {
  if (index >= VERTICAL_VANE_MODES.size())
    return;
  this->last_published_vane_ = VERTICAL_VANE_MODES[index];
  this->hp_.set_vane_mode(this->last_published_vane_);
  if (this->vertical_vane_select_ != nullptr)
    this->vertical_vane_select_->publish_state(index);
}

void MitsubishiCN105ExClimate::on_horizontal_vane_index(size_t index) {
  if (index >= HORIZONTAL_VANE_MODES.size())
    return;
  this->last_published_wide_vane_ = HORIZONTAL_VANE_MODES[index];
  this->hp_.set_wide_vane_mode(this->last_published_wide_vane_);
  if (this->horizontal_vane_select_ != nullptr)
    this->horizontal_vane_select_->publish_state(index);
}

void MitsubishiCN105ExClimate::sync_vane_selects_() {
  const auto &status = this->hp_.status();

  if (this->vertical_vane_select_ != nullptr && status.vane_mode != this->last_published_vane_) {
    if (const auto index = index_of(VERTICAL_VANE_MODES, status.vane_mode)) {
      this->last_published_vane_ = status.vane_mode;
      this->vertical_vane_select_->publish_state(*index);
    }
  }

  if (this->horizontal_vane_select_ != nullptr && status.wide_vane_mode != this->last_published_wide_vane_) {
    if (const auto index = index_of(HORIZONTAL_VANE_MODES, status.wide_vane_mode)) {
      this->last_published_wide_vane_ = status.wide_vane_mode;
      this->horizontal_vane_select_->publish_state(*index);
    }
  }
}

// Same mode+operating -> action mapping as the legacy component; the
// operating flag comes from the vendored driver's 0x06 status packet.
void MitsubishiCN105ExClimate::sync_action_() {
  const bool operating = this->hp_.status().operating;

  climate::ClimateAction action;
  switch (this->mode) {
    case climate::CLIMATE_MODE_HEAT:
      action = operating ? climate::CLIMATE_ACTION_HEATING : climate::CLIMATE_ACTION_IDLE;
      break;
    case climate::CLIMATE_MODE_COOL:
      action = operating ? climate::CLIMATE_ACTION_COOLING : climate::CLIMATE_ACTION_IDLE;
      break;
    case climate::CLIMATE_MODE_HEAT_COOL:
      action = climate::CLIMATE_ACTION_IDLE;
      if (operating) {
        if (this->current_temperature > this->target_temperature) {
          action = climate::CLIMATE_ACTION_COOLING;
        } else if (this->current_temperature < this->target_temperature) {
          action = climate::CLIMATE_ACTION_HEATING;
        }
      }
      break;
    case climate::CLIMATE_MODE_DRY:
      action = operating ? climate::CLIMATE_ACTION_DRYING : climate::CLIMATE_ACTION_IDLE;
      break;
    case climate::CLIMATE_MODE_FAN_ONLY:
      action = climate::CLIMATE_ACTION_FAN;
      break;
    default:
      action = climate::CLIMATE_ACTION_OFF;
  }

  if (action != this->action) {
    this->action = action;
    this->publish_state();
  }
}

void MitsubishiCN105ExClimate::persist_setpoint_if_changed_() {
  const auto &status = this->hp_.status();
  if (!status.power_on || std::isnan(status.target_temperature))
    return;

  auto *setpoint = this->setpoint_for_mode_(status.mode);
  auto *storage = this->storage_for_mode_(status.mode);
  if (setpoint == nullptr || storage == nullptr)
    return;

  if (!setpoint->has_value() || setpoint->value() != status.target_temperature) {
    *setpoint = status.target_temperature;
    save_(status.target_temperature, *storage);
  }
}

std::optional<float> *MitsubishiCN105ExClimate::setpoint_for_mode_(HpMode mode) {
  switch (mode) {
    case HpMode::COOL:
      return &this->cool_setpoint_;
    case HpMode::HEAT:
      return &this->heat_setpoint_;
    case HpMode::AUTO:
      return &this->auto_setpoint_;
    default:
      return nullptr;
  }
}

ESPPreferenceObject *MitsubishiCN105ExClimate::storage_for_mode_(HpMode mode) {
  switch (mode) {
    case HpMode::COOL:
      return &this->cool_storage_;
    case HpMode::HEAT:
      return &this->heat_storage_;
    case HpMode::AUTO:
      return &this->auto_storage_;
    default:
      return nullptr;
  }
}

// Store the number of TEMPERATURE_STEPs above MIN_TEMPERATURE in a byte,
// same encoding (and preference keys) as the legacy component.
void MitsubishiCN105ExClimate::save_(float value, ESPPreferenceObject &storage) {
  if (std::isnan(value))
    return;
  value = clamp(value, MIN_TEMPERATURE, MAX_TEMPERATURE);
  uint8_t steps = static_cast<uint8_t>((value - MIN_TEMPERATURE) / TEMPERATURE_STEP);
  storage.save(&steps);
}

std::optional<float> MitsubishiCN105ExClimate::load_(ESPPreferenceObject &storage) {
  uint8_t steps = 0;
  if (!storage.load(&steps))
    return std::nullopt;
  return MIN_TEMPERATURE + (steps * TEMPERATURE_STEP);
}

void MitsubishiCN105ExClimate::dump_config() {
  MitsubishiCN105Climate::dump_config();
  ESP_LOGCONFIG(TAG, "  Saved setpoints: heat=%.1f cool=%.1f auto=%.1f", this->heat_setpoint_.value_or(NAN),
                this->cool_setpoint_.value_or(NAN), this->auto_setpoint_.value_or(NAN));
  if (this->vertical_vane_select_ != nullptr)
    LOG_SELECT("  ", "Vertical Vane Select", this->vertical_vane_select_);
  if (this->horizontal_vane_select_ != nullptr)
    LOG_SELECT("  ", "Horizontal Vane Select", this->horizontal_vane_select_);
}

}  // namespace esphome::mitsubishi_cn105_ex
