# VIC-IV w Oscar64

`<mega65/video.h>` używa adresów fizycznych Chip RAM z zakresu `$000000–$05FFFF`. Dostęp CPU do buforów zależy od aktualnego mapowania. `color_offset` jest przesunięciem względem fizycznego `$FF80000`. `$D064/$D065` zmieniają źródło atrybutów dla VIC-IV. Przykład wypełnia dwa obszary przez okno CPU `$D800–$DFFF` z chwilowo ustawionym `$D030.0`. W tym czasie górna połowa okna przykrywa CIA. [Mapa pamięci](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/memory.tex) · [VIC-IV w przewodniku](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex)

| Układ przykładu | Wartość |
|---|---|
| Kod, dane i stos C | `$2080–$3FFF` |
| 40 kolumn, CHR8 | Ekran `$4000`, Color RAM `+$0018`, krok 44 bajty |
| 80 kolumn, CHR16 | Ekran `$5000`, Color RAM `+$0402`, krok 164 bajty |
| Znaki jednobitowe | Baza `$6000`, 8 bajtów na znak. Znaki `$0101/$0102` mają inne piksele niż `$01/$02`. |
| FCM i NCM | Dane w `$7000/$7040`. Numer znaku to adres danych podzielony przez 64. |
| Sprite 0 | Tablica `$7E00`, wskaźnik `$01E0`, obraz `$7800`. Tablica kontrolna `$7E10` wskazuje przez `$01E1` na pusty obraz. |
| Palety | Bank 2 dla tekstu i bank 3 dla sprite’ów. Bank 1 zawiera wariant kontrolny. |

`video_text_set` obsługuje V200 i 40 lub 80 kolumn. Przekazany krok obejmuje wypełnienie wiersza w obu buforach. `$D07B` dostaje liczbę wierszy pomniejszoną o jeden. Komórka CHR16 ma numer znaku w kolejności młodszy–starszy bajt w ekranie oraz atrybut i kolor w tej kolejności w Color RAM. `M65_TEXT_FCLRHI` nadaje znakom o numerach powyżej `$FF` tryb FCM. NCM jest atrybutem pojedynczej komórki CHR16 i wyświetla po dwa piksele z bajtu, od młodszej połówki. Niewidoczna komórka GOTOX zmienia X kolejnego znaku w ramach wiersza. Dodatkowe pola CHR16 opisuje rozdział o VIC-IV. [Tryby znaków i Raster-Rewrite Buffer](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L446)

Program musi zapewnić osobowość MEGA65 i standardowy stan tekstowy `$D011/$D016`, z wyłączonym CHARY16. Funkcje od układu, początku tekstu, fontu i tablicy sprite’ów wyłączają HOTREG. Ponowne włączenie może przywrócić adresy i rozmiary wyliczone z rejestrów starszych trybów. Zapis położenia tekstu zachowuje bity SPRTILEN w `$D04D/$D04F`. Program konfigurujący grafikę powinien wyłączyć wyświetlanie na czas sekwencji zapisów i mieć wyłączny dostęp do używanych rejestrów. Zmiany są trwałe do następnej konfiguracji. Funkcje walidujące zwracają `false` bez zapisu. [HOTREG w przewodniku](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L349) · [Mapa I/O rdzenia](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)

`video_palette_select` ustawia kolejno bank CPU, tekst/bitmapę, sprite’y i bank alternatywny. `video_palette_rgb` przyjmuje zwykłe natężenia RGB i zamienia połówki bajtów przed zapisem. Rozdzielczość czerwieni wynosi 7 bitów i funkcja zaokrągla natężenie w dół. Dla kolorów 0–15 włącz paletę RAM w `$D030.2`. [Palety VIC-IV](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L798) · [Implementacja RGB w Xemu](https://github.com/lgblgblgb/xemu/blob/40dfef0d1d5f56be2469492715c12bdb32c75b67/targets/mega65/vic4_palette.c)

## Budowa i próby

```sh
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 -i=include -o=p2_graphics.prg samples/mega65/p2_graphics.c
OSCAR64=/ścieżka/do/oscar64 XEMU=/ścieżka/do/xmega65 ARTIFACTS=/ścieżka/do/wyników tests/p2/run.sh
```

W przykładzie klawisze 1–4 wybierają odpowiednio CHR8, CHR16, FCM/NCM z GOTOX oraz przesunięcie początku tekstu o cztery piksele w obu osiach. Program sam przejmuje VIC-IV i wyłącza IRQ do resetu. Zmiana początku tekstu jest pojedynczym krokiem przydatnym w płynnym przewijaniu.

Test wymaga Pythona 3 z Pillow. Uruchamia natywne PRG `-O0` i `-O2` w Xemu `40dfef0` ze stubem i blokadą standardu wideo. Scenariusze tekstu, sprite’a, FCM/NCM/GOTOX i przesunięcia działają w PAL i NTSC. Kontrole w PAL zmieniają pojedynczy parametr lub atrybut i sprawdzają konkretną zmianę pikseli lub położenia. Oddzielna próba sprawdza górne granice adresów, zachowanie SPRTILEN i odrzucanie niepoprawnych argumentów. `ARTIFACTS/p2` zawiera zrzuty, odczyty UART, logi Xemu, PRG i listingi. Współrzędne w `check.py` odnoszą się do pełnych ramek Xemu z przypiętą wersją. Sprzęt FPGA i start tego przykładu z ROM BASIC 65 pozostają do sprawdzenia.
