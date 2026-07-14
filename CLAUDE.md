# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Status

**DORMANT as of 2026-07-14.** The whole AC fleet migrated to ESPHome's built-in
[`mitsubishi_cn105`](https://esphome.io/components/climate/mitsubishi_cn105.html)
component (standard `uart` bus, 2400 8E1) — no external component is in use
anymore. Configs live in `~/src/cohenam/homekit/esphome/config/` with the shared
`common/heatpump-base.yaml`.

This repo is kept as a fallback and feature reserve:
- `master` — fixed/validated legacy `mitsubishi_heatpump` platform (rollback
  target; pin commit `bd042c1`).
- `feat/cn105-native-shim` (closed PR #4) — `mitsubishi_cn105_ex`: vane position
  selects + per-mode setpoint persistence on top of the native component.
  Hardware-validated (5-day soak).
- `feat/cn105-hvac-action` (closed PR #5) — adds `hvac_action` via a vendored,
  minimally-patched copy of the native driver (0x06 operating packet). Reviewed,
  never hardware-tested.

Fork of geoffdavis/esphome-mitsubishiheatpump (archived upstream). Alternative
full-featured external component: [echavet/MitsubishiCN105ESPHome](https://github.com/echavet/MitsubishiCN105ESPHome).

## Build Commands

This is an ESPHome external component. The config uses:
```yaml
external_components:
  - source: github://cohenam/esphome-mitsubishiheatpump
```

**Workflow:** Push changes to GitHub, then compile.

```bash
# Push changes
git add -A && git commit -m "message" && git push

# Clean cached component (forces re-download from GitHub)
rm -rf ~/.esphome/external_components

# Compile
esphome compile ~/src/cohenam/homekit/esphome/config/melcloud-omri.yaml

# Upload to device
esphome upload ~/src/cohenam/homekit/esphome/config/melcloud-omri.yaml

# View logs
esphome logs ~/src/cohenam/homekit/esphome/config/melcloud-omri.yaml
```

**For local testing** (without pushing), temporarily change config to:
```yaml
external_components:
  - source:
      type: local
      path: /Users/yogi/src/cohenam/esphome-mitsubishiheatpump/components
```

## Architecture

### Component Structure
```
components/mitsubishi_heatpump/
├── __init__.py              # Empty (package marker only)
├── climate.py               # ESPHome config schema, codegen, and UART setup
├── espmhp.h                 # MitsubishiHeatPump class header
├── espmhp.cpp               # Main implementation (~830 lines)
└── mitsubishi_ac_select.h   # Vane position select component
```

### Key Classes

**MitsubishiHeatPump** (`espmhp.h:45-187`)
- Inherits: `PollingComponent`, `climate::Climate`
- Core methods:
  - `setup()` - Initializes HeatPump library, verifies serial connection
  - `update()` - Polls heatpump (called every `update_interval`)
  - `control()` - Handles climate requests (mode, temp, fan, swing)
  - `traits()` / `config_traits()` - Defines supported features
  - `hpSettingsChanged()` / `hpStatusChanged()` - Callbacks from HeatPump library
  - `set_remote_temperature()` - External temperature sensor integration

**MitsubishiACSelect** (`mitsubishi_ac_select.h`)
- Horizontal/vertical vane position controls exposed as ESPHome select entities

### External Dependency

cohenam/HeatPump Arduino library (mirror of SwiCago/HeatPump, commit `dc898d5ca9579ee50e74a9e334d1a6202aeb0fe8`)
- Handles serial protocol with Mitsubishi units via CN105 connector
- Automatically pulled by ESPHome external_components

## Key Technical Constraints

1. **Direct Hardware UART Required**: Cannot use ESPHome's `uart` component because Mitsubishi units require even parity, which is only available via Arduino's `HardwareSerial`

2. **ESP8266 Limitations**:
   - Only UART0 available
   - Must disable serial logging (`logger: baud_rate: 0`)

3. **ESP32 Options**:
   - Can use UART1 or UART2 to keep logging on UART0
   - Custom `rx_pin`/`tx_pin` supported

4. **Update Interval**: Max 9000ms due to HeatPump library limitations (default 500ms)

5. **Baud Rate**: Default 4800, some units need 2400 or 9600

## Mode Mappings

Climate modes → HeatPump: `HEAT_COOL`→AUTO, `COOL`→COOL, `HEAT`→HEAT, `DRY`→DRY, `FAN_ONLY`→FAN

Fan modes → HeatPump: `DIFFUSE`→QUIET, `LOW`→1, `MEDIUM`→2, `MIDDLE`→3, `HIGH`→4, `AUTO`→AUTO

## Temperature Persistence

Mode-specific setpoints stored via ESPHome entity preferences (`cool_storage`, `heat_storage`, `auto_storage`, keys `make_entity_preference<uint8_t>(1..3)`) - encoded as steps from MIN_TEMPERATURE (16°C) using TEMPERATURE_STEP (0.5°C). Note: the July 2026 migration from `get_object_id_hash()`-based keys reset stored setpoints once; they repopulate on first use of each mode.

## Future Work

- **Migrate to the native `mitsubishi_cn105` component** (in ESPHome core since 2026.4.0) once vane position selects land upstream — track esphome/esphome#16723 (vertical vane select), #16727, #16737. Until then this fork is required for the vane select entities, per-mode setpoint persistence, and 0.5°C setpoint steps used by the fleet.
- Namespace migration (`esphome::mitsubishi_heatpump` instead of global namespace) — deferred; touches climate.py codegen (`cg.global_ns`) as well as both headers.
