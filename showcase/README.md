# MEGA65 Showcase

Przykłady i ćwiczenia pokazujące natywne możliwości MEGA65 przez działające programy.
W repozytorium są też [porty 68 przykładów Oscar64](../docs/SAMPLES.md)
i [96 lekcji OscarTutorials](../tutorials/README.md).

| Program na D81 | Co pokazuje | Jak uruchomić |
| --- | --- | --- |
| `PRISM` | Prism Forge, autorski brick breaker. Plansza H640, pełnokolorowe kafle, siedem 16-kolorowych sprite’ów, muzyka i efekty na czterech SID-ach. | Joystick 2 steruje paletką. Fire lub spacja wypuszcza piłkę. M włącza lub wyłącza muzykę. |
| `ORBITAL` | Orbital Freight. Niezależnie przewijane warstwy Full Color i Nibble Color z Raster Rewrite Buffer, efektem paralaksy i statkiem kurierskim. | Spacja zatrzymuje lub wznawia animację. |
| `ATTIC AURORA` | Animacja FCM przesyłana z Attic RAM przez DMAgic do dwóch buforów w Chip RAM. | Program generuje klatki po starcie. Wymaga Attic RAM. |
| `HIRES` | Tekst i grafika w natywnych 640×400. | [Lekcje grafiki](tutorials/graphics/README.md) |
| `PALETTE` | Full Color i programowalna paleta VIC-IV. | [Lekcje grafiki](tutorials/graphics/README.md) |
| `SPRITES` | 16-kolorowe sprite’y i obsługa rastra. | [Lekcje grafiki](tutorials/graphics/README.md) |
| `SID STEREO` | Oryginalny utwór na czterech SID-ach. | [Lekcje dźwięku](tutorials/audio/README.md) |
| `AUDIO DMA` | Jednoczesne odtwarzanie próbek PCM 8- i 16-bit. | [Lekcje dźwięku](tutorials/audio/README.md) |
| `MATH UNIT` | Sprzętowe mnożenie 32×32 i dzielenie Q32.32, z pomiarem czasu CIA. | [Lekcja jednostki arytmetycznej](tutorials/math/README.md) |
| `FRACTAL` | Mandelbrot 640×200 z użyciem sprzętowego mnożnika i DMAgic. | 1–3 zmieniają kadr, spacja przełącza cykl palety. [Opis](examples/fractal/README.md) |
| `FAR CPU` | 45GS02 ładuje, dodaje i zapisuje po 32 bity w pamięci Attic. | Wymaga Attic RAM. [Lekcja 45GS02](tutorials/cpu/README.md) |
| `GLASS SIGNAL` | Sprzętowe mieszanie kolorów VIC-IV i gładkie krawędzie. | Spacja zmienia tło i kolor. [Lekcja kompozycji](tutorials/compositing/README.md) |
| `SD GALLERY` | Galeria natywnych obrazów FCM ładowanych z FAT32 przez Hyppo. | Umieść zawartość katalogu `sd_gallery-assets` w katalogu głównym SD. [Lekcja pamięci masowej](tutorials/storage/README.md) |

## Budowa i odtwarzanie

Użyj Oscar64 z nagłówkami tej samej wersji i Xemu z własnym ROM-em BASIC 65.
Sprawdzone wersje to Oscar64 `8df82b0`, Xemu `40dfef0` w trybie PAL i BASIC 65 ROM 920413.
Z katalogu repozytorium:

```sh
export OSCAR64=/ścieżka/do/oscar64
python3 showcase/build.py /katalog/wyników --disk
```

Budowa obrazu D81 używa `c1541` z pakietu VICE. Możesz dołączyć nazwy
pojedynczych programów, np. `prism_forge hires`, lub użyć `--opt 0` do
porównania listingu.
Dla galerii skrypt tworzy też katalog `sd_gallery-assets` z plikami
FCM. Przy ręcznym uruchamianiu w Xemu użyj go jako katalogu prywatnej
karty przez `-virtsd -sdimg /ścieżka/do/sd_gallery-assets`.

Zamontuj `showcase.d81` w napędzie 8 i wpisz w BASIC 65 `RUN"PRISM"`.
W Xemu włącz joystick obsługiwany strzałkami na porcie 2. Prawy Ctrl to Fire.
Pojedynczy PRG możesz też otworzyć w Xemu tak:

```sh
xmega65.native -rom /ścieżka/do/MEGA65.ROM -prgmode 65 \
  -prg /katalog/wyników/prism_forge.prg -curskeyjoy -joyport 2
```

W Prism Forge odbijaj piłkę różnymi częściami paletki, aby zmienić jej kąt.
Rozbicie wszystkich cegieł otwiera następną falę. Po utracie ostatniego
życia Fire zaczyna nową grę. Gra przejmuje VIC-IV, DMA i SID-y do resetu.

## Jak czytać kod Prism Forge

1. [Generator grafiki](examples/prism_forge/assets.py) tworzy własne kafle,
   font, palety i sprite’y. Każdy logiczny kafel 16×8 jest parą glifów
   8×8. VIC-IV pobiera 80 glifów w wierszu w trybie H640.
2. [Kod gry](examples/prism_forge/breakout.c) przenosi atlas do Chip RAM
   przez DMAgic. Ekran CHR16 ma krok 160 bajtów. Wskaźniki sprite’ów są
   16-bitowe, a 4-bitowe kolory każdego sprite’a korzystają z odrębnych
   16 wpisów w palecie.
3. Pozycje piłki są zapisane z dokładnością 1/16 piksela logicznego.
   Po trafieniu zmieniają się tylko odpowiednie kafle planszy i licznik.
   Cztery sprite’y rysują iskry, a osobny SID gra efekt kolizji.


## Próby w emulatorze

Ustaw `OSCAR64`, `XEMU` oraz `MEGA65_ROM` na pełne ścieżki.
Na Linuksie potrzebne są Xvfb, xdotool, xwininfo, ImageMagick, Pillow
oraz sterownik audio SDL `disk`.

```sh
bash showcase/check.sh /katalog/audytu
```

Skrypt buduje wszystkie programy przy `-O0` i `-O2`, sprawdza każdą
demonstrację i porównuje zawartość D81 z plikami PRG. Zachowuje obraz
dysku, nagrania, zrzuty, listingi i logi w podanym katalogu.
