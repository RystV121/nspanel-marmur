"""Constants for NSPanel Marmur."""

DOMAIN = "nspanel_marmur"
VERSION = "0.2.1"
PROTOCOL = 1

CONF_NODE = "node"
EVENT_PANEL = "esphome.nspanel_marmur"
FRONTEND_URL = "/nspanel_marmur_static"
PANEL_FILE = "marmur-panel.js"
PANEL_PATH = "nspanel-marmur"
STORAGE_VERSION = 1

LIGHTS_PER_PAGE = 6
SCENES_PER_PAGE = 9
MAX_LIGHTS = 24
MAX_SCENES = 27
MAX_SOURCES = 4
MENU_PAGES = ("lights", "climate", "media", "scenes")
BUTTON_KEYS = (
    "left_short", "left_long", "left_double",
    "right_short", "right_long", "right_double",
)
# The icons drawn into the TFT font. The panel cannot show any other icon.
ICONS = (
    "bulb", "ceiling", "lamp", "desk", "strip", "wall", "tvled", "tv", "pc",
    "play", "star", "moon", "wave", "fire", "all", "power", "timer", "sofa",
)
OFFLINE = ("unavailable", "unknown", "")
