# Protokół panelu, wersja 1

Integracja liczy, co ma być na ekranie, i wysyła gotowe teksty. Panel je tylko rysuje i odsyła dotknięcia. Dzięki temu zmiana układu nie wymaga nowego TFT.

## Home Assistant → panel

Akcja API w ESPHome `marmur_set(key: string, value: string)`, w HA widoczna jako `esphome.<urządzenie>_marmur_set`. Wysyłane są tylko pola, które się zmieniły. Pola wartości rozdziela `|`.

| Klucz | Wartość |
|---|---|
| `proto` | wersja protokołu |
| `start` | temperatura w pokoju, na zewnątrz, stan pogody |
| `menu` | kolejność stron: `lights`, `climate`, `media`, `scenes` |
| `left`, `right` | nazwa, włączone (0/1) |
| `buttons` | czy lewy i prawy przycisk mają ustawiony dwuklik (0/1); bez niego krótkie naciśnięcie działa od razu |
| `lights` | liczba świateł |
| `light0`…`light23` | włączone, jasność w % (puste = bez ściemniania), kolor `rrggbb`, ikona, nazwa, preset, ma presety (0/1) |
| `room` | włączone, jasność, kolor |
| `scenes` | liczba scen |
| `scene0`…`scene26` | ikona, nazwa |
| `heater`, `ac` | tryb, co robi, cel, teraz, lista trybów po przecinku, nawiew, nazwa, ma Turbo (0/1), krok, najmniej, najwięcej; pusty tekst = ukryj |
| `media` | włączone, liczba źródeł, nazwa źródła, co gra, odtwarza (0/1), głośność w %, wyciszone, da się włączyć |
| `pc` | działa, ma włącz, restart, wyloguj, wyłącz (0/1) |
| `screen` | sekundy do wygaszacza, data (0/1), jasność, jasność wygaszacza (0 = zgaś), noc (0/1) |
| `history` | 48 temperatur × 10 po przecinku, od najstarszej (puste = brak danych) |

Druga akcja, `marmur_upload`, każe panelowi pobrać plik ekranu z GitHuba i wgrać go na wyświetlacz.

## Panel → Home Assistant

Zdarzenie `esphome.nspanel_marmur` z polami `node`, `cmd`, `slot`, `value`. W HA trzeba włączyć urządzeniu ESPHome opcję „Zezwól urządzeniu na wykonywanie akcji Home Assistant”.

| `cmd` | `slot` | `value` |
|---|---|---|
| `ready` | | wersja oprogramowania; w odpowiedzi przychodzi komplet pól |
| `button` | `left_short`, `left_long`, `left_double`, `right_…` | |
| `light_toggle` | numer | |
| `light_level`, `light_color`, `light_preset` | numer | 1–100, `rrggbb`, `1` lub `-1` |
| `room_level`, `room_color` | | jak wyżej |
| `scene` | numer | |
| `climate_step`, `climate_mode`, `climate_fan` | `heater`, `ac` | liczba kroków, tryb, `1` lub `-1` |
| `turbo` | | |
| `media_play`, `media_next`, `media_prev`, `media_louder`, `media_quieter`, `media_mute`, `media_power`, `media_next_source`, `media_prev_source` | | |
| `pc_on`, `pc_restart`, `pc_logout`, `pc_off` | | |
| `history` | | prośba o wykres |
