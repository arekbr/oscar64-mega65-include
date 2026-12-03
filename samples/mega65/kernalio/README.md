# KERNAL i D81 w BASIC 65

Przykłady korzystają z natywnego KERNAL BASIC 65 i urządzenia 8. Odczyt i zapis
PRG zachowują strumień bajtów w formacie przykładów Oscar64. Katalog czyta
strumień BASIC z adresu wtórnego 0. Dane plików używają adresu wtórnego 2.

Z katalogu repozytorium zbuduj wybrany przykład, np.

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=charwrite.prg \
  samples/mega65/kernalio/charwrite.c
c1541 -format "storage,65" d81 storage.d81 -write charwrite.prg first
```

Zamontuj D81 jako urządzenie 8 i wpisz `RUN"*"` w BASIC 65. `charwrite` tworzy
`CHARS` dla `charread`, `filewrite` tworzy `HIGHSCORE` dla `fileread`,
a `hireswrite` tworzy `TESTIMAGE` dla `hiresread`. Podgląd obrazu kończy Return.
`hiresfload` przyjmuje plik `BLUMBA2` z trzema kolejnymi strumieniami LZO Oscar64.
Automat tworzy taki D81 z `samples/resources/blumba2.bin` z przypiętego upstreamu.

```sh
export OSCAR64=/path/to/oscar64 XEMU=/path/to/xmega65
export OSCAR64_SOURCE=/path/to/oscar64-source MEGA65_ROM=/path/to/MEGA65.ROM
ARTIFACTS=/path/to/logs tests/samples/storage/kernalio.py
```

Automat buduje D81, przechowuje zrzuty RAM i ekranu, porównuje wynik zapisu
wydobyty z obrazu narzędziem `c1541` oraz sprawdza piksele PNG przez Pillow.
Oryginalny szybki odczyt FlossIEC dla 1541 został zastąpiony natywnym
odczytem trzech spakowanych bloków z D81.
