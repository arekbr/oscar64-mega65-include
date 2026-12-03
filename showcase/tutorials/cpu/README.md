# Dekodowanie indeksu próbek w Attic RAM na 45GS02

Przykład odtwarza cztery pozycje próbek zapisane jako 32-bitowe różnice.
`LDQ` pobiera jeden rekord z fizycznego Attic RAM, `ADCQ` dodaje go do
poprzedniej pozycji, a `STQ` zapisuje cztery bajty w drugim banku. Pierwszy
rekord zaczyna się pod `$081FFFFE`, więc jego odczyt przechodzi przez
granicę megabajta `$08200000`. Wyniki zaczynają się pod `$08210082`.
Odtworzone pozycje i stan dwóch bajtów strażniczych pojawiają się w BASIC 65.

Pozycja początkowa `$FFFFFFF0` i pierwszy przyrost `$15` dają `$00000005`.
Dalsze pozycje to `$0000FFFF`, `$01010001` i `$00010006`. Taki zestaw
ujawnia zarówno błędną kolejność bajtów, jak i brak przeniesienia.
Program zapisuje wymienione zakresy Attic RAM i korzysta z kontrolera
DMA podczas przygotowania danych i odczytu kontrolnego.

## Kodowanie i ABI

| Operacja 45GS02 | Bajty użyte w przykładzie |
| --- | --- |
| `LDQ [źródło],Z` | `42 42 EA B2 bp`. `bp` wybiera czterobajtowy adres na stronie bazowej. `Z=0` przed odczytem. |
| `ADCQ pozycja` | `42 42 6D lo hi`. Dodaje poprzednią pozycję z RAM do Q. |
| `STQ [cel]` | `42 42 EA 92 bp`. Zapisuje Q pod adresem fizycznym bez indeksowania przez Z. |
| `STQ pozycja` | `42 42 8D lo hi`. Zachowuje nową pozycję na kolejny rekord. |

Q składa się z A, X, Y i Z, od najmłodszego do najstarszego bajtu.
Otoczka zachowuje wszystkie cztery rejestry i flagi. Kod zakłada natywne
wejście SYS z BASIC 65 i stronę bazową równą zero. Docelowy assembler
Oscar64 emituje instrukcje klasy 6502, dlatego rozszerzenia zapisano przez
`byt`, a operandami nadal zajmuje się linker. Test wykonano w Xemu
`40dfef0` z BASIC 65 V920413. [Instrukcje 45GS02](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-instructionset.tex)
· [Dekodowanie instrukcji w Xemu](https://github.com/lgblgblgb/xemu/blob/40dfef0d1d5f56be2469492715c12bdb32c75b67/xemu/cpu65.c#L2049)

## Budowa i próba

Potrzebne są Attic RAM lub Xemu oraz `OSCAR64`, `XEMU` i `MEGA65_ROM`
wskazujące na narzędzia i ROM.

```sh
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=far_cpu.prg \
    showcase/tutorials/cpu/far_cpu.c
python3 showcase/tutorials/cpu/verify.py far_cpu.prg /katalog/audytu/cpu
```

Weryfikator porównuje słowa i oba strażniki w fizycznej pamięci Attic
z wartościami obliczonymi w Pythonie, sprawdza ekran BASIC i wymaga
powrotu do `READY.`. Do próby ujemnej użyj `-dFAR_CPU_SKIP_ADD` podczas
kompilacji i przełącznika `--skip-add` w weryfikatorze. Wtedy zapis
zawiera kopię różnic, strażniki są nietknięte, a program wypisuje
`FAR CPU CHECK FAIL`.
