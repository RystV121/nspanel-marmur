"""NSPanel Marmur - layout and logic of a Sonoff NSPanel with the Marmur TFT."""

from __future__ import annotations

from pathlib import Path
from typing import Any

import voluptuous as vol

from homeassistant.components import panel_custom, websocket_api
from homeassistant.components.frontend import async_remove_panel
from homeassistant.components.http import StaticPathConfig
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers import config_validation as cv
from homeassistant.helpers.storage import Store
from homeassistant.helpers.typing import ConfigType

from .const import DOMAIN, FRONTEND_URL, ICONS, PANEL_FILE, PANEL_PATH, STORAGE_VERSION, VERSION
from .controller import Controller

CONFIG_SCHEMA = cv.config_entry_only_config_schema(DOMAIN)

type MarmurConfigEntry = ConfigEntry[Controller]


async def async_setup(hass: HomeAssistant, config: ConfigType) -> bool:
    """Register the files and the websocket API once."""
    hass.data[DOMAIN] = {}
    await hass.http.async_register_static_paths(
        [StaticPathConfig(FRONTEND_URL, str(Path(__file__).parent / "frontend"), True)])
    for command in (ws_list, ws_save, ws_command, ws_history, ws_subscribe, ws_upload):
        websocket_api.async_register_command(hass, command)
    return True


async def async_setup_entry(hass: HomeAssistant, entry: MarmurConfigEntry) -> bool:
    ctrl = Controller(hass, entry)
    await ctrl.async_setup()
    entry.runtime_data = ctrl
    first = not hass.data[DOMAIN]
    hass.data[DOMAIN][entry.entry_id] = ctrl
    if first:
        await panel_custom.async_register_panel(
            hass, frontend_url_path=PANEL_PATH, webcomponent_name="marmur-panel",
            module_url=f"{FRONTEND_URL}/{PANEL_FILE}?v={VERSION}",
            sidebar_title="NSPanel", sidebar_icon="mdi:tablet-dashboard", require_admin=True)
    return True


async def async_unload_entry(hass: HomeAssistant, entry: MarmurConfigEntry) -> bool:
    await entry.runtime_data.async_unload()
    hass.data[DOMAIN].pop(entry.entry_id, None)
    if not hass.data[DOMAIN]:
        async_remove_panel(hass, PANEL_PATH)
    return True


async def async_remove_entry(hass: HomeAssistant, entry: ConfigEntry) -> None:
    await Store(hass, STORAGE_VERSION, f"{DOMAIN}.{entry.entry_id}").async_remove()


def _get(hass: HomeAssistant, connection, msg: dict[str, Any]) -> Controller | None:
    if (ctrl := hass.data[DOMAIN].get(msg["entry_id"])) is None:
        connection.send_error(msg["id"], websocket_api.ERR_NOT_FOUND, "Nie ma takiego panelu")
    return ctrl


@websocket_api.websocket_command({vol.Required("type"): f"{DOMAIN}/list"})
@websocket_api.require_admin
@callback
def ws_list(hass: HomeAssistant, connection, msg) -> None:
    connection.send_result(msg["id"], {
        "version": VERSION, "icons": list(ICONS),
        "panels": [ctrl.info() for ctrl in hass.data[DOMAIN].values()]})


@websocket_api.websocket_command({
    vol.Required("type"): f"{DOMAIN}/save", vol.Required("entry_id"): str, vol.Required("layout"): dict})
@websocket_api.require_admin
@websocket_api.async_response
async def ws_save(hass: HomeAssistant, connection, msg) -> None:
    if ctrl := _get(hass, connection, msg):
        try:
            await ctrl.async_save(msg["layout"])
        except vol.Invalid as err:
            where = " → ".join(str(p) for p in err.path)
            connection.send_error(msg["id"], websocket_api.ERR_INVALID_FORMAT, f"{where}: {err.msg}" if where else err.msg)
            return
        connection.send_result(msg["id"], ctrl.info())


@websocket_api.websocket_command({
    vol.Required("type"): f"{DOMAIN}/command", vol.Required("entry_id"): str, vol.Required("cmd"): str,
    vol.Optional("slot", default=""): vol.Any(str, int), vol.Optional("value", default=""): vol.Any(str, int, float)})
@websocket_api.require_admin
@websocket_api.async_response
async def ws_command(hass: HomeAssistant, connection, msg) -> None:
    """The same command as a touch on the panel, for testing from the menu."""
    if ctrl := _get(hass, connection, msg):
        await ctrl.async_command(msg["cmd"], msg["slot"], msg["value"])
        connection.send_result(msg["id"])


@websocket_api.websocket_command({vol.Required("type"): f"{DOMAIN}/history", vol.Required("entry_id"): str})
@websocket_api.require_admin
@websocket_api.async_response
async def ws_history(hass: HomeAssistant, connection, msg) -> None:
    if ctrl := _get(hass, connection, msg):
        connection.send_result(msg["id"], await ctrl.async_history())


@websocket_api.websocket_command({vol.Required("type"): f"{DOMAIN}/upload", vol.Required("entry_id"): str})
@websocket_api.require_admin
@websocket_api.async_response
async def ws_upload(hass: HomeAssistant, connection, msg) -> None:
    if ctrl := _get(hass, connection, msg):
        if not ctrl.can_upload:
            connection.send_error(msg["id"], websocket_api.ERR_NOT_FOUND, "Panel nie jest połączony")
            return
        await ctrl.async_upload()
        connection.send_result(msg["id"])


@websocket_api.websocket_command({vol.Required("type"): f"{DOMAIN}/subscribe", vol.Required("entry_id"): str})
@websocket_api.require_admin
@callback
def ws_subscribe(hass: HomeAssistant, connection, msg) -> None:
    if ctrl := _get(hass, connection, msg):

        @callback
        def send() -> None:
            connection.send_message(websocket_api.event_message(
                msg["id"], {"slots": ctrl.slots(), "connected": ctrl.connected}))

        connection.subscriptions[msg["id"]] = ctrl.async_listen(send)
        connection.send_result(msg["id"])
        send()
