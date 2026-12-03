# SD Gallery

Dwie własne ilustracje 320×176 w trybie Full Color VIC-IV. **1** wybiera
Dusk Orbit, **2** otwiera Deep Reef. Grafika jest czytana z karty SD przez
Hyppo/HDOS. Program wyświetla poprzednią ilustrację w trakcie odczytu
i wymienia ją po pomyślnej weryfikacji wszystkich części nowej grafiki.

## Start

Z katalogu repozytorium zbuduj PRG i wygeneruj pliki na kartę SD:

```sh
python3 showcase/build.py /katalog/wyników sd_gallery --disk
python3 showcase/tutorials/storage/make_assets.py /katalog/sd
```

Dla fizycznego MEGA65 skopiuj pliki `AURA0.FCM`–`AURA2.FCM` oraz
`REEF0.FCM`–`REEF2.FCM` do głównego katalogu karty FAT32. Uruchom
`RUN"SD GALLERY"` z D81 zamontowanego jako numer 8.

W Xemu użyj tych plików jako zawartości wirtualnej karty:

```sh
"$XEMU" -rom "$MEGA65_ROM" -virtsd -sdimg /katalog/sd \
  -prgmode 65 -prg /katalog/wyników/sd_gallery.prg
```

## Ścieżka danych

1. Hyppo odczytuje trzy pliki 8.3 z FAT32. Każdy zawiera nagłówek
   `SDF1`, numer ilustracji, numer części, 16-bitową sumę bajtów oraz
   zaprojektowaną już pod VIC-IV macierz kafelków FCM. Długość części to
   odpowiednio 17 920, 17 920 i 20 480 bajtów grafiki.
2. Bufor pod `$6000` mieści jedną część. Po odczycie program sprawdza
   długość, nagłówek i sumę, a DMAgic przenosi część do ukrytego bufora
   obrazu w Chip RAM. Pełny obraz zajmuje 56 320 bajtów.
3. Dwa bufory obrazu pod `$40000` i `$50000` mają osobne mapy znaków pod
   `$4000` i `$4800`. Zmiana mapy VIC-IV następuje w pionowym wygaszaniu.
   Brak pliku lub błędna część zostawia poprzedni obraz oraz wyświetla
   komunikat w stopce. Mapa, bufory, Hyppo i DMAgic są wyłącznie w gestii programu.

## Weryfikacja

```sh
XEMU=/ścieżka/xmega65 MEGA65_ROM=/ścieżka/MEGA65.ROM \
  python3 showcase/tutorials/storage/verify.py /katalog/wyników/sd_gallery.prg /katalog/audytu
```

Test sprawdza rzeczywisty odczyt FAT32, dwa pełne obrazy w pamięci, zmianę
mapy ekranowej oraz dwa przypadki błędów. Zmienia ostatni bajt trzeciej
części drugiej ilustracji lub usuwa jeden z jej plików. W obu przypadkach
weryfikuje zachowanie pierwszego obrazu. Test używa Xemu `40dfef0`,
BASIC 65 ROM 920413 i poleceń HDOS bez wirtualizacji pułapek.

[Format FCM w przewodniku MEGA65](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L446) ·
[Odczyt pliku przez Hyppo](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-hypervisor-calls.tex#L1297)
