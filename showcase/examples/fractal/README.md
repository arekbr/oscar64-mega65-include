# Mandelbrot Explorer

Interaktywny fraktal w trybie H640/V200. **1** pokazuje cały zbiór, **2**
przybliża lewą część, **3** pokazuje mniejsze struktury na osi rzeczywistej.
**Spacja** włącza lub wyłącza animowanie palety. Kadr powstaje stopniowo.
Po uruchomieniu programu wróć do BASIC 65 przez reset emulatora lub MEGA65.

Przykład rozwija motyw fraktali z katalogu Oscar64. VIC-IV widzi
640×200 logicznych pikseli po jednym bajcie na piksel. Tablica ekranu
CHR16 pod `$9000` ma 80 komórek w wierszu. 128 000 bajtów glifów FCM
leży w Chip RAM od `$40000` do `$5F3FF`.

Pętla oblicza iteracje w arytmetyce Q4.12. Sprzętowy mnożnik
wyznacza kwadraty i iloczyn współrzędnych. Stałe części urojone na osi
dają symetrię zespoloną, więc każdą obliczoną linię zapisujemy
równocześnie po obu stronach osi obrazu. DMAgic wysyła gotowe pasy
z dwóch buforów po 5120 B. Zmiana kolorów odbywa się w rejestrach
palety i używa tych samych indeksów w pamięci obrazu.

```sh
python3 showcase/build.py wynik fractal --disk
xvfb-run -a python3 showcase/examples/fractal/verify.py wynik/fractal.prg wyniki-fractal
```

W Xemu wczytaj `fractal.prg` w trybie 65 lub na obrazie D81 wpisz
`RUN"FRACTAL"`. Test porównuje punkty w obu połowach obrazu z osobnym
obliczeniem w Pythonie, sprawdza widoczne kolory i uruchamia zmianę
palety oraz kadru za pomocą natywnej kolejki klawiatury.
[Tryb pełnokolorowy VIC-IV](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex)
