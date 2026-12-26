// NSPanel Marmur – menu w pasku bocznym Home Assistanta
const DOMAIN = "nspanel_marmur";
const esc = (v) => String(v ?? "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
const copy = (v) => JSON.parse(JSON.stringify(v));
const dom = (id) => id.split(".")[0];

const ICON = {
  bulb: "M9 18h6M10 21h4M8.5 15a6.5 6.5 0 1 1 7 0c-.4.4-.5 1-.5 1.5V18H9v-1.5c0-.5-.1-1.1-.5-1.5z", ceiling: "M12 2v5M4 14a8 7 0 0 1 16 0zM10 17a2 2 0 0 0 4 0",
  lamp: "M8 3h8l3 9H5zM12 12v8M8 20h8", desk: "M2 9h20M4 9v11M20 9v11M7 14h10M8 5h8", strip: "M3 8h18v8H3zM7 12h.01M12 12h.01M17 12h.01",
  wall: "M4 3v18M9 6l11-2M9 12h11M9 18l11 2", tvled: "M5 7h14v9H5zM9 20h6M2 5v13M22 5v13", tv: "M3 5h18v12H3zM8 21h8", pc: "M4 6h16v10H4zM2 20h20",
  play: "M4 5h16v14H4zM10 9l5 3-5 3z", star: "M12 3l2 6 6 3-6 3-2 6-2-6-6-3 6-3z", moon: "M19 15A8 8 0 1 1 10 4a6.5 6.5 0 0 0 9 11z", wave: "M3 9q3-4 6 0t6 0 6 0M3 16q3-4 6 0t6 0 6 0",
  fire: "M12 3c1 4 5 5 5 10a5 5 0 0 1-10 0c0-2 1-3 2-4 0 2 1 3 2 3 1-3-1-5 1-9z", all: "M12 3v3M4 12H1M23 12h-3M6 6L4 4M18 6l2-2M9 20h6M9 16a5 5 0 1 1 6 0v1H9z",
  power: "M12 3v8M7 6a8 8 0 1 0 10 0", timer: "M12 8v5l3 2M12 21a8 8 0 1 0 0-16 8 8 0 0 0 0 16zM9 2h6", sofa: "M5 11V7h14v4M3 11h3v4h12v-4h3v8H3zM6 19v2M18 19v2",
  therm: "M10 14V5a2 2 0 1 1 4 0v9a4 4 0 1 1-4 0zM12 9v8", rad: "M5 6v13M10 6v13M14 6v13M19 6v13M3 9h18M3 16h18", snow: "M12 2v20M3.5 7l17 10M20.5 7l-17 10",
  cloud: "M7 18h10a4 4 0 0 0 .6-7.9A6 6 0 0 0 6.2 11.3 3.4 3.4 0 0 0 7 18z", back: "M15 5l-7 7 7 7", next: "M9 5l7 7-7 7", prevt: "M18 6l-9 6 9 6zM6 6v12", nextt: "M6 6l9 6-9 6zM18 6v12",
  pp: "M4 6l8 6-8 6zM16 6v12M20 6v12", vd: "M4 9v6h4l5 4V5L8 9zM17 12h5", vu: "M4 9v6h4l5 4V5L8 9zM16 12h6M19 9v6", mute: "M4 9v6h4l5 4V5L8 9zM17 9l5 6M22 9l-5 6",
  sun: "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM12 2v3M12 19v3M2 12h3M19 12h3M5 5l2 2M17 17l2 2M19 5l-2 2M7 17l-2 2", grip: "M9 6h.01M15 6h.01M9 12h.01M15 12h.01M9 18h.01M15 18h.01",
  trash: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13", plus: "M12 5v14M5 12h14", up: "M6 15l6-6 6 6", down: "M6 9l6 6 6-6", x: "M6 6l12 12M18 6L6 18", hand: "M9 11V5a2 2 0 0 1 4 0v5l5 1.500a2 2 0 0 1 1.500 2L18 20H10l-4.500-6a1.700 1.700 0 0 1 2.500-2.200z",
};
const ICON_PL = { bulb: "żarówka", ceiling: "lampa sufitowa", lamp: "lampka", desk: "biurko", strip: "taśma LED", wall: "ściana", tvled: "LED za TV", tv: "telewizor", pc: "komputer", play: "film", star: "gwiazdka", moon: "księżyc", wave: "fale", fire: "ogień", all: "wszystkie", power: "zasilanie", timer: "minutnik", sofa: "kanapa" };
const ic = (n, s = 24, w = 1.7) => `<svg aria-hidden="true" width="${s}" height="${s}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round"><path d="${ICON[n] || ICON.bulb}"/></svg>`;

const MENU = { lights: ["Światła", "bulb"], climate: ["Klimat", "therm"], media: ["Media", "play"], scenes: ["Sceny", "star"] };
const TABS = [["start", "Start", "sofa"], ["lights", "Światła", "bulb"], ["scenes", "Sceny", "star"], ["climate", "Klimat", "therm"], ["media", "Media", "play"], ["buttons", "Przyciski", "hand"], ["screen", "Ekran", "sun"]];
const BUTTONS = [["left_short", "Lewy: krótko"], ["left_long", "Lewy: przytrzymanie"], ["left_double", "Lewy: dwuklik"], ["right_short", "Prawy: krótko"], ["right_long", "Prawy: przytrzymanie"], ["right_double", "Prawy: dwuklik"]];
const ACTIONS = [["none", "Nic nie rób"], ["toggle", "Włącz / wyłącz"], ["on", "Włącz (z ostatnim ustawieniem)"], ["off", "Wyłącz"], ["run", "Uruchom scenę lub skrypt"]];
const SWITCH = ["light", "switch", "input_boolean", "fan", "media_player", "climate"];
const RUN = ["scene", "script", "automation", "button", "input_button"];
const LIMIT = { lights: 24, scenes: 27, sources: 4 };

const MARBLE = `<svg class="marble" aria-hidden="true" viewBox="0 0 452 320"><defs><linearGradient id="mg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#6d5423"/><stop offset=".45" stop-color="#e8c983"/><stop offset="1" stop-color="#6d5423"/></linearGradient></defs><g fill="none" stroke="url(#mg)" stroke-linejoin="round" transform="translate(0 84)"><path d="M452 22L418 34L396 60L352 71L331 96L288 104L262 131L214 138L190 160L120 171L86 196L34 204L0 226" stroke-width="1.3"/><path d="M396 60L404 92L436 118L452 122M288 104L270 78L276 40L258 0L240 -90M190 160L204 190L196 214M86 196L70 172L22 160L0 142" stroke-width=".7" opacity=".65"/></g></svg>`;

const CSS = `
:host { display: block; height: 100%; overflow: auto; background: var(--primary-background-color); color: var(--primary-text-color); font-family: var(--ha-font-family-body, Roboto, sans-serif); --gold: #c0913b; --line: var(--divider-color, #ddd); --card: var(--card-background-color, #fff); --sub: var(--secondary-text-color, #666); }
* { box-sizing: border-box; } [hidden] { display: none !important; }
button, input, select { font: inherit; color: inherit; } button { cursor: pointer; }
button:focus-visible, input:focus-visible, select:focus-visible { outline: 2px solid var(--gold); outline-offset: 2px; }
header { position: sticky; top: 0; z-index: 5; display: flex; align-items: center; gap: 12px; height: 56px; padding: 0 16px; background: var(--app-header-background-color, var(--primary-color, #03a9f4)); color: var(--app-header-text-color, #fff); }
header h1 { margin: 0; font-size: 20px; font-weight: 400; flex: 1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
header button, header select { height: 44px; border: 0; border-radius: 8px; background: transparent; padding: 0 10px; } header select option { color: #000; }
main { display: grid; grid-template-columns: minmax(0, 484px) minmax(0, 640px); gap: 24px; justify-content: center; padding: 20px 16px 110px; align-items: start; }
.side { position: sticky; top: 76px; display: grid; gap: 12px; }
.state { display: flex; align-items: center; gap: 10px; font-size: 14px; line-height: 20px; color: var(--sub); } .state i { flex: none; width: 10px; height: 10px; border-radius: 5px; background: #c77700; } .state.ok i { background: #2e8b57; }
nav { display: flex; gap: 6px; overflow-x: auto; padding-bottom: 4px; margin-bottom: 14px; }
nav button { flex: none; display: flex; align-items: center; gap: 7px; height: 44px; padding: 0 14px; border-radius: 22px; border: 1px solid var(--line); background: var(--card); }
nav button.on { background: var(--gold); border-color: var(--gold); color: #191204; font-weight: 500; }
.card { background: var(--card); border: 1px solid var(--line); border-radius: 12px; padding: 16px; margin-bottom: 14px; } .card h2 { margin: 0 0 4px; font-size: 18px; font-weight: 500; } .card p { margin: 0 0 12px; font-size: 14px; line-height: 20px; color: var(--sub); }
.field { display: grid; gap: 5px; margin-top: 12px; font-size: 14px; } .field > span { color: var(--sub); }
.two { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 0 12px; }
input[type=text], input[type=time], input[type=number], input[type=search], select.in, .pick { width: 100%; min-height: 46px; padding: 0 12px; border: 1px solid var(--line); border-radius: 8px; background: var(--primary-background-color); font-size: 16px; }
.pick { display: flex; align-items: center; gap: 8px; text-align: left; } .pick > span { flex: 1; min-width: 0; } .pick b, .pick small { display: block; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-weight: 400; } .pick small { font-size: 12px; color: var(--sub); } .pick.bad { border-color: #c62828; }
input[type=range] { width: 100%; height: 32px; accent-color: var(--gold); } .check { display: flex; align-items: center; gap: 10px; min-height: 44px; margin-top: 8px; } .check input { width: 20px; height: 20px; accent-color: var(--gold); }
.row { border: 1px solid var(--line); border-radius: 10px; margin-top: 8px; background: var(--card); } .row.drag { opacity: .45; } .row.over { box-shadow: 0 -3px 0 var(--gold); }
.rowh { display: flex; align-items: center; min-height: 56px; } .rowh .open { flex: 1; min-width: 0; display: flex; align-items: center; gap: 12px; min-height: 56px; border: 0; background: none; text-align: left; padding: 0; } .rowh .open span { min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; } .rowh small { display: block; font-size: 12px; color: var(--sub); overflow: hidden; text-overflow: ellipsis; }
.grip { touch-action: none; cursor: grab; } .icb { flex: none; width: 44px; height: 44px; display: grid; place-items: center; border: 0; background: none; border-radius: 8px; color: var(--sub); } .icb[disabled] { opacity: .3; }
.body { padding: 0 14px 14px; border-top: 1px solid var(--line); } .sep { margin: 14px 0 2px; font-size: 12px; color: var(--sub); }
.icons { display: grid; grid-template-columns: repeat(auto-fill, 44px); gap: 6px; } .icons button { width: 44px; height: 44px; display: grid; place-items: center; border: 1px solid var(--line); border-radius: 8px; background: none; } .icons .on { background: var(--gold); color: #191204; border-color: var(--gold); }
.add, .btn { min-height: 46px; padding: 0 18px; border-radius: 23px; border: 1px solid var(--gold); background: none; display: inline-flex; align-items: center; gap: 8px; margin-top: 12px; } .btn { margin: 0; } .gold { background: var(--gold); color: #191204; font-weight: 500; }
.chips { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 10px; } .chip { display: flex; align-items: center; gap: 4px; min-height: 44px; padding: 0 4px 0 14px; border-radius: 22px; border: 1px solid var(--line); font-size: 14px; }
.bar { position: fixed; z-index: 6; left: 50%; bottom: 18px; transform: translateX(-50%); display: flex; align-items: center; gap: 10px; padding: 10px 12px 10px 20px; border-radius: 32px; background: #1b1916; color: #fff; box-shadow: 0 6px 24px rgba(0,0,0,.4); max-width: calc(100vw - 24px); }
.msg { position: fixed; z-index: 20; left: 50%; bottom: 96px; transform: translateX(-50%); padding: 12px 18px; border-radius: 10px; background: #1b1916; color: #fff; max-width: calc(100vw - 32px); } .msg.err { background: #8c1d18; }
.modal { position: fixed; inset: 0; z-index: 10; background: rgba(0,0,0,.5); display: grid; place-items: center; padding: 16px; } .dlg { width: min(560px, 100%); height: min(680px, 100%); display: flex; flex-direction: column; background: var(--card); border-radius: 16px; overflow: hidden; } .dlg .top { display: flex; gap: 8px; padding: 14px; } .list { flex: 1; overflow: auto; padding: 0 8px; } .list button { width: 100%; min-height: 54px; display: flex; align-items: center; gap: 12px; padding: 6px 10px; border: 0; border-radius: 8px; background: none; text-align: left; } .list button:hover { background: var(--secondary-background-color, #eee); } .list button.on { background: rgba(192,145,59,.25); } .list span { flex: 1; min-width: 0; overflow: hidden; } .list small { display: block; font-size: 12px; color: var(--sub); overflow: hidden; text-overflow: ellipsis; } .dlg .foot { display: flex; justify-content: flex-end; gap: 8px; padding: 12px 14px; border-top: 1px solid var(--line); } .empty { padding: 28px 12px; text-align: center; color: var(--sub); }
/* podgląd ekranu, 452 x 320 jak na panelu */
.bezel { border-radius: 18px; background: #16150f; padding: 14px; } .fit { position: relative; width: 100%; aspect-ratio: 452 / 320; overflow: hidden; border-radius: 4px; }
.scr { position: absolute; left: 0; top: 0; width: 452px; height: 320px; transform-origin: 0 0; overflow: hidden; background: #0a0a0b; color: #f6ecd2; font-family: Jost, Roboto, sans-serif; line-height: 1.2; } .scr .marble { position: absolute; inset: 0; width: 452px; height: 320px; opacity: .34; } .scr.start .marble { opacity: 1; }
.scr button { border: 0; padding: 0; color: inherit; background: none; } .scr .abs { position: absolute; } .t, .scr .t { display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 4px; min-width: 0; border-radius: 14px; border: 1px solid #8a6d34; background: #121113; color: #f6ecd2; font-size: 17px; text-align: center; overflow: hidden; } .t svg { color: #e8c983; flex: none; } .t span { max-width: 100%; padding: 0 4px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; } .t small { font-size: 15px; color: #cbb98c; }
.scr .t.lit { background: #32260f; border-color: #e8c983; } .scr .t.fill { background: linear-gradient(160deg, #f5dca0, #c0913b); color: #191204; border-color: #f0cf86; } .scr .t.fill svg, .scr .t.fill small { color: #191204; } .scr .t.dim { color: #c9c0ab; border-color: #4a4234; } .scr .t.dim svg { color: #9c927c; } .scr .t.free { border-style: dashed; color: #a89f8a; } .scr .sel { outline: 3px solid #fff; outline-offset: -3px; }
.scr .menu .t { background: linear-gradient(180deg, #4a4234, #221f1d); border-color: #c9a55c; font-size: 18px; } .hd { position: absolute; left: 0; right: 0; top: 0; height: 52px; display: flex; align-items: center; gap: 10px; padding: 0 20px 0 14px; font-size: 24px; } .hd small { margin-left: auto; font-size: 17px; color: #e2c987; } .g { position: absolute; display: grid; gap: 9px; }
.pages { display: flex; justify-content: center; align-items: center; gap: 8px; font-size: 14px; color: var(--sub); }
@media (min-width: 901px) { nav { flex-wrap: wrap; } }
@media (max-width: 900px) { main { grid-template-columns: minmax(0, 1fr); gap: 14px; padding: 12px 10px 110px; } .side { position: static; } }
@media (max-width: 480px) { .two { grid-template-columns: minmax(0, 1fr); } header { padding: 0 6px; } }
`;

class MarmurPanel extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    this.tab = "start"; this.page = 0; this.open = null; this.panels = null;
    this.shadowRoot.addEventListener("click", (e) => this._click(e));
    this.shadowRoot.addEventListener("input", (e) => this._input(e));
    this.shadowRoot.addEventListener("change", (e) => this._change(e));
    this.shadowRoot.addEventListener("pointerdown", (e) => this._drag(e));
    this.shadowRoot.addEventListener("keydown", (e) => { if (e.key === "Escape" && this._pick) this._closePick(); });
    this._leave = (e) => { if (this.dirty) { e.preventDefault(); e.returnValue = ""; } };
  }
  set hass(h) {
    const first = !this._hass; this._hass = h;
    if (first) this._load();
    else if (this.panels) { clearTimeout(this._pt); this._pt = setTimeout(() => this._preview(), 200); }
  }
  set narrow(v) { this._narrow = v; const b = this.shadowRoot.querySelector("[data-a=menu]"); if (b) b.hidden = !v; }
  connectedCallback() { window.addEventListener("beforeunload", this._leave); this._ro = new ResizeObserver(() => this._fit()); if (this.panels) this._render(); }
  disconnectedCallback() { window.removeEventListener("beforeunload", this._leave); this._ro.disconnect(); clearTimeout(this._pt); }
  get dirty() { return !!this.d && JSON.stringify(this.d) !== this._saved; }

  async _load(id) {
    try {
      const r = await this._hass.callWS({ type: `${DOMAIN}/list` });
      this.icons = r.icons; this.version = r.version; this.panels = r.panels;
      this._use(r.panels.find((p) => p.entry_id === id) || r.panels[0]);
    } catch (e) { this.shadowRoot.innerHTML = `<style>${CSS}</style><p style="padding:24px">Nie udało się wczytać panelu: ${esc(e.message)}</p>`; }
  }
  _use(p) { this.p = p; this.d = p ? copy(p.layout) : null; this._saved = p ? JSON.stringify(p.layout) : ""; this.page = 0; this.open = null; this._render(); }

  // ---------------------------------------------------------------- szkielet
  _render() {
    if (!this.p) { this.shadowRoot.innerHTML = `<style>${CSS}</style><p style="padding:24px">Najpierw dodaj panel: Ustawienia → Urządzenia i usługi → Dodaj integrację → NSPanel Marmur.</p>`; return; }
    this.shadowRoot.innerHTML = `<style>${CSS}</style>
      <header><button data-a="menu" aria-label="Menu" ${this._narrow ? "" : "hidden"}>☰</button><h1>${esc(this.p.title)}</h1>
        ${this.panels.length > 1 ? `<select aria-label="Panel" data-f="panel">${this.panels.map((p) => `<option value="${esc(p.entry_id)}" ${p === this.p ? "selected" : ""}>${esc(p.title)}</option>`).join("")}</select>` : ""}
        <button data-a="export">Eksport</button><button data-a="import">Import</button></header>
      <main><div class="side"><div class="bezel"><div class="fit"><div class="scr"></div></div></div><div class="pages"></div>
        <div class="state ${this.p.connected ? "ok" : ""}"><i></i><span>${this.p.connected ? "Panel połączony" : `Panel nie jest jeszcze połączony (urządzenie „${esc(this.p.node)}” w ESPHome). Układ możesz już ustawiać.`}</span></div></div>
        <section><nav>${TABS.map(([k, n, i]) => `<button data-a="tab" data-v="${k}" class="${k === this.tab ? "on" : ""}">${ic(i, 20)}${n}</button>`).join("")}</nav><div class="ed"></div></section></main>
      <div class="bar" hidden><span>Niezapisane zmiany</span><button class="btn" data-a="revert">Cofnij</button><button class="btn gold" data-a="save">Zapisz</button></div>
      <div class="holder"></div><input type="file" accept=".json,application/json" hidden>`;
    this._ro?.disconnect(); this._ro?.observe(this.shadowRoot.querySelector(".fit"));
    this._editor(); this._preview();
  }
  _fit() { const f = this.shadowRoot.querySelector(".fit"); if (f) f.firstElementChild.style.transform = `scale(${f.clientWidth / 452})`; }
  _touch(editor = true) { if (editor) this._editor(); this._preview(); this.shadowRoot.querySelector(".bar").hidden = !this.dirty; }
  _msg(text, err) { const h = this.shadowRoot.querySelector(".holder"); h.innerHTML = `<div class="msg ${err ? "err" : ""}" role="status">${esc(text)}</div>`; clearTimeout(this._mt); this._mt = setTimeout(() => { if (h.querySelector(".msg")) h.innerHTML = ""; }, err ? 7000 : 2500); }

  // ------------------------------------------------------------------- dane
  _st(id) { const s = id && this._hass.states[id]; return s && !["unavailable", "unknown", ""].includes(s.state) ? s : null; }
  _on(id) { const s = this._st(id); return !!s && !["off", "standby", "closed"].includes(s.state); }
  _nm(id) { return this._hass.states[id]?.attributes.friendly_name || id; }
  _get(path) { return path.split(".").reduce((o, k) => o?.[k], this.d); }
  _set(path, v) { const k = path.split("."), l = k.pop(); this._get2(k)[l] = v; }
  _get2(k) { return k.reduce((o, x) => o[x], this.d); }
  _area(id) { const e = this._hass.entities?.[id], a = e?.area_id || this._hass.devices?.[e?.device_id]?.area_id; return this._hass.areas?.[a]?.name || ""; }

  // ------------------------------------------------------------- edytor
  _pickf(path, label, domains, hint = "") {
    const id = this._get(path), gone = id && !this._hass.states[id];
    return `<div class="field"><span>${label}</span><button class="pick ${gone ? "bad" : ""}" data-a="pick" data-p="${path}" data-d="${domains.join(",")}"><span>${id ? `<b>${esc(this._nm(id))}</b><small>${gone ? "Nie ma takiej encji w HA! " : ""}${esc(id)}</small>` : "Wybierz…"}</span>${ic("down", 20)}</button>${hint ? `<span>${hint}</span>` : ""}</div>`;
  }
  _text(path, label, ph = "") { return `<label class="field"><span>${label}</span><input type="text" maxlength="24" data-p="${path}" value="${esc(this._get(path))}" placeholder="${esc(ph)}"></label>`; }
  _range(path, label, min = 0) { return `<label class="field"><span>${label}: <output>${this._get(path)}%</output></span><input type="range" min="${min}" max="100" data-p="${path}" value="${this._get(path)}"></label>`; }
  _iconf(path) { const v = this._get(path); return `<div class="field"><span>Ikona</span><div class="icons">${this.icons.map((i) => `<button data-a="icon" data-p="${path}" data-v="${i}" class="${i === v ? "on" : ""}" aria-label="${esc(ICON_PL[i] || i)}" title="${esc(ICON_PL[i] || i)}">${ic(i, 26)}</button>`).join("")}</div></div>`; }

  _rows(path, per, body, icon) {
    const arr = this._get(path);
    return arr.map((x, i) => `${per && arr.length > per && i % per === 0 ? `<div class="sep">Strona ${i / per + 1}</div>` : ""}
      <div class="row" data-row="${i}" data-list="${path}"><div class="rowh"><span class="icb grip" title="Przeciągnij">${ic("grip", 22, 3)}</span>
        <button class="open" data-a="open" data-v="${i}" aria-expanded="${this.open === i}">${ic(icon || x.icon, 26)}<span>${esc(x.name || this._nm(x.entity))}<small>${this._hass.states[x.entity] ? "" : "Nie ma takiej encji! "}${esc(x.entity)}</small></span></button>
        <button class="icb" data-a="up" data-l="${path}" data-v="${i}" aria-label="W górę" ${i ? "" : "disabled"}>${ic("up", 20)}</button><button class="icb" data-a="down" data-l="${path}" data-v="${i}" aria-label="W dół" ${i < arr.length - 1 ? "" : "disabled"}>${ic("down", 20)}</button><button class="icb" data-a="del" data-l="${path}" data-v="${i}" aria-label="Usuń">${ic("trash", 20)}</button></div>
        ${this.open === i ? `<div class="body">${body(`${path}.${i}`, x)}</div>` : ""}</div>`).join("");
  }
  _editor() {
    const d = this.d, el = this.shadowRoot.querySelector(".ed"); let h = "";
    if (this.tab === "start") {
      h = `<div class="card"><h2>Temperatura i pogoda</h2>${this._pickf("start.indoor", "Temperatura w pokoju", ["sensor", "climate"], "Z tego czujnika powstaje też wykres.")}${this._pickf("start.outdoor", "Temperatura na zewnątrz", ["sensor", "weather"], "Puste = z prognozy.")}${this._pickf("start.weather", "Prognoza (ikonka pogody)", ["weather"])}</div>
        <div class="card"><h2>Kolejność przycisków</h2><p>Tak samo ułożą się strony przy przesuwaniu palcem.</p>${d.start.menu.map((m, i) => `<div class="row" data-row="${i}" data-list="start.menu"><div class="rowh"><span class="icb grip" title="Przeciągnij">${ic("grip", 22, 3)}</span><span class="open">${ic(MENU[m][1], 26)}<span>${MENU[m][0]}</span></span><button class="icb" data-a="up" data-l="start.menu" data-v="${i}" aria-label="W górę" ${i ? "" : "disabled"}>${ic("up", 20)}</button><button class="icb" data-a="down" data-l="start.menu" data-v="${i}" aria-label="W dół" ${i < 3 ? "" : "disabled"}>${ic("down", 20)}</button></div></div>`).join("")}</div>
        <div class="card"><h2>Dolny pasek</h2><p>Pokazuje stan tego, co przełączają fizyczne przyciski.</p><div class="two">${this._pickf("start.left", "Lewy", SWITCH)}${this._text("start.left_name", "Nazwa")}${this._pickf("start.right", "Prawy", SWITCH)}${this._text("start.right_name", "Nazwa")}</div></div>`;
    } else if (this.tab === "lights") {
      h = `<div class="card"><h2>Kafle świateł</h2><p>Po 6 na stronę. Przeciągnij, żeby zmienić kolejność, dotknij, żeby edytować.</p>${this._rows("lights", 6, (p) => `${this._text(`${p}.name`, "Nazwa na panelu", this._nm(this._get(`${p}.entity`)))}${this._pickf(`${p}.entity`, "Światło", ["light", "switch", "input_boolean"])}${this._pickf(`${p}.preset`, "Presety WLED (opcjonalnie)", ["select", "input_select"])}${this._iconf(`${p}.icon`)}`) || `<div class="empty">Nie ma jeszcze żadnego światła.</div>`}<button class="add" data-a="add" data-l="lights" data-d="light,switch,input_boolean" ${d.lights.length >= LIMIT.lights ? "disabled" : ""}>${ic("plus", 20)}Dodaj światła</button></div>
        <div class="card"><h2>Cały pokój</h2><p>Otwiera się po przytrzymaniu przycisku Światła przez 2 s.</p>${this._pickf("room", "Grupa świateł", ["light"])}</div>`;
    } else if (this.tab === "scenes") {
      h = `<div class="card"><h2>Sceny</h2><p>Po 9 na stronę. Oprócz scen mogą to być skrypty, automatyzacje i przyciski.</p>${this._rows("scenes", 9, (p) => `${this._text(`${p}.name`, "Nazwa na panelu", this._nm(this._get(`${p}.entity`)))}${this._pickf(`${p}.entity`, "Co uruchomić", RUN)}${this._iconf(`${p}.icon`)}`) || `<div class="empty">Nie ma jeszcze żadnej sceny.</div>`}<button class="add" data-a="add" data-l="scenes" data-d="${RUN.join(",")}" ${d.scenes.length >= LIMIT.scenes ? "disabled" : ""}>${ic("plus", 20)}Dodaj sceny</button></div>`;
    } else if (this.tab === "climate") {
      h = `<div class="card"><h2>Kaloryfer</h2>${this._pickf("climate.heater", "Termostat", ["climate"])}${this._text("climate.heater_name", "Nazwa")}</div><div class="card"><h2>Klimatyzacja</h2><p>Tryby i siłę nawiewu panel bierze z klimatyzatora.</p>${this._pickf("climate.ac", "Klimatyzator", ["climate"])}${this._text("climate.ac_name", "Nazwa")}${this._pickf("climate.turbo", "Co robi Turbo", ["script", "switch", "button", "scene"])}</div>`;
    } else if (this.tab === "media") {
      h = `<div class="card"><h2>Telewizor</h2><p>Źródła przełączasz strzałkami na panelu. Gdy TV jest niedostępny, panel pokaże „Wyłączony”.</p>${this._rows("media.sources", 0, (p) => `${this._text(`${p}.name`, "Nazwa na panelu", this._nm(this._get(`${p}.entity`)))}${this._pickf(`${p}.entity`, "Odtwarzacz", ["media_player"])}`, "tv") || `<div class="empty">Nie ma jeszcze żadnego źródła.</div>`}<button class="add" data-a="add" data-l="media.sources" data-d="media_player" ${d.media.sources.length >= LIMIT.sources ? "disabled" : ""}>${ic("plus", 20)}Dodaj źródło</button>${this._pickf("media.tv_on", "Czym włączyć TV (opcjonalnie)", [...RUN, "switch"], "Na przykład Wake on LAN albo skrypt z nadajnikiem IR.")}</div>
        <div class="card"><h2>Komputer</h2>${this._pickf("media.pc_state", "Skąd wiadomo, że działa", ["binary_sensor", "sensor", "switch", "device_tracker", "button"], "Może to być encja, która znika po wyłączeniu komputera.")}<div class="two">${this._pickf("media.pc_on", "Włącz", ["button", "script", "switch"])}${this._pickf("media.pc_restart", "Restart", ["button", "script"])}${this._pickf("media.pc_logout", "Wyloguj", ["button", "script"])}${this._pickf("media.pc_off", "Wyłącz", ["button", "script"])}</div></div>`;
    } else if (this.tab === "buttons") {
      h = BUTTONS.map(([k, n]) => { const b = d.buttons[k]; return `<div class="card"><h2>${n}</h2><label class="field"><span>Co ma zrobić</span><select class="in" data-p="buttons.${k}.action">${ACTIONS.map(([v, t]) => `<option value="${v}" ${v === b.action ? "selected" : ""}>${t}</option>`).join("")}</select></label>${b.action === "none" ? "" : `<div class="chips">${b.entities.map((e, i) => `<span class="chip">${esc(this._nm(e))}<button class="icb" data-a="del" data-l="buttons.${k}.entities" data-v="${i}" aria-label="Usuń ${esc(this._nm(e))}">${ic("x", 18)}</button></span>`).join("")}</div><button class="add" data-a="add" data-l="buttons.${k}.entities" data-d="${(b.action === "run" ? RUN : SWITCH).join(",")}">${ic("plus", 20)}Wybierz</button>`}</div>`; }).join("");
    } else {
      h = `<div class="card"><h2>Jasność</h2>${this._range("screen.bright", "Podczas używania", 5)}</div><div class="card"><h2>Wygaszacz</h2><label class="field"><span>Włącz po ilu sekundach (0 = nigdy)</span><input type="number" min="0" max="3600" data-p="screen.saver" value="${d.screen.saver}"></label><label class="check"><input type="checkbox" data-p="screen.saver_date" ${d.screen.saver_date ? "checked" : ""}>Pokaż datę pod godziną</label>${this._range("screen.dim_day", "Jasność w dzień")}${this._range("screen.dim_night", "Jasność w nocy")}<div class="two"><label class="field"><span>Noc od</span><input type="time" data-p="screen.night_from" value="${d.screen.night_from}"></label><label class="field"><span>Noc do</span><input type="time" data-p="screen.night_to" value="${d.screen.night_to}"></label></div>${this._pickf("screen.off_entity", "Całkiem zgaś ekran, gdy włączone jest", ["input_boolean", "binary_sensor", "switch", "schedule"], "Na przykład tryb snu. Dotknięcie zawsze budzi ekran.")}</div><div class="card"><h2>Plik ekranu</h2><p>${this.p.can_upload ? "Panel pobierze najnowszy ekran z GitHuba i sam go wgra. Trwa to około 10 minut, nie odłączaj wtedy prądu." : "Przycisk zadziała, gdy panel z oprogramowaniem Marmur będzie połączony."}</p><button class="btn" data-a="upload" ${this.p.can_upload ? "" : "disabled"}>Wgraj ekran na panel</button></div>`;
    }
    el.innerHTML = h;
  }

  // ------------------------------------------------------------- podgląd
  _temp(id) { const s = this._st(id); if (!s) return "–"; const v = dom(id) === "climate" ? s.attributes.current_temperature : dom(id) === "weather" ? s.attributes.temperature : s.state; return isNaN(parseFloat(v)) ? "–" : (Math.round(parseFloat(v) * 10) / 10).toLocaleString("pl-PL") + "°"; }
  _preview() {
    const el = this.shadowRoot.querySelector(".scr"); if (!el) return;
    const d = this.d, per = { lights: 6, scenes: 9 }[this.tab], n = per ? Math.max(1, Math.ceil(d[this.tab].length / per)) : 1; this.page = Math.min(this.page, n - 1);
    const from = this.page * (per || 0), now = new Date(), time = now.toLocaleTimeString("pl-PL", { hour: "2-digit", minute: "2-digit" }), date = now.toLocaleDateString("pl-PL", { weekday: "long", day: "numeric", month: "long" });
    const hd = (t, r = "") => `<div class="hd">${ic("back", 26)}${t}<small>${r}</small></div>`; let h = "", bg = MARBLE; el.className = "scr";
    if (this.tab === "start" || this.tab === "buttons") {
      el.className = "scr start"; const side = (k) => { const e = d.start[k], on = this._on(e); return `<div style="display:grid;justify-items:center;align-content:center;gap:6px;font-size:18px;color:${on ? "#f6ecd2" : "#b5ab95"}"><span>${e ? esc(d.start[`${k}_name`] || this._nm(e)) : "–"}</span><i style="width:120px;height:4px;border-radius:2px;background:${on ? "#f0cf86" : "#4a4437"}"></i></div>`; };
      h = `<div class="abs" style="left:26px;top:4px;font-size:96px;line-height:104px;letter-spacing:-2px;color:#fff">${time}</div><div class="abs" style="left:30px;top:108px;font-size:19px;color:#f0d79c">${esc(date)}</div>
        <div class="abs" style="right:14px;top:14px;width:144px;text-align:center"><div style="font-size:44px;line-height:48px;color:#fff">${this._temp(d.start.indoor)}</div><div style="font-size:17px;color:#f0d79c">w pokoju</div><div style="display:flex;justify-content:center;align-items:center;gap:8px;margin-top:8px;font-size:26px;font-weight:300;color:#e8c983">${ic("cloud", 28)}${this._temp(d.start.outdoor || d.start.weather)}</div></div>
        <div class="g menu" style="left:14px;right:14px;top:155px;height:90px;grid-template-columns:repeat(4,minmax(0,1fr))">${d.start.menu.map((m) => `<button class="t" data-a="tab" data-v="${m}">${ic(MENU[m][1], 34)}<span>${MENU[m][0]}</span></button>`).join("")}</div><div class="g" style="left:14px;right:14px;top:262px;height:50px;grid-template-columns:1fr 1fr">${side("left")}${side("right")}</div>`;
    } else if (this.tab === "lights") {
      h = hd("Światła") + `<div class="g" style="left:16px;right:18px;top:54px;bottom:16px;grid-template:repeat(2,minmax(0,1fr))/repeat(3,minmax(0,1fr))">${[...Array(6)].map((_, k) => { const i = from + k, x = d.lights[i]; if (!x) return `<div class="t free">${ic("plus", 26)}</div>`; const s = this._st(x.entity), on = this._on(x.entity), b = s?.attributes.brightness; return `<button class="t ${on ? "lit" : "dim"} ${this.open === i ? "sel" : ""}" data-a="open" data-v="${i}">${ic(x.icon, 36)}<span>${esc(x.name || this._nm(x.entity))}</span><small>${on ? (b ? Math.max(1, Math.round(b / 2.55)) + "%" : "Wł.") : "Wył."}</small></button>`; }).join("")}</div>`;
    } else if (this.tab === "scenes") {
      h = hd("Sceny") + `<div class="g" style="left:14px;right:14px;top:54px;bottom:16px;grid-template:repeat(3,minmax(0,1fr))/repeat(3,minmax(0,1fr))">${[...Array(9)].map((_, k) => { const i = from + k, x = d.scenes[i]; return x ? `<button class="t ${this.open === i ? "sel" : ""}" data-a="open" data-v="${i}">${ic(x.icon, 28)}<span>${esc(x.name || this._nm(x.entity))}</span></button>` : `<div class="t free"></div>`; }).join("")}</div>`;
    } else if (this.tab === "climate") {
      const row = (k, i, top) => { const e = d.climate[k]; if (!e) return `<div class="t free abs" style="left:14px;right:18px;top:${top}px;height:122px">Wybierz encję</div>`; const s = this._st(e), on = !!s && s.state !== "off", t = s?.attributes.temperature; return `<div class="g" style="left:14px;right:18px;top:${top}px;height:122px;grid-template-columns:150px 72px minmax(0,1fr) 72px"><div class="t ${on ? "fill" : "dim"}">${ic(i, 36)}<span style="font-size:20px">${esc(d.climate[`${k}_name`])}</span><small>${on ? "włączone" : "wyłączone"}</small></div><div class="t" style="font-size:40px">−</div><div style="display:grid;place-items:center;font-size:44px;color:#fff">${t == null ? "–" : Number(t).toLocaleString("pl-PL") + "°"}</div><div class="t" style="font-size:40px">+</div></div>`; };
      h = hd("Klimat", `${this._temp(d.start.indoor)} w pokoju`) + row("heater", "rad", 52) + row("ac", "snow", 182);
    } else if (this.tab === "media") {
      const x = d.media.sources[0], s = x && this._st(x.entity), on = !!s && !["off", "standby"].includes(s.state);
      h = `<div class="g" style="left:16px;right:18px;top:7px;height:42px;grid-template-columns:1fr 1fr"><div class="t fill" style="border-radius:21px">Telewizor</div><div class="t dim" style="border-radius:21px">Komputer</div></div>` + (x && on ? `<div class="g" style="left:16px;right:18px;top:58px;height:62px;grid-template-columns:56px minmax(0,1fr) 56px"><div class="t">${ic("back")}</div><div class="t dim"><span style="font-size:21px;color:#fff">${esc(x.name || this._nm(x.entity))}</span><small>${esc(s.attributes.media_title || s.attributes.app_name || "")}</small></div><div class="t">${ic("next")}</div></div><div class="g" style="left:16px;right:18px;top:130px;height:82px;grid-template-columns:repeat(3,1fr)"><div class="t">${ic("prevt", 34)}</div><div class="t fill">${ic("pp", 40)}</div><div class="t">${ic("nextt", 34)}</div></div><div class="g" style="left:16px;right:18px;top:222px;height:80px;grid-template-columns:repeat(4,1fr)">${["vd", "vu", "mute", "power"].map((i) => `<div class="t">${ic(i, 34)}</div>`).join("")}</div>` : `<div class="abs" style="left:0;right:0;top:74px;display:grid;justify-items:center;gap:6px;color:#a89f8a">${ic("tv", 64, 1.2)}<span style="font-size:30px;color:#f6ecd2">${x ? "Wyłączony" : "Dodaj źródło"}</span></div>${x ? `<div class="t fill abs" style="left:106px;width:240px;top:206px;height:78px;flex-direction:row;font-size:24px">${ic("power", 30)}Włącz</div>` : ""}`);
    } else { bg = ""; h = `<div class="abs" style="inset:0;background:#000;display:grid;place-content:center;justify-items:center;gap:4px"><div style="font-size:150px;line-height:150px;font-weight:300;letter-spacing:-4px;color:#f8e9c4">${time}</div>${d.screen.saver_date ? `<div style="font-size:27px;color:#dcbd78">${esc(date)}</div>` : ""}</div>`; }
    el.innerHTML = bg + h; this._fit();
    this.shadowRoot.querySelector(".pages").innerHTML = n > 1 ? `<button class="icb" data-a="page" data-v="-1" aria-label="Poprzednia strona" ${this.page ? "" : "disabled"}>${ic("back", 20)}</button>Strona ${this.page + 1} z ${n}<button class="icb" data-a="page" data-v="1" aria-label="Następna strona" ${this.page < n - 1 ? "" : "disabled"}>${ic("next", 20)}</button>` : "";
  }

  // -------------------------------------------------------------- zdarzenia
  async _click(e) {
    if (e.target.classList?.contains("modal")) return this._closePick();
    const b = e.target.closest("[data-a]"); if (!b || b.disabled) return;
    const { a, v, p, l } = b.dataset, i = Number(v);
    if (a === "menu") this.dispatchEvent(new Event("hass-toggle-menu", { bubbles: true, composed: true }));
    else if (a === "tab") { this.tab = v; this.open = null; this.page = 0; this.shadowRoot.querySelectorAll("nav button").forEach((x) => x.classList.toggle("on", x.dataset.v === v)); this._touch(); }
    else if (a === "open") { this.open = this.open === i ? null : i; const per = { lights: 6, scenes: 9 }[this.tab]; if (per && this.open !== null) this.page = Math.floor(i / per); this._touch(); if (b.closest(".scr")) this.shadowRoot.querySelector(`.ed [data-row="${i}"]`)?.scrollIntoView({ block: "nearest" }); }
    else if (a === "page") { this.page += i; this._preview(); }
    else if (a === "icon") { this._set(p, v); this._touch(); }
    else if (a === "del") { this._get(l).splice(i, 1); this.open = null; this._touch(); }
    else if (a === "up" || a === "down") this._move(l, i, a === "up" ? i - 1 : i + 1);
    else if (a === "pick") this._openPick({ path: p, domains: b.dataset.d.split(","), multi: false, sel: new Set([this._get(p)].filter(Boolean)) });
    else if (a === "add") this._openPick({ path: l, domains: b.dataset.d.split(","), multi: true, sel: new Set() });
    else if (a === "choose") { const k = this._pick; if (!k.multi) { this._set(k.path, v); return this._done(); } k.sel.has(v) ? k.sel.delete(v) : k.sel.add(v); this._list(); }
    else if (a === "clear") { this._set(this._pick.path, ""); this._done(); }
    else if (a === "close") this._closePick();
    else if (a === "ok") this._addMany();
    else if (a === "revert") { this.d = JSON.parse(this._saved); this.open = null; this._touch(); }
    else if (a === "save") this._save(b);
    else if (a === "export") { const u = URL.createObjectURL(new Blob([JSON.stringify(this.d, null, 2)], { type: "application/json" })); const x = document.createElement("a"); x.href = u; x.download = `nspanel-${this.p.node}.json`; x.click(); setTimeout(() => URL.revokeObjectURL(u), 1000); }
    else if (a === "upload") { if (!confirm("Wgrać ekran na panel? Potrwa to około 10 minut.")) return; b.disabled = true; try { await this._hass.callWS({ type: `${DOMAIN}/upload`, entry_id: this.p.entry_id }); this._msg("Panel pobiera ekran, postęp widać na nim samym"); } catch (e) { b.disabled = false; this._msg(`Nie udało się. ${e.message}`, true); } }
    else if (a === "import") this.shadowRoot.querySelector("input[type=file]").click();
  }
  _move(list, from, to) { const arr = this._get(list); const open = this.open !== null && list !== "start.menu" ? arr[this.open] : null; arr.splice(to, 0, arr.splice(from, 1)[0]); this.open = open ? arr.indexOf(open) : null; this._touch(); }
  _done() { this._closePick(); this._touch(); }
  // Pola tekstowe nie przerysowują edytora, inaczej klawiatura w telefonie chowałaby się po każdej literze.
  _input(e) {
    const t = e.target; if (t.type === "search") { this._pick.q = t.value; return this._list(); }
    const p = t.dataset?.p; if (!p || ["checkbox", "select-one"].includes(t.type)) return;
    if (["number", "range"].includes(t.type)) { if (t.value === "") return; this._set(p, Math.max(+t.min, Math.min(+t.max, Math.round(+t.value)))); const o = t.closest("label").querySelector("output"); if (o) o.textContent = t.value + "%"; }
    else if (t.type === "time") { if (t.value) this._set(p, t.value); } else this._set(p, t.value);
    this._touch(false);
  }
  async _change(e) {
    const t = e.target, p = t.dataset?.p;
    if (t.type === "file") { const f = t.files[0]; t.value = ""; if (!f) return; try { const x = JSON.parse(await f.text()); if (!x || typeof x !== "object" || Array.isArray(x)) throw new Error(); await this._send(x); this._msg("Układ wczytany i zapisany"); } catch (err) { this._msg(err?.message ? `Nie wczytano: ${err.message}` : "To nie jest plik z układem panelu", true); } }
    else if (t.dataset?.f === "panel") { if (this.dirty && !confirm("Porzucić niezapisane zmiany?")) { t.value = this.p.entry_id; return; } this._use(this.panels.find((x) => x.entry_id === t.value)); }
    else if (t.type === "checkbox" && p) { this._set(p, t.checked); this._touch(false); }
    else if (t.type === "select-one" && p) { const b = this._get(p.replace(/\.action$/, "")), was = b.action === "run"; b.action = t.value; if (t.value === "none" || was !== (t.value === "run")) b.entities = []; this._touch(); }
  }
  async _send(layout) { const r = await this._hass.callWS({ type: `${DOMAIN}/save`, entry_id: this.p.entry_id, layout }); this.panels[this.panels.indexOf(this.p)] = r; this.p = r; this.d = copy(r.layout); this._saved = JSON.stringify(r.layout); this._touch(); }
  async _save(b) { b.disabled = true; try { await this._send(this.d); this._msg("Zapisano"); } catch (e) { this._msg(`Nie zapisano. ${e.message}`, true); } finally { b.disabled = false; } }

  // przeciąganie: wskaźnik, więc działa też palcem
  _drag(e) {
    const g = e.target.closest(".grip"); if (!g) return; e.preventDefault();
    const row = g.closest(".row"), list = row.dataset.list, from = +row.dataset.row, rows = [...this.shadowRoot.querySelectorAll(`.row[data-list="${list}"]`)]; let to = from; row.classList.add("drag");
    const mv = (x) => { to = rows.findIndex((r) => { const b = r.getBoundingClientRect(); return x.clientY < b.top + b.height / 2; }); if (to < 0) to = rows.length; rows.forEach((r, i) => r.classList.toggle("over", i === to)); };
    const end = (x) => { window.removeEventListener("pointermove", mv); window.removeEventListener("pointerup", end); window.removeEventListener("pointercancel", end); row.classList.remove("drag"); rows.forEach((r) => r.classList.remove("over")); const t = to > from ? to - 1 : to; if (x.type === "pointerup" && t !== from) this._move(list, from, t); };
    window.addEventListener("pointermove", mv); window.addEventListener("pointerup", end); window.addEventListener("pointercancel", end);
  }

  // -------------------------------------------------------- wybór encji
  _openPick(k) {
    this._pick = { q: "", ...k }; clearTimeout(this._mt);
    this.shadowRoot.querySelector(".holder").innerHTML = `<div class="modal"><div class="dlg" role="dialog" aria-modal="true" aria-label="Wybierz encję"><div class="top"><input type="search" placeholder="Szukaj: nazwa, pokój albo encja" aria-label="Szukaj"><button class="icb" data-a="close" aria-label="Zamknij">${ic("x", 22)}</button></div><div class="list"></div><div class="foot">${k.multi ? `<button class="btn gold" data-a="ok">Dodaj</button>` : this._get(k.path) ? `<button class="btn" data-a="clear" ${/\.entity$/.test(k.path) ? "hidden" : ""}>Wyczyść pole</button>` : ""}</div></div></div>`;
    this._list(); this.shadowRoot.querySelector("input[type=search]").focus();
  }
  _closePick() { this._pick = null; this.shadowRoot.querySelector(".holder").innerHTML = ""; }
  _list() {
    const k = this._pick, norm = (s) => s.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/ł/g, "l"), words = norm(k.q).split(/\s+/).filter(Boolean);
    const used = k.multi ? new Set(this._get(k.path).map((x) => x.entity || x)) : new Set();
    const all = Object.keys(this._hass.states).filter((id) => k.domains.includes(dom(id)) && !used.has(id)).map((id) => ({ id, n: this._nm(id), r: this._area(id) })).filter((x) => { const t = norm(`${x.n} ${x.id} ${x.r}`); return words.every((w) => t.includes(w)); })
      .sort((a, b) => k.sel.has(b.id) - k.sel.has(a.id) || !!this._st(b.id) - !!this._st(a.id) || a.n.localeCompare(b.n, "pl"));
    this.shadowRoot.querySelector(".list").innerHTML = all.slice(0, 150).map((x) => `<button data-a="choose" data-v="${esc(x.id)}" class="${k.sel.has(x.id) ? "on" : ""}" aria-pressed="${k.sel.has(x.id)}"><span>${esc(x.n)}<small>${esc([x.r, x.id, this._st(x.id) ? "" : "niedostępna"].filter(Boolean).join(" · "))}</small></span>${k.sel.has(x.id) ? "✓" : ""}</button>`).join("") + (all.length > 150 ? `<div class="empty">Pokazuję 150 z ${all.length}. Wpisz coś, żeby zawęzić.</div>` : all.length ? "" : `<div class="empty">Nic nie znaleziono.</div>`);
    const ok = this.shadowRoot.querySelector("[data-a=ok]"); if (ok) { ok.textContent = k.sel.size ? `Dodaj (${k.sel.size})` : "Dodaj"; ok.disabled = !k.sel.size; }
  }
  _addMany() {
    const { path, sel } = this._pick, arr = this._get(path), max = { lights: LIMIT.lights, scenes: LIMIT.scenes, "media.sources": LIMIT.sources }[path] || 99;
    const guess = (id) => { const t = `${id} ${this._nm(id)}`.toLowerCase(); for (const [w, i] of [["biurk|desk", "desk"], ["nocn|lamp", "lamp"], ["wall|scian|ścian", "wall"], ["tv", "tvled"], ["sufit|gorn|górn|ceil", "ceiling"], ["led|wled", "strip"]]) if (new RegExp(w).test(t)) return i; return "bulb"; };
    const ids = [...sel].slice(0, max - arr.length), cut = sel.size > ids.length;
    for (const id of ids) arr.push(path === "lights" ? { entity: id, name: "", icon: guess(id), preset: "" } : path === "scenes" ? { entity: id, name: "", icon: "star" } : path === "media.sources" ? { entity: id, name: "" } : id);
    this._done(); if (cut) this._msg(`Mieści się najwyżej ${max}, reszty nie dodałem`, true);
  }
}
if (!customElements.get("marmur-panel")) customElements.define("marmur-panel", MarmurPanel);
