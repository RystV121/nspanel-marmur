![NSPanel Marmur](docs/baner.png)

# NSPanel Marmur

Integracja Home Assistant do ściennego Sonoff NSPanel z czarno-złotym ekranem. Układ kafli, czujniki i przyciski ustawiasz w menu, bez YAML-a i bez ponownego wgrywania ekranu.

> Tylko model **EU**, napisy po polsku. Program i ekran działają na prawdziwym panelu, ale projekt jest świeży.

## Instalacja

1. HACS → ⋮ → Niestandardowe repozytoria → adres tego repo, typ **Integracja** → Pobierz.
2. Uruchom ponownie Home Assistanta.
3. Ustawienia → Urządzenia i usługi → Dodaj integrację → **NSPanel Marmur**. Wpisz nazwę urządzenia z ESPHome (`name:` w YAML-u panelu).
4. W pasku bocznym pojawi się **NSPanel** (tylko dla administratorów).

## Panel

Potrzebny jest NSPanel, na którym działa już ESPHome. Nic nie rozkręcasz, całość idzie przez Wi-Fi.

1. W ESPHome otwórz panel i podmień `packages:` na te z pliku [esphome/przyklad.yaml](esphome/przyklad.yaml). Zostaw swoją nazwę urządzenia, Wi-Fi, hasło OTA i klucz API.
2. Install → Wirelessly.
3. Ustawienia → Urządzenia i usługi → ESPHome → panel → Konfiguruj → włącz **Zezwól urządzeniu na wykonywanie akcji Home Assistant**.
4. Menu NSPanel → Ekran → **Wgraj ekran na panel**. Trwa to około 10 minut, nie odłączaj wtedy prądu. Jeśli się przerwie, naciśnij jeszcze raz.
5. Gdy światło wisi na przekaźniku panelu, włącz w urządzeniu **Lewy przycisk steruje przekaźnikiem 1**. Wtedy działa też bez Home Assistanta.

Powrót: przywróć poprzednie `packages:` w ESPHome i wgraj z powrotem poprzedni plik TFT.

## Co ustawisz w menu

| Zakładka | Co tam jest |
|---|---|
| Start | temperatura w pokoju i na zewnątrz, kolejność przycisków, dolny pasek |
| Światła | do 24 świateł, 6 na stronę, nazwa, ikona, presety WLED, grupa „cały pokój” |
| Sceny | do 27 scen, skryptów, automatyzacji i przycisków, 9 na stronę |
| Klimat | kaloryfer i klimatyzacja; tryby i nawiew panel bierze z urządzenia |
| Media | do 4 odtwarzaczy, włączanie TV, komputer |
| Przyciski | krótko, przytrzymanie i dwuklik, osobno dla lewego i prawego |
| Ekran | jasność, wygaszacz, noc, całkowite gaszenie |

**Eksport** zapisuje układ do pliku, **Import** go wczytuje.

## Dla programistów

- Program panelu: `components/marmur/core.h` (bez zależności od ESPHome), pakiet w `esphome/`, ekran w `tft/`
- Jak panel rozmawia z integracją: [docs/PROTOKOL.md](docs/PROTOKOL.md)
- Testy: `pip install pytest-homeassistant-custom-component` i `pytest`

## Licencje

Napisy na ekranie używają kroju [Jost](https://github.com/indestructible-type/Jost) (SIL Open Font License 1.1).
