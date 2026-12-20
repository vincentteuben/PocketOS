# Evidence index

- release-host.log: first full host run; all test/build steps pass, exit 1
  at report generation (no Git checkout). Source-manifest fallback fixes it.
- release-host-final.log: final host gate including documentation regeneration.
- docs.log: report generation and reproducibility check after the repair.
- tools.log: profile matching and serial benchmark parser tests.
- idf-matrix.log: all six real target compile commands blocked by missing
  ESP-IDF toolchain; no firmware output, no green compile.
- public-api.log: canonical recorded API checksum check.

No fake ESP-IDF driver headers, mock build successes, or fabricated device
timings are supplied. App integration tests use a mock device provider.
