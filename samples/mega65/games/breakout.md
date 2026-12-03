# Breakout na MEGA65

Port stosuje `breakout.patch` do przykładu Oscar64 z rewizji `156307c`.
Używa oryginalnego kodu programu, fontu i obrazów sprite’ów z tego źródła.
Start jest z BASIC 65. W Xemu z ROM-em 920413 wybierz joystick 2.
W konfiguracji próby strzałki przesuwają paletkę, a prawy Ctrl wypuszcza piłkę.

```sh
export OSCAR64=/ścieżka/do/oscar64
export OSCAR64_SOURCE=/ścieżka/do/upstream
export XEMU=/ścieżka/do/xmega65
export MEGA65_ROM=/ścieżka/do/MEGA65.ROM
export ARTIFACTS=/katalog/wyników
samples/mega65/games/build_games.py breakout /katalog/budowy
tests/samples/breakout/run.sh
```

Wyniki zawierają `breakout.prg` w katalogach `breakout/O0` i `breakout/O2`, logi oraz
zrzuty stanu początkowego, ruchu paletki, gry i wyniku. Na obrazie D81
można zapisać wybrany PRG jako `BREAKOUT` i użyć `RUN"BREAKOUT"`.

Tryb H320 VIC-IV wyświetla 40×25 znaków z ekranu pod `$9000`. CPU działa
z ustawieniem VFAST. Gra nadal aktualizuje pozycje raz na klatkę.
DMA kopiuje font pod `$10000` i obrazy sprite’ów pod `$10800`.
Osiem 16-bitowych wskaźników w tablicy pod `$9400` adresuje te obrazy.
Dźwięk jest generowany na SID 4, a wejście odczytuje CIA1 w osobowości
I/O MEGA65. Gra przejmuje maszynę do resetu.

Próba wymaga startu PRG z `$2001` i aktywnego VIC-IV na działającej
grze. Sprawdza kopie zasobów bajt w bajt, rejestry wskaźników, kolory
planszy, ruch paletki w pikselach, wypuszczenie piłki i zmianę wyniku.
