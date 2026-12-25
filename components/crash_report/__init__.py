"""Serves the reset reason and ESPHome's crash record as plain text on a TCP port, also in safe mode.

The clock has no serial port. When the firmware crashes while starting, only safe mode (Wi-Fi and OTA) runs,
so this component is registered before the safe mode check.  Read it with: nc <ip> 8090
"""

import esphome.codegen as cg
from esphome.components import logger
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_PORT
from esphome.core import CoroPriority, coroutine_with_priority

DEPENDENCIES = ["logger", "wifi", "esp32"]

ns = cg.esphome_ns.namespace("crash_report")
CrashReport = ns.class_("CrashReport", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(CrashReport),
        cv.Optional(CONF_PORT, default=8090): cv.port,
    }
).extend(cv.COMPONENT_SCHEMA)


@coroutine_with_priority(CoroPriority.STATUS)
async def to_code(config):
    logger.request_log_listener()
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_port(config[CONF_PORT]))
