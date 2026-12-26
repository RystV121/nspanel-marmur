"""NSPanel Marmur: draws the screens on the Nextion display and turns touches into events."""

from esphome import automation
import esphome.codegen as cg
from esphome.components import nextion, switch, time
import esphome.config_validation as cv
from esphome.const import CONF_DISPLAY_ID, CONF_ID, CONF_TIME_ID, CONF_VERSION

DEPENDENCIES = ["api", "time"]

CONF_ON_COMMAND = "on_command"
CONF_LEFT_RELAY = "left_relay"
CONF_RIGHT_RELAY = "right_relay"
CONF_DISPLAY_POWER = "display_power"
CONF_TFT_BAUD_RATE = "tft_baud_rate"

marmur_ns = cg.esphome_ns.namespace("marmur")
Marmur = marmur_ns.class_("Marmur", cg.Component)
CommandTrigger = marmur_ns.class_(
    "CommandTrigger", automation.Trigger.template(cg.std_string, cg.std_string, cg.std_string))

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(Marmur),
    cv.Required(CONF_DISPLAY_ID): cv.use_id(nextion.Nextion),
    cv.Required(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
    cv.Required(CONF_DISPLAY_POWER): cv.use_id(switch.Switch),
    cv.Required(CONF_LEFT_RELAY): cv.use_id(switch.Switch),
    cv.Required(CONF_RIGHT_RELAY): cv.use_id(switch.Switch),
    cv.Required(CONF_VERSION): cv.string_strict,
    cv.Optional(CONF_TFT_BAUD_RATE, default=115200): cv.positive_int,
    cv.Required(CONF_ON_COMMAND): automation.validate_automation(
        {cv.GenerateID(automation.CONF_TRIGGER_ID): cv.declare_id(CommandTrigger)}, single=True),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_display(await cg.get_variable(config[CONF_DISPLAY_ID])))
    cg.add(var.set_time(await cg.get_variable(config[CONF_TIME_ID])))
    cg.add(var.set_display_power(await cg.get_variable(config[CONF_DISPLAY_POWER])))
    cg.add(var.set_relays(
        await cg.get_variable(config[CONF_LEFT_RELAY]), await cg.get_variable(config[CONF_RIGHT_RELAY])))
    cg.add(var.set_version(config[CONF_VERSION]))
    cg.add(var.set_tft_baud_rate(config[CONF_TFT_BAUD_RATE]))
    conf = config[CONF_ON_COMMAND]
    trigger = cg.new_Pvariable(conf[automation.CONF_TRIGGER_ID], var)
    await automation.build_automation(
        trigger, [(cg.std_string, "cmd"), (cg.std_string, "slot"), (cg.std_string, "value")], conf)
