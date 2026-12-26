"""Menu in Chromium with a fake hass; layout validation is the real one."""
import asyncio, json, sys, pathlib
sys.path.insert(0, str(pathlib.Path(__file__).parents[1]))
from playwright.async_api import async_playwright
OUT = pathlib.Path(sys.argv[1]); LAY = json.loads(pathlib.Path(sys.argv[2]).read_text())
S = {}
def st(i, s, **a): S[i] = {"state": s, "attributes": a}
st("sensor.room", "21.4", friendly_name="Temperatura pokój"); st("weather.home", "cloudy", temperature=3, friendly_name="Dom")
for i, n, on, b in (("top", "Światło górne", "on", None), ("night", "Lampka nocna", "off", None), ("desk", "LED biurko", "on", 179), ("ceil", "LED sufit", "on", 140), ("wall", "LED wall", "off", None), ("tvl", "LED TV", "off", None), ("w1", "Ściana 1", "off", None), ("w2", "Ściana 2", "on", 200), ("room", "Cały pokój", "on", 150)):
    st(f"light.{i}", on, friendly_name=n, **({"brightness": b} if b else {}))
for i in ("theater", "work", "pacific"): st(f"scene.{i}", "x", friendly_name=i.title())
st("climate.trv", "heat", temperature=22, current_temperature=21.4, friendly_name="Grzejnik"); st("climate.ac", "off", temperature=24, friendly_name="Klima")
st("media_player.tv", "unavailable", friendly_name="TV"); st("media_player.cast", "playing", media_title="<b>Film</b>", friendly_name="Chromecast")
HTML = """<body style="margin:0;height:100vh"><script type=module>
import '/p.js'; const S=%s, L=%s; let saved=null; window.calls=[];
window.info=(l)=>({entry_id:'a',title:'Pokój',node:'nspanel',connected:false,layout:l});
const p=document.createElement('marmur-panel'); p.narrow=innerWidth<600; p.hass={states:S,entities:{},devices:{},areas:{},callWS:async(m)=>{calls.push(m); if(m.type.endsWith('list')) return {version:'0',icons:%s,panels:[info(L)]}; return info(m.layout)}}; document.body.append(p); window.p=p;</script>"""
from custom_components.nspanel_marmur import model
from custom_components.nspanel_marmur.const import ICONS
async def main():
    async with async_playwright() as pw:
        b = await pw.chromium.launch(); js = pathlib.Path("custom_components/nspanel_marmur/frontend/marmur-panel.js").read_text(); errs = []
        for name, w, h in (("pc", 1280, 860), ("tel", 390, 844)):
            pg = await b.new_page(viewport={"width": w, "height": h}, has_touch=name == "tel"); pg.on("pageerror", lambda e: errs.append(str(e))); pg.on("console", lambda m: m.type == "error" and errs.append(m.text))
            async def route(r):
                if r.request.url.endswith("p.js"): await r.fulfill(body=js, content_type="text/javascript; charset=utf-8")
                else: await r.fulfill(body=HTML % (json.dumps(S), json.dumps(model.validate(LAY)), json.dumps(ICONS)), content_type="text/html; charset=utf-8")
            await pg.route("**/*", route); await pg.goto("http://x/"); await pg.wait_for_selector(".scr")
            for t in ("start", "lights", "scenes", "climate", "media", "buttons", "screen"):
                await pg.click(f"nav [data-v={t}]"); assert await pg.evaluate("p.shadowRoot.host.scrollWidth<=innerWidth+1"), t
                if name == "tel" and t not in ("lights",): continue
                await pg.screenshot(path=str(OUT / f"{name}-{t}.png"))
            await pg.click("nav [data-v=lights]"); await pg.click(".ed [data-a=open][data-v='1']"); inp = pg.locator(".ed .body input[type=text]"); await inp.fill(""); await inp.press_sequentially("Nocna |x")
            assert await pg.evaluate("p.shadowRoot.activeElement?.type") == "text", "focus lost"
            assert await pg.evaluate("p.d.lights[1].name") == "Nocna |x"
            await pg.screenshot(path=str(OUT / f"{name}-edit.png"))
            before = await pg.evaluate("p.d.lights.map(x=>x.entity)"); n = len(before)
            await pg.click(".ed [data-a=open][data-v='1']"); g = pg.locator(".ed .grip"); a = await g.nth(0).bounding_box(); c = await g.nth(2).bounding_box()
            await pg.mouse.move(a["x"] + 20, a["y"] + 20); await pg.mouse.down(); await pg.mouse.move(c["x"] + 20, c["y"] + 45, steps=6); await pg.mouse.up()
            assert await pg.evaluate("p.d.lights.map(x=>x.entity)") == [before[1], before[2], before[0], *before[3:]], "drag"
            await pg.click(".ed [data-a=add]"); await pg.fill("input[type=search]", "caly"); assert await pg.locator(".list button").count() == 1; await pg.click(".list button"); await pg.screenshot(path=str(OUT / f"{name}-pick.png")); await pg.click("[data-a=ok]"); assert await pg.evaluate("p.d.lights.length") == n + 1
            await pg.click("[data-a=save]"); await pg.wait_for_selector(".msg"); assert not await pg.locator(".bar").is_visible(); model.validate(await pg.evaluate("calls.at(-1).layout"))
        await b.close(); assert not errs, errs; print("UI OK")
asyncio.run(main())
