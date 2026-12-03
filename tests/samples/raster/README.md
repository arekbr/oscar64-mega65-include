# Natywne przykłady rastra

```sh
export OSCAR64=/ścieżka/do/oscar64
export OSCAR64_SOURCE=/ścieżka/do/kopii-oscar64
export XEMU=/ścieżka/do/xmega65.native
export MEGA65_ROM=/ścieżka/do/MEGA65.ROM
tests/samples/raster/run.sh
tests/samples/raster/run.sh movingbars openborder
```

Próby uruchamiają PRG w BASIC 65 V920413 oraz sprawdzają aktywne I/O
VIC-IV. Wymagają prywatnego Xvfb, `xdotool`, `xwininfo`,
`import` z ImageMagick i Pythona z Pillow. Uruchomienie z nazwami przykładów
wybiera taką podgrupę. Ustawienie `ARTIFACTS` zapisuje katalog `raster`
z PRG, listingami, logami i odczytami pikseli lub kadrami.

Natywne `colorbars` i `movingbars` korzystają z list zapisów MMIO. Ruchome
pasy zmieniają listę po ostatnim zdarzeniu aktualnej listy. `openborder`
ustawia dolną granicę VIC-IV i używa 16-bitowej tabeli wskaźników dla par
sprite’ów. Kontrola z domyślną granicą porównuje widoczność sprite’ów
w obszarze poniżej zwykłego ekranu.

Runner sprawdza skutki zapisów w żywym emulatorze. Dla ruchomych efektów
pobiera ukończone kadry z okna Xemu. Zrzut
robiony przez `-screenshot` przy zamykaniu Xemu wypełnia ramkę bez
wykonywania kodu CPU, co zmienia wynik efektów zależnych od rastra.
`colorbars` odczytuje RGB przez rejestry debug VIC-IV.
