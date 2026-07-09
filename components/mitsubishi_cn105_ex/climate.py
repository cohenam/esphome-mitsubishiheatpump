import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import climate, select, uart
from esphome.components.climate import validate_climate_swing_mode

# Importing the native platform module (rather than re-declaring its class)
# also runs its @automation.register_action decorators, so the
# climate.mitsubishi_cn105.set/clear_remote_temperature actions work with
# this platform's entities too.
from esphome.components.mitsubishi_cn105.climate import MitsubishiCN105Climate
from esphome.const import (
    CONF_ID,
    CONF_SUPPORTED_SWING_MODES,
    CONF_UPDATE_INTERVAL,
)

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["mitsubishi_cn105", "climate", "select"]

CONF_CURRENT_TEMPERATURE_MIN_INTERVAL = "current_temperature_min_interval"
CONF_VERTICAL_VANE_SELECT = "vertical_vane_select"
CONF_HORIZONTAL_VANE_SELECT = "horizontal_vane_select"

# NOTE: option order must match VERTICAL_VANE_MODES / HORIZONTAL_VANE_MODES
# in mitsubishi_cn105_ex.cpp. Option strings match the legacy
# mitsubishi_heatpump component so HA automations keep working.
VERTICAL_VANE_OPTIONS = [
    "swing",
    "auto",
    "up",
    "up_center",
    "center",
    "down_center",
    "down",
]
HORIZONTAL_VANE_OPTIONS = [
    "auto",
    "swing",
    "left",
    "left_center",
    "center",
    "right_center",
    "right",
]

ns = cg.esphome_ns.namespace("mitsubishi_cn105_ex")
MitsubishiCN105ExClimate = ns.class_("MitsubishiCN105ExClimate", MitsubishiCN105Climate)
VerticalVaneSelect = ns.class_(
    "VerticalVaneSelect",
    select.Select,
    cg.Component,
    cg.Parented.template(MitsubishiCN105ExClimate),
)
HorizontalVaneSelect = ns.class_(
    "HorizontalVaneSelect",
    select.Select,
    cg.Component,
    cg.Parented.template(MitsubishiCN105ExClimate),
)

CONFIG_SCHEMA = (
    climate.climate_schema(MitsubishiCN105ExClimate)
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(
        {
            cv.Optional(CONF_UPDATE_INTERVAL, default="1s"): cv.update_interval,
            cv.Optional(
                CONF_CURRENT_TEMPERATURE_MIN_INTERVAL, default="60s"
            ): cv.update_interval,
            cv.Optional(
                CONF_SUPPORTED_SWING_MODES, default="OFF"
            ): validate_climate_swing_mode,
            cv.Optional(CONF_VERTICAL_VANE_SELECT): select.select_schema(
                VerticalVaneSelect
            ),
            cv.Optional(CONF_HORIZONTAL_VANE_SELECT): select.select_schema(
                HorizontalVaneSelect
            ),
        }
    )
)

FINAL_VALIDATE_SCHEMA = cv.All(
    uart.final_validate_device_schema(
        "mitsubishi_cn105_ex",
        require_rx=True,
        require_tx=True,
        data_bits=8,
        parity="EVEN",
        stop_bits=1,
    )
)


async def to_code(config):
    var = await climate.new_climate(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_supported_swing_mode(config[CONF_SUPPORTED_SWING_MODES]))
    cg.add(
        var.set_current_temperature_min_interval(
            config[CONF_CURRENT_TEMPERATURE_MIN_INTERVAL]
        )
    )

    if CONF_VERTICAL_VANE_SELECT in config:
        conf = config[CONF_VERTICAL_VANE_SELECT]
        sel = await select.new_select(conf, options=VERTICAL_VANE_OPTIONS)
        await cg.register_component(sel, conf)
        await cg.register_parented(sel, config[CONF_ID])
        cg.add(var.set_vertical_vane_select(sel))

    if CONF_HORIZONTAL_VANE_SELECT in config:
        conf = config[CONF_HORIZONTAL_VANE_SELECT]
        sel = await select.new_select(conf, options=HORIZONTAL_VANE_OPTIONS)
        await cg.register_component(sel, conf)
        await cg.register_parented(sel, config[CONF_ID])
        cg.add(var.set_horizontal_vane_select(sel))
