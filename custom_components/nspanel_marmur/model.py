"""Layout of one panel: defaults and validation."""

from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant.core import valid_entity_id

from .const import (
    BUTTON_KEYS, ICONS, MAX_LIGHTS, MAX_SCENES, MAX_SOURCES, MENU_PAGES,
)


def _entity(*domains: str):
    """Entity ID of one of the domains, or an empty string."""

    def check(value: Any) -> str:
        value = str(value or "").strip()
        if not value:
            return ""
        if not valid_entity_id(value):
            raise vol.Invalid(f"Zła nazwa encji: {value}")
        if domains and value.split(".")[0] not in domains:
            raise vol.Invalid(f"{value}: tu pasuje tylko {', '.join(domains)}")
        return value

    return check


def _need(check):
    def inner(value: Any) -> str:
        value = check(value)
        if not value:
            raise vol.Invalid("Wybierz encję")
        return value

    return inner


def _name(value: Any) -> str:
    # "|" separates fields on the wire, so it can never be a part of a name
    return " ".join(str(value or "").replace("|", " ").split())[:24]


def _menu(value: Any) -> list[str]:
    if sorted(value) != sorted(MENU_PAGES):
        raise vol.Invalid("Menu musi zawierać wszystkie cztery strony")
    return list(value)


def _time(value: Any) -> str:
    try:
        hour, minute = (int(x) for x in str(value).split(":")[:2])
    except ValueError as err:
        raise vol.Invalid(f"Zła godzina: {value}") from err
    if not (0 <= hour < 24 and 0 <= minute < 60):
        raise vol.Invalid(f"Zła godzina: {value}")
    return f"{hour:02d}:{minute:02d}"


ICON = vol.In(ICONS)
PCT = vol.All(vol.Coerce(int), vol.Range(0, 100))
SWITCHABLE = ("light", "switch", "input_boolean", "fan", "media_player", "climate")
RUNNABLE = ("scene", "script", "automation", "button", "input_button")

LIGHT = vol.Schema({
    vol.Required("entity"): _need(_entity("light", "switch", "input_boolean")),
    vol.Optional("name", default=""): _name,
    vol.Optional("icon", default="bulb"): ICON,
    vol.Optional("preset", default=""): _entity("select", "input_select"),
})
SCENE = vol.Schema({
    vol.Required("entity"): _need(_entity(*RUNNABLE)),
    vol.Optional("name", default=""): _name,
    vol.Optional("icon", default="star"): ICON,
})
SOURCE = vol.Schema({
    vol.Required("entity"): _need(_entity("media_player")),
    vol.Optional("name", default=""): _name,
})
BUTTON = vol.Schema({
    vol.Optional("action", default="none"): vol.In(("none", "toggle", "on", "off", "run")),
    vol.Optional("entities", default=list): [_need(_entity(*SWITCHABLE, *RUNNABLE))],
})

LAYOUT = vol.Schema({
    vol.Optional("start", default=dict): vol.Schema({
        vol.Optional("indoor", default=""): _entity("sensor", "climate"),
        vol.Optional("outdoor", default=""): _entity("sensor", "weather"),
        vol.Optional("weather", default=""): _entity("weather"),
        vol.Optional("menu", default=lambda: list(MENU_PAGES)): _menu,
        vol.Optional("left", default=""): _entity(*SWITCHABLE),
        vol.Optional("left_name", default=""): _name,
        vol.Optional("right", default=""): _entity(*SWITCHABLE),
        vol.Optional("right_name", default=""): _name,
    }),
    vol.Optional("room", default=""): _entity("light"),
    vol.Optional("lights", default=list): vol.All([LIGHT], vol.Length(max=MAX_LIGHTS)),
    vol.Optional("scenes", default=list): vol.All([SCENE], vol.Length(max=MAX_SCENES)),
    vol.Optional("climate", default=dict): vol.Schema({
        vol.Optional("heater", default=""): _entity("climate"),
        vol.Optional("heater_name", default="Kaloryfer"): _name,
        vol.Optional("ac", default=""): _entity("climate"),
        vol.Optional("ac_name", default="Klima"): _name,
        vol.Optional("turbo", default=""): _entity("script", "switch", "button", "scene"),
    }),
    vol.Optional("media", default=dict): vol.Schema({
        vol.Optional("sources", default=list): vol.All([SOURCE], vol.Length(max=MAX_SOURCES)),
        vol.Optional("tv_on", default=""): _entity(*RUNNABLE, "switch"),
        vol.Optional("pc_state", default=""): _entity(
            "binary_sensor", "sensor", "switch", "device_tracker", "button"),
        vol.Optional("pc_on", default=""): _entity("button", "script", "switch"),
        vol.Optional("pc_restart", default=""): _entity("button", "script"),
        vol.Optional("pc_logout", default=""): _entity("button", "script"),
        vol.Optional("pc_off", default=""): _entity("button", "script"),
    }),
    vol.Optional("buttons", default=dict): vol.Schema(
        {vol.Optional(k, default=lambda: BUTTON({})): BUTTON for k in BUTTON_KEYS}),
    vol.Optional("screen", default=dict): vol.Schema({
        vol.Optional("saver", default=60): vol.All(vol.Coerce(int), vol.Range(0, 3600)),
        vol.Optional("saver_date", default=True): vol.Boolean(),
        vol.Optional("bright", default=80): vol.All(vol.Coerce(int), vol.Range(5, 100)),
        vol.Optional("dim_day", default=25): PCT,
        vol.Optional("dim_night", default=3): PCT,
        vol.Optional("night_from", default="22:30"): _time,
        vol.Optional("night_to", default="07:00"): _time,
        vol.Optional("off_entity", default=""): _entity("input_boolean", "binary_sensor", "switch", "schedule"),
    }),
})


def _fill(value: Any) -> dict[str, Any]:
    """voluptuous does not run a sub-schema on a default, so run every section."""
    data = LAYOUT(value or {})
    for key in ("start", "climate", "media", "buttons", "screen"):
        data[key] = LAYOUT.schema[key](data[key])
    return data


def validate(value: Any) -> dict[str, Any]:
    """Return a complete layout or raise vol.Invalid."""
    return _fill(value)


def entities(layout: dict[str, Any]) -> set[str]:
    """Every entity whose state the panel shows."""
    start, clim, media = layout["start"], layout["climate"], layout["media"]
    found = {
        start["indoor"], start["outdoor"], start["weather"], start["left"], start["right"],
        layout["room"], clim["heater"], clim["ac"], media["pc_state"],
        layout["screen"]["off_entity"],
    }
    for light in layout["lights"]:
        found |= {light["entity"], light["preset"]}
    found |= {source["entity"] for source in media["sources"]}
    found.discard("")
    return found
