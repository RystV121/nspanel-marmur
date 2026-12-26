# NSPanel Marmur

Integracja Home Assistant do ściennego Sonoff NSPanel z czarno-złotym ekranem. Układ kafli, czujniki i przyciski ustawiasz w menu, bez YAML-a i bez ponownego wgrywania ekranu.

> **Wersja 0.1.0, w budowie.** Menu i logika działają. Ekran (TFT) i konfiguracja ESPHome powstają, więc panel nie pokaże jeszcze nowego układu.

## Instalacja

1. HACS → ⋮ → Niestandardowe repozytoria → adres tego repo, typ **Integracja** → Pobierz.
2. Uruchom ponownie Home Assistanta.
3. Ustawienia → Urządzenia i usługi → Dodaj integrację → **NSPanel Marmur**. Wpisz nazwę urządzenia z ESPHome (`name:` w YAML-u panelu).
4. W pasku bocznym pojawi się **NSPanel** (tylko dla administratorów).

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

- Jak panel rozmawia z integracją: [docs/PROTOKOL.md](docs/PROTOKOL.md)
- Testy: `pip install pytest-homeassistant-custom-component` i `pytest`
