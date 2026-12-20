# PocketOS PPM 800x480

This hosted target runs the minimal VIDEO/THEME/HELLO configuration without a
windowing library. It writes `build/screenshot.ppm` and compares the result to
the SHA-256 in `golden.sha256`.

```sh
sh build.sh ppm_800x480
```
