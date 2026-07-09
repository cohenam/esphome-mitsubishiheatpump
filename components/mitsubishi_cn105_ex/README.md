# mitsubishi_cn105_ex

Thin extension of ESPHome's **native** [`mitsubishi_cn105`](https://esphome.io/components/climate/mitsubishi_cn105.html)
climate component (in ESPHome core since 2026.4.0). No SwiCago/HeatPump
library — it subclasses the native component and adds the features it
doesn't expose yet:

- **Vertical + horizontal vane position selects** (7 positions each, same
  option strings as the legacy `mitsubishi_heatpump` component, so existing
  HA automations keep working)
- **Per-mode setpoint persistence** (cool/heat/auto remembered across mode
  changes and reboots, like the IR remote; uses the same preference keys as
  the legacy component, so saved values carry over for an entity with the
  same object id)
- **0.5 °C setpoint steps** (note: whether half degrees survive on the wire
  depends on the unit; the native protocol auto-detects the temperature
  encoding and silently rounds on units that only support whole degrees)
- **`hvac_action`** (heating/cooling/idle in HA), derived from the compressor
  operating flag like the legacy component

The upstream driver never requests the CN105 status packet (`0x06`) that
carries the operating flag and offers no hook to add it, so this repo ships
a vendored copy of `mitsubishi_cn105` (verbatim from ESPHome 2026.6.5 plus a
minimal patch — see [`../mitsubishi_cn105/UPSTREAM.md`](../mitsubishi_cn105/UPSTREAM.md))
that shadows the core component when this repo is used via
`external_components`.

Requires **ESPHome 2026.6.0 or greater** (the native component gained
swing/vane support in 2026.6.0).

## Configuration

Unlike the legacy component, this one uses ESPHome's standard `uart` bus
(even parity is validated at compile time):

```yaml
external_components:
  - source: github://cohenam/esphome-mitsubishiheatpump

# ESP8266: UART0 pins; disable serial logging
logger:
  baud_rate: 0

uart:
  id: hp_uart
  tx_pin: GPIO1
  rx_pin: GPIO3
  baud_rate: 2400        # some units need 4800 or 9600
  parity: EVEN

climate:
  - platform: mitsubishi_cn105_ex
    name: "My Heat Pump"
    uart_id: hp_uart
    supported_swing_modes: BOTH   # OFF | VERTICAL | HORIZONTAL | BOTH
    vertical_vane_select:
      name: Vertical Vane
    horizontal_vane_select:
      name: Horizontal Vane
    # Optional (native component options):
    # update_interval: 1s
    # current_temperature_min_interval: 60s
```

## Migrating from `mitsubishi_heatpump`

1. Replace `platform: mitsubishi_heatpump` with `platform: mitsubishi_cn105_ex`.
2. Add the `uart:` block above (`hardware_uart`/`baud_rate`/`rx_pin`/`tx_pin`
   options move there).
3. `supports: swing_mode: [...]` becomes `supported_swing_modes: BOTH` (one value).
4. `vertical_vane_select` / `horizontal_vane_select` are unchanged.
5. Remote-temperature integration uses the native actions
   (`climate.mitsubishi_cn105.set_remote_temperature`) instead of the
   `set_remote_temperature()` lambda; the operating/idle/ping timeouts have
   no native equivalent.

Keep the same entity `name:` and the per-mode saved setpoints carry over.
