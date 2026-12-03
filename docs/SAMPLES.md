# Pokrycie przykładów Oscar64 na MEGA65

[Pełne źródła przykładów MEGA65](../native/ports/examples/README.md)

Każdy przykład jest próbą uzasadniającą zakres `include/mega65`. Punktem
odniesienia jest katalog `samples` z rewizji `156307c` Oscar64. Próby
uruchomieniowe korzystają z Xemu `40dfef0` i BASIC 65 V920413. Pokrycie
zapisujemy osobno dla budowy oraz wyniku, który można odczytać z emulatora.
[Źródła przykładów](https://github.com/drmortalwombat/oscar64/tree/156307c3e6433839858feae59dea9dac400720bf/samples)

## Punkt wyjścia

[Macierz budowy](samples-build.tsv) ma po jednym wierszu dla 67 źródeł C
i jednego C++. Wszystkie się kompilują z `-tm=mega65 -n -O2`. Zachowano
typ CRT dla sześciu programów kartridżowych oraz definicje z reguł budowy
`tsr` i `sprmux32`. Trzy obrazy dysków utworzono jako D81. Zbudowano
każde źródło ze standardowymi ścieżkami i z dodatkowym `-i=include`.
W obydwu przebiegach 62 główne PRG, 12 PRG nakładek, 6 CRT i 3 D81
są identyczne bajt w bajt. W 66 źródłach jest bezpośrednie
`#include <c64/…>`.
Dwa pozostałe to `helloworld` i `mbtext`, który ma adresy C64 wprost w kodzie.

```sh
OSCAR64=/ścieżka/do/oscar64 python3 tests/samples/build_matrix.py \
    upstream/oscar64/samples "$PWD/include" /nowy/katalog/wyników
```

Skrypt zapisuje oba zestawy binariów, listingi, logi i `build.tsv`.
Kolumna `binary` porównuje zawartość plików wynikowych. Bezpośrednie
nagłówki są wskazówką do czytania źródeł. Zależności pośrednie i adresy
zapisane w C ustalamy per przykład.

## Pierwsze pomiary w Xemu

| Źródło | Wynik oryginału przy `-tm=mega65` | Wynik adaptacji lub wymaganie |
| --- | --- | --- |
| `stdio/helloworld.c` | Wyświetla „Hello World” i wraca do `READY.`. | Działa na standardowym `stdio.h`. |
| `fractals/mbtext.c` | Wypełnia RAM pod `$0400` bajtami `$A0`. VIC-IV nadal wyświetla 80 kolumn z `$0800`. | Układ 40×25 z `video_text_set`, ekran pod `$4000`, 15 kolorów widocznych na zrzucie. Algorytm fraktala pozostał ten sam. |
| `rasterirq/colorbars.c` | Próbka brzegu ekranu ma jeden kolor. Program nie wyświetla sekwencji pasów z przykładu. | Potrzebny jest natywny harmonogram wielu zmian w ramach jednej klatki. P4 daje pojedyncze porównanie rastra. |

### Budowa mbtext dla MEGA65

```sh
patch -o mbtext.c "$OSCAR64_SOURCE/samples/fractals/mbtext.c" \
    samples/mega65/fractals/mbtext.patch
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=mbtext.prg mbtext.c
```

Wariant przejmuje VIC-IV do resetu, dzięki czemu fraktal pozostaje na ekranie.
Przy `-O0` i `-O2` wszystkie 1000 atrybutów w Color RAM zgadza się
z obliczeniem kontrolnym. Próbki środków komórek na zrzucie potwierdzają
zgodność kolorów.

Przy adaptacji `mbtext` kompilator `156307c -O2` odrzucał prawidłowy
stały układ przy porównaniu adresu z górną granicą Chip RAM.
Równoważne `address > limit - 1` przywróciło zapis rejestrów VIC-IV.
Próba `static_layout` w P2 mierzy teraz ten przypadek przy `-O0` i `-O2`.

## Macierz uruchomień

Poniższe tory zapisują po jednym wierszu na źródło. Każdy wiersz wskazuje
natywny profil i sprawdzany efekt. Programy startują z BASIC 65 albo
z kartridża MEGA65. Pliki w macierzy budowy powyżej są punktem
porównania, a o odbiorze decydują próby portów w Xemu.

| Przykłady | Macierz i instrukcja |
| --- | --- |
| Fraktale, bitmapa, multicolor i cząstki | [21 wierszy](../tests/samples/graphics/coverage.tsv) · [Budowa i test](../tests/samples/graphics/README.md) |
| Raster | [3 wiersze](../tests/samples/raster/coverage.tsv) · [Budowa i test](../tests/samples/raster/README.md) |
| Przewijanie i crawlery | [7 wierszy](../tests/samples/native_scroll/coverage.tsv) · [Budowa i test](../samples/mega65/scrolling/README.md) |
| Sprite’y | [5 wierszy](../tests/samples/native_sprites/coverage.tsv) · [Budowa i test](../samples/mega65/sprites/README.md) |
| KERNAL oraz mapa pamięci | [18 wierszy](../tests/samples/storage/coverage.tsv) · [KERNAL](../samples/mega65/kernalio/README.md) · [Mapa pamięci](../samples/mega65/memmap/README.md) |
| Odpowiedniki kartridży | [6 wierszy](../tests/samples/cartridge/coverage.tsv) · [Budowa i test](../samples/mega65/cartridge/README.md) |
| Breakout | [1 wiersz](../tests/samples/breakout/coverage.tsv) · [Budowa i test](../samples/mega65/games/breakout.md) |
| Pozostałe gry | [6 wierszy](../tests/samples/native_games/coverage.tsv) · [Budowa i test](../samples/mega65/games/README.md) |
| Konsola | [1 wiersz](../tests/samples/originals/coverage.tsv) · [Budowa i test](../tests/samples/originals/README.md) |

Ustaw `OSCAR64_SOURCE="$PWD/upstream/oscar64"` i zmienne `OSCAR64`, `XEMU` oraz `MEGA65_ROM`
jak w [README](../README.md#run-the-tests). Potrzebne są też VICE `c1541`,
Pillow oraz Xvfb i `xdotool` do obserwacji żywych kadrów i wejścia.
`ARTIFACTS` zachowuje pliki wyjściowe, w tym PRG, D81, CRT, zrzuty i logi.

```sh
python3 tests/samples/check_coverage.py --require-all --matrix > coverage.tsv
python3 tests/samples/check_coverage.py --require-all --run
tests/run_all.sh
```

Pierwsze dwa polecenia odrzucają niekompletną macierz, wpisy trybu
zgodności i rozbieżność z przypiętym katalogiem `samples`. Drugie
uruchamia próby wszystkich wierszy i kontroluje, czy każdy przykład
zgłosił wynik `PASS`. Ostatnie wykonuje regresję P1–P7.
