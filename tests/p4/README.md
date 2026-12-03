# P4 — raster i Timer A

```sh
OSCAR64=/ścieżka/do/oscar64 XEMU=/ścieżka/do/xmega65.native ARTIFACTS=/katalog/wyników tests/p4/run.sh
```

Próba kompiluje `samples/mega65/p4_raster_cia.c` z `-tm=mega65 -tf=prg`.
`ARTIFACTS` zachowuje PRG, listę instrukcji, mapę, log Xemu i odczyt RAM dla każdej próby. Bez tej zmiennej wyniki trafiają do katalogu tymczasowego. Oscar64 przypięto do `156307c`, a Xemu do `40dfef0`.

## Użycie funkcji

- `m65_raster_line()` i `m65_raster_physical_line()` odczytują logiczny raster VIC-II i fizyczny raster VIC-IV. Próbkują starszy rejestr przed młodszym i po nim. Fizyczny odczyt wymaga osobowości I/O MEGA65.
- `m65_raster_wait_frame()` obserwuje zawinięcie logicznego rastra. Wymaga standardowej numeracji linii PAL lub NTSC i widocznego VIC. Wystarcza do synchronizacji animacji przy czynnym KERNAL-u.
- `m65_raster_irq_arm(line)` wybiera logiczne porównanie, zapisując `$D011/$D012`, potwierdza stary raster IRQ i włącza jego maskę. Wywołujący przejmuje źródło raster IRQ. Zmiany compare wykonuje przy zamaskowanych IRQ CPU lub w swojej procedurze przerwania. `m65_raster_irq_ack()` kasuje bit 0 w `$D019`, zapisując do niego jedynkę. `m65_raster_irq_disarm()` maskuje i potwierdza źródło. Maska pozostałych zdarzeń VIC zostaje zachowana. Przy własnym układzie VIC-IV wyłącz HOTREG przed zapisem `$D011`. Porównanie i wybór źródła pozostają ustawione, więc użytkownik poprzedniego compare musi sam znać i odtworzyć jego wartość. `$D011/$D012` odczytują bieżący raster.
- `m65_irq_vector_read()` i `m65_irq_vector_write(address)` obsługują wektor sprzętowy `$FFFE/$FFFF`. Wymagają RAM w tym oknie oraz `SEI` podczas dostępu. Zapisany adres musi prowadzić do procedury kończącej `RTI`. Samodzielna próba ustawia `$00/$01` i bity ROM w `$D030`, przejmuje źródła IRQ oraz wyłącza NMI z CIA2.
- `m65_cia_timer_a_start(cia, latch, one_shot)`, `m65_cia_timer_a_read(cia)` i `m65_cia_timer_a_stop(cia)` obsługują Timer A w CIA1 lub CIA2 z oknem CIA dostępnym pod `$DC00/$DD00`. Tryb jest zasilany zegarem Φ2. Ustawianiem maski zajmuje się wywołujący. Odczyt ICR potwierdza wszystkie zgłoszone źródła w danej CIA. Przykład mierzy IRQ CIA1. CIA2 jest źródłem NMI. Stop zatrzymuje licznik, a jego maskę i zaległe zdarzenia program usuwa osobno. Poprzedni zatrzask i nieczytelne maski ICR wymagają kopii utrzymywanej przez wywołującego.
- Funkcje mają zwykły ABI Oscar64 i wykonują operacje na zmapowanych rejestrach. Wywołujący zapewnia wymaganą mapę, zakres linii i własność źródeł. Funkcje zapisu nie zwracają kodu błędu. Surowe IRQ w przykładzie obsługuje `__hwinterrupt` z `CLD` przed kodem C. Uruchomienie tej próby przez monitor izoluje ją od IRQ KERNAL-u.

## Odbiór

W każdej normie dwa warianty optymalizacji pokazują po osiem IRQ dla logicznych linii 40 i 150 w ośmiu klatkach. Odczyt pikseli po stronie Xemu sprawdza czerwoną i zieloną strefę na fizycznych liniach 192 i 400. Osobny zapis z IRQ CIA1 potwierdza przebieg Timer A, a wariant one-shot ma dokładnie jedno dodatkowe przerwanie. Ostatnie fizyczne linie Xemu to 623 w PAL i 525 w NTSC.

Próba uruchamia przerwania z ustawionymi rejestrami A/X/Y, znacznikami C i D oraz wzorcem w parze ZP `ACCU`. Obsługa CIA odczytuje raster funkcją C używającą tej pary. Po `RTI` program porównuje rejestry i wzorzec oraz odczytuje status. Na końcu odtwarza i porównuje oba bajty wektora sprzętowego, przywraca maskę VIC i ustawienie `$D07A`, a następnie zatrzymuje się z zamaskowanymi IRQ. Próba uruchamia się ze stubem Xemu. KERNAL i powrót do BASIC są badane osobno w P6.

W każdym standardzie trzy warianty ujemne pozostawiają aktywny Timer A. Zamaskowany VIC oraz compare ustawiony na nieosiągalną logiczną linię 511 dają po zero IRQ rastra i dwie próbki koloru początkowego. Pominięcie potwierdzenia pozostawia flagę w `$D019`, daje tylko pierwszy zapis koloru i wyłącza źródło w procedurze diagnostycznej, aby próba mogła się zakończyć.

Odczyt RAM od `$1600` zawiera osiem bajtów w kolejności sprawdzeń.

| Pozycja | Wartość |
| --- | --- |
| 0 | Znacznik ukończenia `$5A` |
| 1 | Maska stanu. `$01` wektor zainstalowany, `$02` one-shot, `$04` próbka timera, `$08` zaległe potwierdzenie, `$10` NTSC, `$20` stan po RTI, `$40` wektor przywrócony |
| 2–3 | Liczba wywołań pierwszej i drugiej strefy |
| 4 | Liczba IRQ CIA1 przez osiem klatek |
| 5 | Kolory z odczytu pikseli, pierwsza strefa w młodszych czterech bitach |
| 6–7 | Najwyższa odczytana fizyczna linia rastra, najpierw młodszy bajt |

Xemu `40dfef0` zgłasza IRQ z porównania logicznego. Tryb porównania fizycznego oraz przebiegi czasowe w cyklach na rzeczywistym MEGA65 pozostają poza tym pomiarem.
