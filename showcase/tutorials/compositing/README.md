# Glass Signal

Dwie soczewki pokazują, jak VIC-IV wykorzystuje ten sam kształt do
renderowania ostrych i wygładzonych krawędzi. Lewy obraz używa progu 128
i dwóch poziomów pokrycia. Prawy obraz zachowuje osiem bitów pokrycia
każdego piksela. Pod nimi znajduje się osiem próbek o kryciu od 0 do 255.

**Spacja** przełącza kolorystykę od chłodnego błękitu do ciepłej czerwieni.
Kafelki i atrybuty ekranu pozostają na swoich miejscach. Zmienia się
pięć wpisów w palecie VIC-IV. Demo przejmuje ekran do resetu.

## Jak działa

- Program zapisuje po 144 kafle 8×8 do dwóch zestawów glifów FCM
  w Chip RAM. Maskę soczewki definiują koncentryczne pierścienie,
  poświata i ukośne znaczniki.
- W pierwszym bajcie Color RAM prawej soczewki ustawiony jest bit 5,
  a w drugim bajcie znajduje się indeks koloru atramentu. W trybie
  CHR16 z FCM i włączonym ALPHEN w `$D054` VIC-IV interpretuje bajt
  każdego piksela jako współczynnik mieszania z kolorem tła.
- Jedna próbka o kryciu 128 ma w przybliżeniu połowę intensywności
  tła i połowę intensywności atramentu. W trakcie zmiany palety można
  zobaczyć, jak ten sam kształt miesza się z nowym tłem.
- Kolor tła pochodzi z rejestru tła i wybranego banku palety.
  Przykład mierzy mieszanie z tym tłem. [Dokumentacja VIC-IV](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L685)

## Budowa i próba

Z katalogu repozytorium, z ustawionymi `OSCAR64`, `XEMU` oraz
`MEGA65_ROM`:

```sh
python3 showcase/build.py /tmp/glass-build glass_signal
xvfb-run -a -s '-screen 0 1280x900x24 -noreset' \
    python3 showcase/tutorials/compositing/verify.py \
    /tmp/glass-build/glass_signal.prg /tmp/glass-test
```

Weryfikator korzysta z UART i dwóch klatek Xemu. Sprawdza atrybuty Color
RAM, osiem próbek krycia i każdy z 18 432 pikseli obu soczewek w każdym
motywie. Wartości RGB porównuje z obliczeniem mieszania z tolerancją
jednej jednostki na kanał. W Xemu `40dfef0` przy `-O0` i `-O2` prawa
soczewka dała 129 kolorów w chłodnym motywie i 123 w ciepłym. Lewa
użyła dwóch kolorów w obu motywach.
