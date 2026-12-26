"""The panel program (components/marmur/core.h) compiled for the computer and driven by a script."""

from pathlib import Path
import shutil
import subprocess

import pytest

HERE = Path(__file__).parent
DATA = """clock 7 5 6 26 12
online 1
wait 2000
set screen 60|1|90|20|0
set buttons 0|1
set start 21,4|3,2|cloudy
set lights 7
set light0 0|||ceiling|Lampa||0
set light1 1|70|ff9a2e|desk|Taśma|Ogień|1
set heater auto|heating|22,0|21,4|auto,heat,off||Grzejnik|0|0.5|5|23
set media 0|0||||||0
set pc 1|0|1|0|0
set proto 1
wait 12000
"""


@pytest.fixture(scope="module")
def run(tmp_path_factory):
    if not shutil.which("g++"):
        pytest.skip("g++")
    exe = tmp_path_factory.mktemp("core") / "sim"
    subprocess.run(["g++", "-std=gnu++20", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                    f"-I{HERE.parent / 'components/marmur'}", str(HERE / "core_sim.cpp"), "-o", str(exe)], check=True)

    def go(script):
        out = subprocess.run([str(exe)], input=DATA + "shot od\n" + script, text=True, capture_output=True, check=True)
        return out.stdout.split("SHOT od\n")[1].splitlines()

    return go


def events(lines):
    return [x[6:] for x in lines if x.startswith("EVENT")]


def test_light(run):
    lines = run("tap 60 200\ntap 80 100\n")
    assert events(lines) == ["light_toggle|0|"]
    assert any('"Wł."' in x for x in lines)  # at once, before the answer
    # nobody answered, so the tile goes back to what Home Assistant said
    assert '"Wył."' in [x for x in run("tap 60 200\ntap 80 100\nwait 5000\n") if '"W' in x][-1]


def test_slider_and_color(run):
    lines = run("tap 60 200\npress 220 100\nwait 700\nup\npress 200 80\ndrag 300 80\ndrag 431 80\nup\ntap 260 170\n")
    assert events(lines)[-2:] == ["light_level|1|99", "light_color|1|e5383b"]


def test_steps_are_joined_and_limited(run):
    assert events(run("tap 170 200\ntap 390 110\ntap 390 110\ntap 390 110\nwait 1000\n")) == ["climate_step|heater|2"]


def test_hold_to_confirm(run):
    pc = "tap 280 200\n"
    assert events(run(pc + "press 80 190\nwait 600\nup\n")) == []
    assert events(run(pc + "press 80 190\nwait 1300\nup\n")) == ["pc_restart||"]


def test_buttons(run):
    assert events(run("btn 0 1\nbtn 0 0\n")) == ["button|left_short|"]
    assert events(run("btn 1 1\nbtn 1 0\nwait 400\n")) == ["button|right_short|"]
    assert events(run("btn 1 1\nbtn 1 0\nbtn 1 1\nbtn 1 0\nwait 400\n")) == ["button|right_double|"]
    assert events(run("btn 0 1\nwait 800\nbtn 0 0\n")) == ["button|left_long|"]
    assert "RELAY L" in run("online 0\nlocal 1 0\nbtn 0 1\nbtn 0 0\n")


def test_screensaver(run):
    lines = run("wait 61000\n")
    assert "CMD dim=20" in lines and "CMD fill 0,0,480,320,0" in lines
    assert events(run("wait 61000\ntap 60 200\n")) == []  # the first touch only wakes it up
