# Oryginalny Hello World Oscar64

```sh
OSCAR64=/ścieżka/do/oscar64 OSCAR64_SOURCE=/ścieżka/do/upstream \
XEMU=/ścieżka/do/xmega65 MEGA65_ROM=/ścieżka/do/MEGA65.ROM \
ARTIFACTS=/katalog/wyników tests/samples/originals/run.sh
```

Skrypt buduje oryginalny `helloworld` z celem MEGA65. Przy `-O0` i
`-O2` sprawdza adres programu BASIC 65 `$2001`, start z natywnego
`READY.` Xemu, tekst na ekranie i powrót do BASIC 65.
