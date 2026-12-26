"""Turns the layout and the HA states into slots, and touches into service calls."""

from __future__ import annotations

from datetime import timedelta
import logging
from typing import Any

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import Event, HomeAssistant, State, callback
from homeassistant.helpers.debounce import Debouncer
from homeassistant.helpers.event import async_track_state_change_event, async_track_time_change
from homeassistant.helpers.storage import Store
from homeassistant.util import dt as dt_util, slugify

from . import model
from .const import (
    BUTTON_KEYS, CONF_NODE, DOMAIN, EVENT_PANEL, LIGHTS_PER_PAGE, OFFLINE,
    PROTOCOL, SCENES_PER_PAGE, STORAGE_VERSION,
)

_LOGGER = logging.getLogger(__name__)



def _num(value: Any) -> float | None:
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def _deg(value: Any) -> str:
    number = _num(value)
    return "" if number is None else f"{number:.1f}".replace(".", ",")


def _clean(value: Any, size: int = 24) -> str:
    return " ".join(str(value or "").replace("|", " ").split())[:size]


class Controller:
    """One physical panel."""

    def __init__(self, hass: HomeAssistant, entry: ConfigEntry) -> None:
        self.hass = hass
        self.entry = entry
        self.node = slugify(entry.data[CONF_NODE])
        self.layout: dict[str, Any] = model.validate({})
        self.source = 0
        self.last_seen: str | None = None
        self.firmware = ""
        self._store: Store[dict[str, Any]] = Store(
            hass, STORAGE_VERSION, f"{DOMAIN}.{entry.entry_id}")
        self._sent: dict[str, str] = {}
        self._unsub_states = None
        self._unsubs: list = []
        self._listeners: set = set()
        self._debounce = Debouncer(
            hass, _LOGGER, cooldown=0.15, immediate=True, function=self._async_push)

    # -------------------------------------------------------------- lifecycle

    async def async_setup(self) -> None:
        if (saved := await self._store.async_load()) is not None:
            try:
                self.layout = model.validate(saved)
            except model.vol.Invalid as err:
                _LOGGER.error("Zapisany układ panelu jest uszkodzony, używam pustego: %s", err)
        self._track()
        self._unsubs = [
            self.hass.bus.async_listen(EVENT_PANEL, self._async_event),
            async_track_time_change(self.hass, self._minute, second=0),
        ]
        self._debounce.async_schedule_call()

    async def async_unload(self) -> None:
        for unsub in self._unsubs:
            unsub()
        if self._unsub_states:
            self._unsub_states()
        self._debounce.async_shutdown()

    async def async_save(self, layout: dict[str, Any]) -> None:
        self.layout = model.validate(layout)
        self.source = 0
        await self._store.async_save(self.layout)
        self._track()
        await self._debounce.async_call()

    def _track(self) -> None:
        if self._unsub_states:
            self._unsub_states()
            self._unsub_states = None
        if ids := model.entities(self.layout):
            self._unsub_states = async_track_state_change_event(self.hass, ids, self._changed)

    @callback
    def _changed(self, _event: Event) -> None:
        self._debounce.async_schedule_call()

    @callback
    def _minute(self, _now) -> None:
        self._debounce.async_schedule_call()  # night brightness

    @callback
    def async_listen(self, listener) -> Any:
        self._listeners.add(listener)
        return lambda: self._listeners.discard(listener)

    # ----------------------------------------------------------------- output

    @property
    def service(self) -> str:
        return f"{self.node}_marmur_set"

    @property
    def connected(self) -> bool:
        """The panel runs firmware that knows this integration."""
        return self.hass.services.has_service("esphome", self.service)

    @property
    def can_upload(self) -> bool:
        return self.hass.services.has_service("esphome", f"{self.node}_marmur_upload")

    async def async_upload(self) -> None:
        """The panel downloads the screen file and writes it to the display, about 10 minutes."""
        await self.hass.services.async_call("esphome", f"{self.node}_marmur_upload", {}, blocking=False)

    async def _async_push(self, everything: bool = False) -> None:
        slots = self.slots()
        for listener in list(self._listeners):
            listener()
        if not self.connected:
            self._sent = {}
            return
        if everything:
            self._sent = {}
        for key, value in slots.items():
            if self._sent.get(key) == value:
                continue
            try:
                await self.hass.services.async_call(
                    "esphome", self.service, {"key": key, "value": value}, blocking=True)
            except Exception as err:  # noqa: BLE001 - the panel may drop off Wi-Fi at any time
                _LOGGER.warning("Panel %s nie przyjął danych: %s", self.node, err)
                self._sent = {}
                return
            self._sent[key] = value

    def _state(self, entity_id: str) -> State | None:
        state = self.hass.states.get(entity_id) if entity_id else None
        return None if state is None or state.state in OFFLINE else state

    def _label(self, name: str, entity_id: str) -> str:
        state = self.hass.states.get(entity_id)
        return _clean(name or (state.name if state else entity_id))

    def _is_on(self, entity_id: str) -> bool:
        state = self._state(entity_id)
        return state is not None and state.state not in ("off", "standby", "closed")

    def _temperature(self, entity_id: str) -> str:
        if (state := self._state(entity_id)) is None:
            return ""
        domain = state.domain
        if domain == "climate":
            return _deg(state.attributes.get("current_temperature"))
        if domain == "weather":
            return _deg(state.attributes.get("temperature"))
        return _deg(state.state)

    def _light(self, entity_id: str) -> tuple[str, str, str]:
        """on, brightness in percent (empty when it cannot be dimmed), rrggbb."""
        if (state := self._state(entity_id)) is None:
            return "0", "", ""
        modes = state.attributes.get("supported_color_modes") or []
        dims = any(mode not in ("onoff", "unknown") for mode in modes)
        level = state.attributes.get("brightness")
        percent = "" if not dims else str(max(1, round(level / 2.55)) if level else 0)
        rgb = state.attributes.get("rgb_color")
        color = "".join(f"{int(c):02x}" for c in rgb) if rgb else ""
        return str(int(state.state == "on")), percent, color

    def night(self) -> bool:
        screen, now = self.layout["screen"], dt_util.now().strftime("%H:%M")
        start, end = screen["night_from"], screen["night_to"]
        return start <= now < end if start <= end else now >= start or now < end

    def slots(self) -> dict[str, str]:
        """Everything the panel shows, as short "a|b|c" strings."""
        lay = self.layout
        start, clim, media, screen = lay["start"], lay["climate"], lay["media"], lay["screen"]
        out: dict[str, str] = {"proto": str(PROTOCOL)}

        weather = self._state(start["weather"])
        out["start"] = "|".join((
            self._temperature(start["indoor"]),
            self._temperature(start["outdoor"] or start["weather"]),
            weather.state if weather else "",
        ))
        out["menu"] = "|".join(start["menu"])
        for side in ("left", "right"):
            entity = start[side]
            out[side] = f"{self._label(start[f'{side}_name'], entity)}|{int(self._is_on(entity))}" if entity else "|0"

        out["buttons"] = "|".join(
            str(int(lay["buttons"][f"{side}_double"]["action"] != "none")) for side in ("left", "right"))

        out["lights"] = str(len(lay["lights"]))
        for i, light in enumerate(lay["lights"]):
            on, level, color = self._light(light["entity"])
            preset = self._state(light["preset"])
            out[f"light{i}"] = "|".join((
                on, level, color, light["icon"], self._label(light["name"], light["entity"]),
                _clean(preset.state) if preset else "", str(int(bool(light["preset"]))),
            ))
        out["room"] = "|".join(self._light(lay["room"])) if lay["room"] else "||"

        out["scenes"] = str(len(lay["scenes"]))
        for i, scene in enumerate(lay["scenes"]):
            out[f"scene{i}"] = f"{scene['icon']}|{self._label(scene['name'], scene['entity'])}"

        for key in ("heater", "ac"):
            out[key] = self._climate(clim[key], clim[f"{key}_name"], bool(clim["turbo"]))

        sources = media["sources"]
        self.source = min(self.source, max(0, len(sources) - 1))
        if sources:
            source = sources[self.source]
            state = self._state(source["entity"])
            on = state is not None and state.state not in ("off", "standby")
            attrs = state.attributes if state else {}
            out["media"] = "|".join((
                str(int(on)), str(len(sources)), self._label(source["name"], source["entity"]),
                _clean(attrs.get("media_title") or attrs.get("app_name") or attrs.get("source"), 32),
                str(int(state is not None and state.state == "playing")),
                "" if attrs.get("volume_level") is None else str(round(attrs["volume_level"] * 100)),
                str(int(bool(attrs.get("is_volume_muted")))),
                str(int(bool(media["tv_on"]) or state is not None)),
            ))
        else:
            out["media"] = "0|0||||||0"
        pc = self._state(media["pc_state"])
        # a button entity has no on/off state: while the PC answers it is merely available
        pc_on = pc is not None and (pc.domain in ("button", "sensor") or pc.state in ("on", "home"))
        out["pc"] = "|".join(str(int(bool(x))) for x in (
            pc_on, media["pc_on"], media["pc_restart"], media["pc_logout"], media["pc_off"]))

        night = self.night()
        dark = bool(screen["off_entity"]) and self._is_on(screen["off_entity"])
        out["screen"] = "|".join(str(x) for x in (
            screen["saver"], int(screen["saver_date"]), screen["bright"],
            0 if dark else screen["dim_night" if night else "dim_day"], int(night)))
        return out

    def _climate(self, entity_id: str, name: str, turbo: bool) -> str:
        """state|action|target|current|modes|fan|name|turbo|step|min|max; an empty string hides the row."""
        if not entity_id:
            return ""
        state = self._state(entity_id)
        attrs = state.attributes if state else {}
        return "|".join((
            state.state if state else "off", str(attrs.get("hvac_action") or ""),
            _deg(attrs.get("temperature")), _deg(attrs.get("current_temperature")),
            ",".join(str(m) for m in attrs.get("hvac_modes") or []),
            _clean(attrs.get("fan_mode")), _clean(name), str(int(turbo)),
            str(attrs.get("target_temp_step") or 0.5), str(attrs.get("min_temp") or 5), str(attrs.get("max_temp") or 35),
        ))

    # ------------------------------------------------------------------ input

    async def _async_event(self, event: Event) -> None:
        if slugify(str(event.data.get("node", ""))) != self.node:
            return
        self.last_seen = dt_util.utcnow().isoformat()
        try:
            await self.async_command(
                str(event.data.get("cmd", "")), event.data.get("slot", ""), event.data.get("value", ""))
        except Exception as err:  # noqa: BLE001 - one bad entity must not stop the panel
            _LOGGER.warning("Polecenie z panelu nie powiodło się (%s): %s", dict(event.data), err)

    async def _call(self, domain: str, service: str, entity_id: str | list[str], **data: Any) -> None:
        if entity_id:
            await self.hass.services.async_call(
                domain, service, {"entity_id": entity_id, **data}, blocking=False)

    async def _run(self, entity_id: str) -> None:
        """Press, run or activate whatever the entity is."""
        domain = entity_id.split(".")[0]
        if domain in ("button", "input_button"):
            await self._call(domain, "press", entity_id)
        elif domain == "automation":
            await self._call(domain, "trigger", entity_id)
        elif entity_id:
            await self._call("homeassistant", "turn_on", entity_id)

    async def async_button(self, key: str) -> None:
        button = self.layout["buttons"][key]
        action, ids = button["action"], button["entities"]
        if action == "none" or not ids:
            return
        if action == "run":
            for entity_id in ids:
                await self._run(entity_id)
            return
        if action == "toggle":
            action = "off" if any(self._is_on(e) for e in ids) else "on"
        await self._call("homeassistant", f"turn_{action}", ids)

    async def async_command(self, cmd: str, slot: Any = "", value: Any = "") -> None:
        """One touch on the panel. Unknown commands and slots are ignored."""
        lay = self.layout
        clim, media = lay["climate"], lay["media"]
        index = int(_num(slot)) if _num(slot) is not None else -1

        if cmd == "ready":
            self.firmware = _clean(value)
            await self._async_push(everything=True)
        elif cmd == "button" and slot in BUTTON_KEYS:
            await self.async_button(slot)
        elif cmd.startswith("light_") and 0 <= index < len(lay["lights"]):
            light = lay["lights"][index]
            if cmd == "light_toggle":
                await self._call("homeassistant", "turn_off" if self._is_on(light["entity"]) else "turn_on", light["entity"])
            elif cmd == "light_preset":
                await self._preset(light["preset"], value)
            else:
                await self._dim(cmd[6:], light["entity"], value)
        elif cmd.startswith("room_"):
            await self._dim(cmd[5:], lay["room"], value)
        elif cmd == "scene" and 0 <= index < len(lay["scenes"]):
            await self._run(lay["scenes"][index]["entity"])
        elif cmd == "turbo" and clim["turbo"]:
            await self._run(clim["turbo"])
        elif cmd.startswith("climate_") and slot in ("heater", "ac"):
            await self._climate_command(cmd[8:], clim[slot], value)
        elif cmd.startswith("media_"):
            await self._media_command(cmd[6:], media)
        elif cmd in ("pc_on", "pc_restart", "pc_logout", "pc_off") and media[cmd]:
            await self._run(media[cmd])
        elif cmd == "history":
            await self._history()
        else:
            _LOGGER.debug("Nieznane polecenie z panelu: %s %s", cmd, slot)

    async def _dim(self, what: str, entity_id: str, value: Any) -> None:
        if not entity_id.startswith("light."):
            return
        if what == "level" and (level := _num(value)) is not None:
            await self._call("light", "turn_on", entity_id, brightness_pct=max(1, min(100, round(level))))
        elif what == "color":
            text = str(value).lstrip("#")
            if len(text) == 6 and all(c in "0123456789abcdefABCDEF" for c in text):
                await self._call("light", "turn_on", entity_id,
                                 rgb_color=[int(text[i:i + 2], 16) for i in (0, 2, 4)])

    async def _preset(self, entity_id: str, value: Any) -> None:
        if entity_id:
            step = "select_previous" if str(value) == "-1" else "select_next"
            await self._call(entity_id.split(".")[0], step, entity_id)

    async def _climate_command(self, what: str, entity_id: str, value: Any) -> None:
        if (state := self._state(entity_id)) is None:
            return
        attrs = state.attributes
        if what == "step" and (steps := _num(value)) is not None:
            if (target := _num(attrs.get("temperature"))) is None:
                return
            target += steps * (_num(attrs.get("target_temp_step")) or 0.5)
            target = max(_num(attrs.get("min_temp")) or 5, min(_num(attrs.get("max_temp")) or 35, target))
            await self._call("climate", "set_temperature", entity_id, temperature=round(target, 1))
        elif what == "mode" and value in (attrs.get("hvac_modes") or []):
            await self._call("climate", "set_hvac_mode", entity_id, hvac_mode=value)
        elif what == "fan" and (fans := attrs.get("fan_modes")):
            now = fans.index(attrs["fan_mode"]) if attrs.get("fan_mode") in fans else 0
            await self._call("climate", "set_fan_mode", entity_id,
                             fan_mode=fans[(now + (-1 if str(value) == "-1" else 1)) % len(fans)])

    async def _media_command(self, what: str, media: dict[str, Any]) -> None:
        if not (sources := media["sources"]):
            return
        if what in ("next_source", "prev_source"):
            self.source = (self.source + (1 if what == "next_source" else -1)) % len(sources)
            self._debounce.async_schedule_call()
            return
        entity_id = sources[self.source]["entity"]
        state = self._state(entity_id)
        if what == "power":
            if state is not None and state.state not in ("off", "standby"):
                await self._call("media_player", "turn_off", entity_id)
            elif media["tv_on"]:
                await self._run(media["tv_on"])
            else:
                await self._call("media_player", "turn_on", entity_id)
        elif what == "mute" and state is not None:
            await self._call("media_player", "volume_mute", entity_id,
                             is_volume_muted=not state.attributes.get("is_volume_muted"))
        elif service := {
            "play": "media_play_pause", "next": "media_next_track", "prev": "media_previous_track",
            "louder": "volume_up", "quieter": "volume_down",
        }.get(what):
            await self._call("media_player", service, entity_id)

    # ---------------------------------------------------------------- history

    async def async_history(self) -> list[float | None]:
        """48 half-hour temperatures, oldest first."""
        entity_id = self.layout["start"]["indoor"]
        if not entity_id or "recorder" not in self.hass.config.components:
            return []
        from homeassistant.components.recorder import get_instance, history

        end = dt_util.utcnow()
        begin = end - timedelta(hours=24)
        found = await get_instance(self.hass).async_add_executor_job(
            lambda: history.state_changes_during_period(
                self.hass, begin, end, entity_id, include_start_time_state=True))
        climate = entity_id.startswith("climate.")
        points = []
        for state in found.get(entity_id, []):
            number = _num(state.attributes.get("current_temperature") if climate else state.state)
            if number is not None:
                points.append((state.last_updated, number))
        out: list[float | None] = []
        last, i = None, 0
        for slot in range(1, 49):
            until = begin + timedelta(minutes=30 * slot)
            while i < len(points) and points[i][0] <= until:
                last = points[i][1]
                i += 1
            out.append(last)
        return out

    async def _history(self) -> None:
        if self.connected:
            values = await self.async_history()
            text = ",".join("" if v is None else str(round(v * 10)) for v in values)
            await self.hass.services.async_call(
                "esphome", self.service, {"key": "history", "value": text}, blocking=True)

    # ------------------------------------------------------------ for the menu

    def info(self) -> dict[str, Any]:
        return {
            "entry_id": self.entry.entry_id, "title": self.entry.title, "node": self.node,
            "connected": self.connected, "can_upload": self.can_upload, "firmware": self.firmware, "last_seen": self.last_seen,
            "layout": self.layout, "slots": self.slots(),
            "missing": sorted(e for e in self._all_ids() if self.hass.states.get(e) is None),
            "per_page": {"lights": LIGHTS_PER_PAGE, "scenes": SCENES_PER_PAGE},
        }

    def _all_ids(self) -> set[str]:
        lay = self.layout
        ids = model.entities(lay) | {s["entity"] for s in lay["scenes"]}
        ids |= {e for b in lay["buttons"].values() for e in b["entities"]}
        ids |= {lay["climate"]["turbo"], *(lay["media"][k] for k in ("tv_on", "pc_on", "pc_restart", "pc_logout", "pc_off"))}
        ids.discard("")
        return ids
