# Kartridże przykładów MEGA65

Sześć przykładów `memmap/easyflash*.c`, `easyflashcall.cpp` i
`magicdesk.c` ma odpowiedniki uruchamiane przez natywny wsad CRT.
Xemu `40dfef0` rozpoznaje nagłówek `MEGA65 CARTRIDGE` i płaskie
pakiety CHIP. BASIC 65 V920413 rozpoznaje sygnaturę `M65`, kopiuje
część startową do RAM i uruchamia ją. [Protokół startu MEGA65](https://mega65.atlassian.net/wiki/spaces/MEGA65/pages/36962324/MEGA65%2BStyle%2BCartridge%2BWork%2Bin%2BProgress) · [Implementacja Xemu](https://github.com/lgblgblgb/xemu/blob/40dfef0d1d5f56be2469492715c12bdb32c75b67/targets/mega65/cart.c)

```sh
python3 samples/mega65/cartridge/port.py "$OSCAR64_SOURCE" easyflash /katalog/wyników --compiler "$OSCAR64"
"$XEMU" -rom "$MEGA65_ROM" -cart /katalog/wyników/easyflash.crt
```

Skrypt generuje z przypiętych źródeł program i nakładki Oscar64.
Banki są osobnymi slotami 4 KiB w przestrzeni kartridża. Kod stały
wybiera slot poprzez DMA i wykonuje wgrany kod pod ustalonym adresem.
Programy pokazują bezpośrednie i pośrednie wywołania, przeniesienie kodu
z tablicą wejść, wspólną procedurę dostępną pod tym samym adresem oraz
wywołanie C++ z argumentami i powrotem do poprzedniego banku. Wariant
`easyflashlow` wykonuje pobrany kod w bezpiecznym niskim RAM i ładuje
systemowy font z cienia ROM. W wariancie `magicdesk` program stały
pozostaje dostępny po wykonaniu funkcji skopiowanej z drugiego banku.

W Xemu wiersze mają profil natywny. Biblioteka korzysta z płaskiej
przestrzeni kartridża dla slotów i jawnego kopiowania do okna kodu.
Próby uruchamiają obrazy od włączenia emulatora i sprawdzają tekst oraz
zawartość RAM, w tym przywrócony bank po zagnieżdżonym wywołaniu.
Podmiana czwartego slotu na trzeci jest kontrolą ujemną.

```sh
tests/samples/cartridge/run.sh
```
