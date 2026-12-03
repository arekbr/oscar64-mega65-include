# Flight Marker na MEGA65

Zamontuj `flight.d81` jako dysk urządzenia 8 i wpisz w BASIC 65 `RUN"FLIGHT"`. Klawisze **1**, **2** i **3** ustawiają marker w trzech położeniach i odtwarzają kolejno wyższe tony. **4** kończy program i zwraca sterowanie do `READY.`. Polecenie `RUN` uruchamia program ponownie.

## Budowa dysku

```sh
OSCAR64=/ścieżka/do/oscar64 C1541=/ścieżka/do/c1541 samples/mega65/P7/build.sh /katalog/wyników
```

Wymagany jest Oscar64 z celem `-tm=mega65`, Python 3 oraz narzędzie `c1541` z VICE. Skrypt tworzy `flight.d81`, `flight.prg`, `asset.seq` i listing. Nazwy przy zapisie przez `c1541` są podane małymi literami, żeby na dysku otrzymać kody PETSCII pasujące do otwarcia `ASSET,S,R` przez BASIC 65.

## Kod i zasób

`sprite.py` generuje plik SEQ z 68 bajtami. Nagłówek ma bajty `4D 36 35 01`, po których są 63 bajty monochromatycznego sprite’a 24×21 i jeden bajt wypełnienia. Do odczytu program używa wolnego LFN 5 i urządzenia 8. Błąd odczytu, długości lub nagłówka kończy działanie z komunikatem `P7 ASSET ERROR`.

DMAgic kopiuje obraz pod adres wyrównany do 64 bajtów. VIC-IV dostaje osobną tablicę z dwubajtowymi wskaźnikami i położenie sprite’a 0. Podczas gry przerwania są wyłączone, aby KERNAL nie pobierał zdarzeń ze sprzętowej kolejki klawiatury. Przed wyjściem program przywraca użyte rejestry VIC-IV, HOTREG oraz stan maski IRQ. Do tonu rezerwuje SID 4 i wycisza go przed wyjściem. Uruchamiaj program w standardowym trybie tekstowym BASIC 65 z wolnym SID 4.

## Odtworzenie pomiaru

```sh
OSCAR64=/ścieżka/do/oscar64 XEMU=/ścieżka/do/xmega65 C1541=/ścieżka/do/c1541 \
MEGA65_ROM=/ścieżka/do/MEGA65.ROM ARTIFACTS=/katalog/wyników tests/p7/run.sh
```

Test wymaga Pillow i ROM-u BASIC 65 920413. Uruchamia gotowe obrazy D81, skompilowane przy `-O0` i `-O2`, przez `RUN"*"` w BASIC 65. W dwóch przebiegach każdego obrazu wprowadza klawisze 1–4, sprawdza położenia i bajty obrazu w fizycznej pamięci, mierzy trzy częstotliwości w PCM z SID 4 oraz odczytuje wynik `PRINT 12+34` po powrocie do BASIC. Przy `-O2` dodatkowo porównuje kształt przed i po przesunięciu na zrzutach PAL oraz odrzuca dysk z celowo zmienionym bajtem wersji zasobu. Wyniki trafiają do `ARTIFACTS/p7`. Testy wykonano w Xemu. Próba na FPGA pozostaje do wykonania.
