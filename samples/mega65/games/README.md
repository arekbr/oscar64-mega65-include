# Gry Oscar64 w natywnym trybie MEGA65

Budowa nakłada zmiany platformowe na przypięte źródła Oscar64, po czym
kompiluje oryginalną logikę gier i osadza zasoby z tego samego checkoutu.
Przykłady przejmują sprzęt i działają do resetu, tak jak oryginały.

```sh
export OSCAR64=/path/to/oscar64
export OSCAR64_SOURCE=/path/to/oscar64-source
samples/mega65/games/build_games.py lander /path/to/output
```

Wybierz `breakout`, `connectfour`, `hscrollshmup`, `lander`, `maze3d`,
`missile` lub `snake`. Załaduj PRG i wpisz `RUN` w BASIC 65. W Xemu
podaj `-prgmode 65`. [Osobna próba Breakout](breakout.md).
Gry korzystają z joysticka w porcie 2. Connect Four przyjmuje również
klawisze 1–7 do wyboru kolumny.

Adapter używa natywnego ekranu VIC-IV, jawnych adresów fontów i tablicy
wskaźników sprite’ów PTR16. Maze3D, HScrollShmup i Missile stosują
harmonogram natywnych przerwań rastra. Connect Four korzysta dalej z
oryginalnego renderera CharWin, który operuje na 40-kolumnowej tablicy
znaków oraz oknie Color RAM pod `$D800`. HScrollShmup zachowuje sekwencje
dźwięku Oscar64 odtwarzane przez pierwszy SID.

```sh
export XEMU=/path/to/xmega65 MEGA65_ROM=/path/to/MEGA65.ROM
ARTIFACTS=/path/to/logs tests/samples/native_games/run.py
```

Automat sprawdza start w BASIC 65, aktywne rejestry VIC-IV, reakcję na
rzeczywiste zdarzenia klawiatury Xemu, stan gry, oryginalne grafiki w
pamięci i piksele klatki po ruchu. Przyjmuje również nazwę jednej gry.
