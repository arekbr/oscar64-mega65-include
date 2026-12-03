# Pamięć, fonty i overlaye w BASIC 65

`largemem` sprawdza pełne bloki przydzielane na rozszerzonej stercie.
`allmem` mapuje po 8 KiB banki 4 i 5 do okna CPU `$6000–$7FFF`, weryfikuje
każdy bajt i przywraca mapę SYS. Uruchom je w zwykłym SYS banku 0 z
nieużywanymi buforami grafiki BASIC w bankach 4 i 5.

Przykłady `charset*` pokazują font z oryginalnego zasobu Oscar64.
Kompilator dostaje jego katalog przez `-i=$OSCAR64_SOURCE/samples/resources`.
Return przywraca ekran BASIC. `charsetload` wczytuje `CHARSET` skompresowany
przez Oscar64 `-fz` z zamontowanego D81. `tsr` instaluje procedurę pod
`$9000`, wywoływaną po powrocie do BASIC poleceniem `SYS 36864`.

Overlaye są sześcioma osobno linkowanymi plikami w jednym D81. Wybierz
`overlay.c` dla kopii zwykłych bajtów kodu, `overlaylzo.c` dla formatu LZO.

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" \
  -o=overlay.prg -d81=overlay.d81 samples/mega65/memmap/overlay.c
```

W Xemu zamontuj D81 jako urządzenie 8. `RUN"*"` korzysta z sześciu plików
`OVL1` do `OVL6` umieszczonych przez kompilator na tym samym dysku.

```sh
export OSCAR64=/path/to/oscar64 XEMU=/path/to/xmega65
export OSCAR64_SOURCE=/path/to/oscar64-source MEGA65_ROM=/path/to/MEGA65.ROM
ARTIFACTS=/path/to/logs tests/samples/storage/memmap.py
```

Pomiar korzysta z ROM-u 920413, `c1541` i Pillow. Zachowuje obraz znaków,
odczyty RAM, PRG, D81 i log uruchomienia.
