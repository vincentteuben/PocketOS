# PocketOS Freestanding

This target compiles and links PocketOS without a CRT, standard C library, C++
runtime, or host libraries. `runtime.cpp` supplies the small memory, formatting,
math, and C++ ABI subset used by Core. The result is a static ELF intended as a
link-integrity target, not as firmware for a specific board.

```sh
sh build.sh freestanding
```
