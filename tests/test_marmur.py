"""Runs against a real Home Assistant core."""

import pytest
import voluptuous as vol
from pytest_homeassistant_custom_component.common import MockConfigEntry, async_mock_service

from custom_components.nspanel_marmur import model
from custom_components.nspanel_marmur.const import DOMAIN, EVENT_PANEL
from homeassistant.setup import async_setup_component

LAYOUT = {
    "start": {"indoor": "sensor.room", "weather": "weather.home", "left": "light.top", "left_name": "Górne"},
    "room": "light.room",
    "lights": [
        {"entity": "light.top", "name": "Górne", "icon": "ceiling"},
        {"entity": "light.desk", "name": "Biurko|x", "icon": "desk", "preset": "select.desk"},
    ],
    "scenes": [{"entity": "scene.work", "name": "Work"}, {"entity": "automation.sleep", "name": "Sleep"}],
    "climate": {"heater": "climate.trv", "ac": "climate.ac", "turbo": "script.turbo"},
    "media": {"sources": [{"entity": "media_player.tv", "name": "TV"}, {"entity": "media_player.cast"}],
              "tv_on": "script.tv_on", "pc_state": "button.pc", "pc_on": "button.wol"},
    "buttons": {"left_short": {"action": "toggle", "entities": ["light.top"]},
                "left_long": {"action": "off", "entities": ["light.top", "light.desk"]},
                "right_double": {"action": "run", "entities": ["button.wol"]}},
}


@pytest.fixture
async def ctrl(hass):
    # the real frontend package is not installed here; the panel needs only its name
    hass.config.components.add("frontend")
    hass.config.components.add("panel_custom")
    hass.states.async_set("sensor.room", "21.44")
    hass.states.async_set("weather.home", "cloudy", {"temperature": 3})
    hass.states.async_set("light.top", "on", {"supported_color_modes": ["onoff"]})
    hass.states.async_set("light.desk", "on", {"supported_color_modes": ["rgb"], "brightness": 179, "rgb_color": (255, 154, 46)})
    hass.states.async_set("select.desk", "Fireplace")
    hass.states.async_set("climate.trv", "heat", {
        "temperature": 22, "current_temperature": 21.4, "hvac_modes": ["off", "auto", "heat"],
        "hvac_action": "heating", "target_temp_step": 0.5, "min_temp": 5, "max_temp": 22.5})
    hass.states.async_set("climate.ac", "cool", {
        "temperature": 24, "hvac_modes": ["off", "cool", "dry"], "fan_mode": "high",
        "fan_modes": ["auto", "low", "high"], "target_temp_step": 1})
    hass.states.async_set("media_player.tv", "unavailable")
    hass.states.async_set("media_player.cast", "playing", {"media_title": "Film", "volume_level": 0.3})
    hass.states.async_set("button.pc", "unavailable")
    entry = MockConfigEntry(domain=DOMAIN, title="Pokój", data={"node": "nspanel"})
    entry.add_to_hass(hass)
    assert await async_setup_component(hass, DOMAIN, {})
    await hass.async_block_till_done()
    await entry.runtime_data.async_save(LAYOUT)
    return entry.runtime_data


async def touch(hass, cmd, slot="", value="", node="nspanel"):
    hass.bus.async_fire(EVENT_PANEL, {"node": node, "cmd": cmd, "slot": slot, "value": value})
    await hass.async_block_till_done()


async def test_slots(ctrl):
    s = ctrl.slots()
    assert s["start"] == "21,4|3,0|cloudy"
    assert s["left"] == "Górne|1"
    assert s["light0"] == "1|||ceiling|Górne||0"
    assert s["light1"] == "1|70|ff9a2e|desk|Biurko x|Fireplace|1"
    assert s["heater"].startswith("heat|heating|22,0|21,4|off,auto,heat|")
    assert s["heater"].endswith("|0.5|5|22.5") and len(s["heater"].split("|")) == 11
    assert s["buttons"] == "0|1"
    # an unavailable TV and PC are simply off
    assert s["media"].startswith("0|2|TV|")
    assert s["pc"] == "0|1|0|0|0"


