# Grafika VIC-IV

Lekcje startują jako natywne PRG z BASIC 65. Każda przejmuje ekran i rejestry
MEGA65 do resetu. Zbuduj wybraną lekcję z katalogu głównego repozytorium.

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=hires.prg showcase/tutorials/graphics/hires.c
xmega65.native -rom /ścieżka/do/MEGA65.ROM -prgmode 65 -prg hires.prg
```

## Sygnał w 640×400

[hires.c](hires.c) wyświetla 80×50 komórek po 8×8 pikseli. Włączają to bity
H640 i V400 w `$D031`, wraz ze skalą Y w `$D05B` i liczbą wierszy w `$D07B`.
CHR16 umożliwia wskazanie ponad 256 glifów. Obszar wykresu zajmuje 1664 glify
po osiem bajtów. W pozostałych komórkach działa font systemowy.

Jeden piksel wykresu jest jednym bitem w odpowiednim wierszu glifu. DMA
kopiuje 8000 bajtów atrybutów pod fizyczny adres `$FF80000`, więc podpis
w ostatnim wierszu korzysta z pamięci poza oknem CPU w `$D800`.
[Rejestry rozdzielczości i układu obrazu](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)

## 256 indeksów RGB w jednym obrazie

[palette.c](palette.c) wykorzystuje CHR16 i FCLRHI. Każdy identyfikator
powyżej 255 oznacza kafel FCM z 64 bajtami danych od adresu `id × 64`.
Każdy bajt wybiera jeden z 256 wpisów palety. Po lewej każdy kafel
wypełnia kolejny kolor palety 8×8×4. Po prawej piksele wewnątrz kafla
zmieniają kolor niezależnie, tworząc proceduralny obraz orbity.
Indeks zero odsłania tło. Piksel `$FF` używa koloru komórki, dlatego
ustawiamy go na wpis `$FF` palety. Nagłówki korzystają z glifów
o identyfikatorach poniżej 256.
[Kontrakt FCM i CHR16](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L446)

## Osiem sprite’ów i zmiany w rastrze

[sprites.c](sprites.c) animuje osiem sprzętowych obiektów 16×28 pikseli
nad pasami tła. Jedna bitmapa zawiera po dwa czterobitowe piksele na bajt,
ze wspólną wysokością 28 linii. Każdy z ośmiu wskaźników 16-bitowych wybiera
tę samą bitmapę, lecz VIC-IV pobiera odcienie z osobnego zakresu palety
dla danego sprite’a. Indeks koloru to `numer sprite’a × 16 + wartość piksela`.

Paleta tekstu i tła jest oddzielna od palety sprite’ów. Harmonogram
przerwań przełącza kolor tła w kilku miejscach rastra. Gdy ostatnie zdarzenie
klatki się wykona, kod główny przesuwa sprite’y na następną klatkę.
[Tryby i palety sprite’ów](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L3140)

## Sprawdzenie w Xemu

Ustaw `OSCAR64`, `XEMU` i `MEGA65_ROM` na ścieżki do kompilatora, emulatora
i ROM-u BASIC 65 920413. Weryfikator korzysta z Pillow, xdotool, xwininfo
i polecenia `import` z ImageMagick.

```sh
python3 showcase/build.py build/graphics-O0 hires palette sprites --opt 0
python3 showcase/build.py build/graphics-O2 hires palette sprites --opt 2
xvfb-run -a -s '-screen 0 1280x900x24 -noreset' \
    python3 showcase/tutorials/graphics/verify.py \
    build/graphics-O0 build/graphics-O2 build/graphics-check
```

Skrypt potwierdza natywny start w BASIC 65 i porównuje punkty wykresu
oraz wszystkie pola palety z oczekiwanymi wartościami. Rysunki statyczne
muszą być identyczne przy obu optymalizacjach. Dla animacji weryfikuje
osiem wskaźników 16-bitowych, ruch wszystkich sprite’ów i cztery kolory tła
z przerwań. Zachowuje zrzuty oraz logi Xemu w katalogu wyjściowym.
