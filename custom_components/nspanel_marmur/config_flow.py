"""Adding a panel."""

from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant.config_entries import ConfigFlow, ConfigFlowResult
from homeassistant.util import slugify

from .const import CONF_NODE, DOMAIN


class MarmurConfigFlow(ConfigFlow, domain=DOMAIN):
    """One entry per panel."""

    VERSION = 1

    async def async_step_user(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        errors = {}
        if user_input is not None:
            if node := slugify(user_input[CONF_NODE], separator="_"):
                await self.async_set_unique_id(node)
                self._abort_if_unique_id_configured()
                return self.async_create_entry(title=user_input["name"], data={CONF_NODE: node})
            errors[CONF_NODE] = "bad_node"
        return self.async_show_form(
            step_id="user", errors=errors,
            data_schema=vol.Schema({
                vol.Required("name", default="NSPanel"): str,
                vol.Required(CONF_NODE, default="nspanel"): str}))