async def test_touches(hass, ctrl):
    on = async_mock_service(hass, "homeassistant", "turn_on")
    off = async_mock_service(hass, "homeassistant", "turn_off")
    dim = async_mock_service(hass, "light", "turn_on")
    temp = async_mock_service(hass, "climate", "set_temperature")
    fan = async_mock_service(hass, "climate", "set_fan_mode")
    mode = async_mock_service(hass, "climate", "set_hvac_mode")
    press = async_mock_service(hass, "button", "press")
    trig = async_mock_service(hass, "automation", "trigger")

    await touch(hass, "button", "left_short")
    assert off[-1].data["entity_id"] == ["light.top"]
    await touch(hass, "light_level", "1", "40")
    assert dim[-1].data == {"entity_id": ["light.desk"], "brightness_pct": 40} or dim[-1].data["brightness_pct"] == 40
    await touch(hass, "room_color", "", "#ff0080")
    assert dim[-1].data["rgb_color"] == [255, 0, 128]
    await touch(hass, "climate_step", "heater", "3")
    assert temp[-1].data["temperature"] == 22.5  # stops at max_temp
    await touch(hass, "climate_fan", "ac", "1")
    assert fan[-1].data["fan_mode"] == "auto"  # wraps around
    await touch(hass, "climate_mode", "ac", "heat")
    assert not mode  # this AC cannot heat
    await touch(hass, "scene", "1")
    assert trig
    await touch(hass, "button", "right_double")
    assert press
    await touch(hass, "media_power")
    assert on[-1].data["entity_id"] == "script.tv_on"


async def test_bad_touches_are_ignored(hass, ctrl):
    on = async_mock_service(hass, "homeassistant", "turn_on")
    off = async_mock_service(hass, "homeassistant", "turn_off")
    dim = async_mock_service(hass, "light", "turn_on")
    for args in (("light_toggle", "99"), ("light_toggle", "-1"), ("light_toggle", "x"), ("room_color", "", "zzz"),
                 ("button", "nope"), ("scene", ""), ("whatever",)):
        await touch(hass, *args)
    await touch(hass, "light_toggle", "0", node="other")
    assert not on and not off and not dim


async def test_push_only_changes(hass, ctrl):
    sent = async_mock_service(hass, "esphome", "nspanel_marmur_set")
    await touch(hass, "ready", "", "0.1.0")
    assert {c.data["key"] for c in sent} == set(ctrl.slots())
    sent.clear()
    await touch(hass, "media_next_source")
    await ctrl._async_push()
    assert [c.data["key"] for c in sent] == ["media"]
    assert sent[0].data["value"].startswith("1|2|") and "|Film|1|30|" in sent[0].data["value"]


async def test_night(hass, ctrl, freezer):
    await hass.config.async_set_time_zone("Europe/Warsaw")
    freezer.move_to("2026-12-26 02:00:00+01:00")
    assert ctrl.slots()["screen"] == "60|1|80|3|1"
    freezer.move_to("2026-12-26 12:00:00+01:00")
    assert ctrl.slots()["screen"] == "60|1|80|25|0"


async def test_websocket(hass, ctrl, hass_ws_client):
    ws = await hass_ws_client(hass)
    await ws.send_json_auto_id({"type": f"{DOMAIN}/list"})
    panel = (await ws.receive_json())["result"]["panels"][0]
    assert "light.room" in panel["missing"]
    lay = panel["layout"]
    lay["lights"].reverse()
    await ws.send_json_auto_id({"type": f"{DOMAIN}/save", "entry_id": panel["entry_id"], "layout": lay})
    assert (await ws.receive_json())["result"]["slots"]["light0"].split("|")[4] == "Biurko x"
    lay["room"] = "switch.nope"
    await ws.send_json_auto_id({"type": f"{DOMAIN}/save", "entry_id": panel["entry_id"], "layout": lay})
    answer = await ws.receive_json()
    assert not answer["success"] and "room" in answer["error"]["message"]
    assert ctrl.layout["room"] == "light.room"


async def test_reload_keeps_layout(hass, ctrl):
    assert await hass.config_entries.async_reload(ctrl.entry.entry_id)
    assert ctrl.entry.runtime_data.layout["lights"][0]["entity"] == "light.top"


async def test_flow(hass):
    hass.config.components.update({"frontend", "panel_custom"})
    r = await hass.config_entries.flow.async_init(DOMAIN, context={"source": "user"})
    r = await hass.config_entries.flow.async_configure(r["flow_id"], {"name": "Pokój", "node": "NSPanel-Max"})
    assert r["type"] == "create_entry" and r["data"] == {"node": "nspanel_max"}


def test_model():
    empty = model.validate({})
    assert model.validate(empty) == empty
    assert empty["buttons"]["left_short"] == {"action": "none", "entities": []}
    for bad in ({"lights": [{"entity": ""}]}, {"start": {"menu": ["lights"]}}, {"screen": {"night_from": "25:00"}},
                {"lights": [{"entity": "light.a", "icon": "nope"}]}):
        with pytest.raises(vol.Invalid):
            model.validate(bad)


async def test_upload(hass, ctrl, hass_ws_client):
    ws = await hass_ws_client(hass)
    ask = {"type": f"{DOMAIN}/upload", "entry_id": ctrl.entry.entry_id}
    await ws.send_json_auto_id(ask)
    assert not (await ws.receive_json())["success"]
    calls = []
    hass.services.async_register("esphome", "nspanel_marmur_upload", calls.append)
    await ws.send_json_auto_id(ask)
    assert (await ws.receive_json())["success"]
    await hass.async_block_till_done()
    assert len(calls) == 1
