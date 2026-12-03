# Natywne przykłady rastra

`colorbars.c` zachowuje piętnaście kolorów z przykładu Oscar64. Każdy odcinek
ma osobne zdarzenie logicznego rastra i dwa zapisy do VIC-IV. Listę zdarzeń
wykonuje `m65_raster_schedule_start` z `include/mega65/raster_schedule.h`.

```sh
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=colorbars.prg samples/mega65/rasterirq/colorbars.c
tests/samples/raster/run.sh colorbars
```

Przykład przejmuje konfigurację komputera do resetu. Po `RUN` z BASIC 65
procedura startowa wyłącza IRQ i zeruje mapowanie instrukcją `MAP`, następnie
włącza widoczne I/O VIC-IV i RAM pod wektorem, wycisza źródła CIA oraz zakłada
własny harmonogram. Test wykonuje normalny `RUN` i odczytuje kolory rdzenia
obrazu po kilku pełnych klatkach. Próbki pochodzą z fizycznych linii
`168 + 16 * i`.

Harmonogram wymaga listy zdarzeń w kolejności rosnącej według logicznych
linii. Zapisy mają wykonać się przed kolejnym compare. Nie należy zmieniać
aktywnej listy zdarzeń w trakcie pracy. Wywołujący opiekuje się mapą pamięci
oraz innymi źródłami przerwań. Wyłączenie harmonogramu odtwarza surowy wektor
i tryb compare. Stan KERNAL-u oraz mapa pamięci należą do programu.

`movingbars.c` używa dwóch list zdarzeń. Główny kod przygotowuje kolejną
pozycję obu pasów, a `m65_raster_schedule_queue` przekazuje gotową listę do
przerwania. Przełączenie następuje po ostatnim zdarzeniu poprzedniej listy.
W przykładzie końcowe zdarzenie ma linię 250, więc początek kolejnej listy
wypada w następnej klatce.

`openborder.c` osadza obraz sprite’a z przypiętego katalogu upstream
`samples/resources`. Do polecenia budowy należy dodać
`-i=$OSCAR64_SOURCE/samples/resources`. Przykład ustawia początek dolnej
ramki na fizyczną linię 560 i przesuwa cztery pary sprite’ów. Tryb
`-dP8_BORDER_CLOSED` zachowuje domyślną dolną granicę.
