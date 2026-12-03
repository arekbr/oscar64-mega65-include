# Pięć przykładów sprite’ów w trybie MEGA65

Przykłady uruchamiają się przez natywny BASIC 65. W `joycontrol` joystick portu 2 porusza obiema warstwami misia. W Xemu możesz włączyć strzałki jako joystick opcjami `-curskeyjoy -joyport 2`. Pozostałe programy samodzielnie animują sprite’y. Demo przejmuje stan maszyny do resetu. Wybierz standard PAL przez `-videostd 0 -lockvideostd`, żeby użyć geometrii przewidzianej dla tych układów rastra.

`m65_sprite_mux_build` przygotowuje plan zapisów rejestrów VIC-IV i relokowanej tablicy dwubajtowych wskaźników dla wspólnego harmonogramu rastra. Sortuje po Y i przydziela osiem fizycznych pozycji na podstawie końca poprzedniego sprite’a. Gdy w danym przedziale jednocześnie potrzeba więcej niż ośmiu pozycji, plan pomija nadmiarowe sprite’y. Tryby z rozszerzaniem i wielokolorowością ustala wywołujący. Dwa bufory planu umożliwiają podmianę na granicy klatek.

`creditroll` składa glify z `scifiglyph.bin` w niezmienny pierścień obrazów. Dwie linie tekstu dla sześciu rozszerzonych sprite’ów odpowiadają jednemu wierszowi multipleksera. Dwa sąsiednie literały oryginału rozdzielono przecinkiem, dzięki czemu mieszczą się w osobnych wierszach po 18 znaków. Ruch cyfr oraz kul bierze wzory i dane graficzne z tych samych źródeł Oscar64 `156307c`. [Przykłady upstream](https://github.com/drmortalwombat/oscar64/tree/156307c3e6433839858feae59dea9dac400720bf/samples/sprites)

## Budowa i odtworzenie

```sh
export OSCAR64_SOURCE=/ścieżka/do/oscar64-upstream
export OSCAR64=/ścieżka/do/oscar64
export XEMU=/ścieżka/do/xmega65
export MEGA65_ROM=/ścieżka/do/MEGA65.ROM
ARTIFACTS=/katalog/wyników tests/samples/native_sprites/run.sh
```

Runner wykorzystuje `patch`, Python 3 z Pillow, Xvfb, xdotool i ImageMagick. Domyślnie uruchamia wszystkie pięć programów z optymalizacją `-O2`. Podaj np. `-O 0 sprmux64`, aby wybrać pojedynczą próbę. Każdy punkt zatrzymania zostawia działający harmonogram rastra. Pełne klatki z X11 są porównywane piksel w piksel z niezależnym odtworzeniem geometrii, kolorów i danych oryginału. Artefakty trafiają pod `ARTIFACTS/native-sprites`. Pomiar dotyczy Xemu i ROM-u BASIC 65 920413.

Przykładowa budowa programu bez punktów zatrzymania

```sh
patch --batch --fuzz=0 -o /tmp/sprmux64.c \
  "$OSCAR64_SOURCE/samples/sprites/sprmux64.c" samples/mega65/sprites/sprmux64.patch
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" \
  "-i=$PWD/samples/mega65/sprites" "-i=$OSCAR64_SOURCE/samples/resources" \
  -o=/tmp/sprmux64.prg /tmp/sprmux64.c
```
