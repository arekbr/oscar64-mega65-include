# Natywne przykłady przewijania VIC-IV

Patche odnoszą się do źródeł Oscar64 z rewizji `156307c`. Programy używają
trybu 40×25 VIC-IV z własnym ekranem w RAM banku 0 pod `$5000`. Fizyczne Color RAM
zaczyna się pod `$FF80000`, a program odczytuje i zapisuje jego pierwszy 1 KiB
przez okno CPU `$D800–$DBFF`. `m65_take_machine()` przygotowuje tę mapę, a
`video_text_set()` ustawia szerokość, krok i wskaźnik ekranu. Programy przejmują
maszynę do resetu.

`m65_scroll_window()` ustawia stałe granice przez rejestry VIC-IV `$D048–$D04B`
i `$D05C/$D05D`. `m65_scroll_x()` i `m65_scroll_y()` zmieniają osobno fizyczne
położenie początku znaków, zostawiając granice na miejscu. W trybie H320/V200
dwa fizyczne piksele lub linie odpowiadają jednemu krokowi z oryginalnego
efektu. Kod synchronizuje zmiany z odczytem rastra albo przerwaniem VIC-IV.
Przykłady wyłączają HOTREG, więc własna geometria nie zależy od przeliczania
rejestrów VIC-II.

- `bigfont` kopiuje 2 KiB ROM-u znaków `$2D000` przez DMAgic i rozwija oryginalny
  tekst do szesnastu kolorowych wierszy.
- `cgrid8way` przesuwa oryginalne kafle i odpowiadające im kolory w czterech
  kierunkach. Kierunki odczytuje przez `controls_joystick2()`.
- `colorram` zachowuje podział aktualizacji górnej i dolnej części rastra.
- `grid2d` zachowuje ekspansję kafli i równania ruchu. Początek okna poniżej
  górnego obszaru pięciu rzędów wyznacza natywna granica na linii fizycznej 178.
- `tunnel` zachowuje losowanie siły, przyspieszenie i generowanie ścian.
- Patche `autocrawler.native.patch` i `textcrawler.native.patch` w katalogu
  `../rasterirq` używają tego samego układu. Dwa zdarzenia rastra ograniczają
  zmianę początku znaków do ostatniego wiersza. `autocrawler` kopiuje tekst w IRQ
  przy bezczynnym kodzie głównym. `textcrawler` kopiuje tekst w kodzie głównym.
  Oba przykłady przewijają ten sam tekst upstream z zawinięciem na końcu.

## Budowa i próba

```sh
patch --ignore-whitespace -o tunnel.c "$OSCAR64_SOURCE/samples/scrolling/tunnel.c" samples/mega65/scrolling/tunnel.patch
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" "-i=$PWD/samples/mega65/scrolling" -o=tunnel.prg tunnel.c
tests/samples/native_scroll/run.sh
```

Runner przyjmuje `OSCAR64_SOURCE`, `OSCAR64`, `XEMU` i `MEGA65_ROM`. Każdy PRG
startuje przez BASIC 65 V920413. Xemu `40dfef0` pracuje w PAL. Próby sprawdzają
stan aktualnej osobowości I/O, niezależne wskaźniki i geometrię VIC-IV, obraz
w pełnych klatkach oraz RAM lub wejście stosownie do efektu. Przy `ARTIFACTS`
PRG, listingi, logi i kadry są zachowywane w podkatalogu `native_scroll`.
Do pobierania klatek potrzeba Xvfb, `xdotool`, `xwininfo`, ImageMagick i Pillow.
