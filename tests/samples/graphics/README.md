# Przykłady graficzne Oscar64 w natywnym trybie MEGA65

Porty zachowują algorytmy i format bitmap z przykładów Oscar64 `156307c`. Większość zmian to łatki na oryginalne C. Porty `paint` i `splitscreen` mają własne źródła, ponieważ przechodzą na kolejkę ASCII VIC-IV i natywną obsługę rastra. Rysowanie nadal wykonują procedury z `gfx/bitmap.h` i `gfx/mcbitmap.h`. [Przykłady upstream](https://github.com/drmortalwombat/oscar64/tree/156307c3e6433839858feae59dea9dac400720bf/samples)

`video_bitmap_set` wybiera natywne źródła VIC-IV przez SCRNPTR, CHARPTR i COLPTR. Piksele mają format komórek po osiem bajtów w 40 kolumnach i 25 wierszach. Obraz monochromatyczny ma 320×200 pikseli, a wielokolorowy 160×200 pikseli. Oba używają 8000 bajtów bitmapy i 1000 bajtów atrybutów ekranu. Tryb wielokolorowy używa też 1000 bajtów Color RAM. Bitmapa musi być wyrównana do 8 KiB. Porty mają obraz pod `$A000` i atrybuty pod `$8400`. Oba `func3d` mają atrybuty pod `$9C00` i siatkę 21×21 wierzchołków, żeby zostawić miejsce na tablice, stos i kod. Zakres matematyczny rysowanej funkcji pozostaje ten sam. [Natywne adresy VIC-IV](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)

Przykłady uruchamia się przez BASIC 65. Przejmują ekran do resetu. W `lines` klawisz przechodzi od ostatniego wzoru linii do wyczyszczenia. W `mbzoom` WASD przewija, a `+` i `-` zmieniają powiększenie. W `paint` WASD albo joystick portu 2 przesuwają celownik, cyfry wybierają kolor, spacja i FIRE malują, E wymazuje pędzlem, F wypełnia obszar, a Return czyści bitmapę. Uruchom `splitscreen` w Xemu z `-videostd 0 -lockvideostd`, ponieważ podział bitmapy i pola tekstowego jest ustawiony dla PAL. Wpisz trzy liczby oddzielone odstępami, np. `112 44 14`, i zatwierdź Return.

## Budowa i próby

```sh
export OSCAR64_SOURCE=/ścieżka/do/oscar64
export OSCAR64=/ścieżka/do/oscar64-bin
export XEMU=/ścieżka/do/xmega65
export MEGA65_ROM=/ścieżka/do/MEGA65.ROM
ARTIFACTS=/katalog/wyników tests/samples/graphics/run.sh
```

Wymagany jest ROM BASIC 65 V920413, Python 3 z Pillow i program `patch`. Podanie nazw, np. `hiresmc/paint hires/splitscreen`, ogranicza próby. Opcja `-O 0 -O 2` powtarza je przy obu optymalizacjach. Runner składa porty, ładuje PRG przez `-prgmode 65`, sprawdza RAM, ustawienia wideo i rzeczywiste piksele. Warianty testowe zatrzymują kolejne fazy animacji klawiszem. Fraktale mają próbki z niezależnym obliczeniem, sortowanie sprawdza wszystkie 160 wysokości, a ruch cząstek porównuje rzeczywiste klatki z iteracji 40 i 100. Dla `splitscreen` odczyt debuggera jest wykonywany na żywo, bo Xemu potrafi przy wyjściu dorysować ramkę z zatrzymanym CPU. Wyniki trafiają pod `ARTIFACTS/graphics`.

Przykład samodzielnej budowy łatki bez zatrzymań testowych

```sh
patch --batch --fuzz=0 -o /tmp/lines.c \
  "$OSCAR64_SOURCE/samples/hires/lines.c" samples/mega65/hires/lines.patch
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" \
  "-i=$PWD/samples/mega65/hires" -o=/tmp/lines.prg /tmp/lines.c
```

Samodzielny `splitscreen.c` wymaga również `-i=$PWD/samples/mega65/rasterirq`. Lista sprawdzonych uruchomień jest w [coverage.tsv](coverage.tsv).
