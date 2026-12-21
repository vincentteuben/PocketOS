# Native PocketOS Store and Chronicles

The built-in `APPSTORE` app displays the approved PocketOS Store catalogue
layout under normal Silk chrome. The **Create an app** control is disabled
(no action is attached). Open leads to factual app details, not a simulated
native launch. The current Store format, `raith-web-v1`, is for the Store's
reviewed browser preview, not PocketOS's native app ABI or `.pos` packages.
Use the [official Store](https://github.com/vincentteuben/PocketOS-Store) preview
builder to play the accepted web app. Nothing is installed or executed by the
catalogue or Chronicles. The legacy explicitly selected **Package diagnostics**
view preserves the existing bounded `hello.pos` download/run fixture, separate
from community entries and still subject to the target's existing HTTP and
storage capabilities/permissions. No automatic HTTP is started by the catalogue.

The native Chronicles reader is the first consumer of `PocketGUITextView`.
It shows accepted story prose in canonical chronological order, includes the
original founder message at the end of each chapter, and identifies the text
as fictional. The source retains UTF-8; the native font may transliterate
characters it cannot display. Navigation uses the existing controls in
[CONTROLS.md](../CONTROLS.md), including page buttons for touch or pointer
when vertical Silk gestures are reserved for system actions. Details and
Chronicles share the same bounded text component. For the approved black
Store appearance, the application body renders stock dark background as black;
Silk retains the global theme and user-configured custom backgrounds are not
otherwise overridden. The crown masks derive from the existing canonical crown
geometry; the app artwork is a provisional sequencer-grid icon.

## Offline snapshot and refresh

The initial snapshot was generated from the full accepted original Store
revision `deef06613f86e7b7cdf127c76b53388c5aff218b`, which contains **Two Islands
Riddim** by Team Dushi, version 1.0.0, and its accepted chapter. The UI explicitly
labels the source an official main *snapshot*, not a live network catalogue.
Catalogue/chapter constants live in flash in `src/apps/app_store/catalog_snapshot.h`;
licenses are preserved adjacent in `LICENSE.store-data`. No content is fetched,
parsed, or allocated from the heap at boot. The reader borrows bounded static
text and does not execute Markdown or JavaScript.

To refresh, obtain a complete clean checkout of the official Store at an
independently reviewed commit from `main`. Run from the PocketOS repository:

```sh
python3 tools/generate_store_snapshot.py /path/to/PocketOS-Store <full-commit-sha>
```

This explicit refresh tool uses the canonical Store Chronicles collector and
reads tracked manifests; it does not run Store apps. Review the generated
header and licenses together with the source commit. The build remains entirely
offline and has no GitHub checkout, Python or network dependency for this data.
The generator accepts at most 64 entries, 128 chapters, 32 KiB of prose per
chapter, and currently only the reviewed `raith-web-v1`/MIT format. A future
native format must be reviewed separately rather than inferred from a web app.

The implementation is available only in the existing profiles which compile
`POCKET_OS_APP_APPSTORE`: hosted RAITH desktop/null, legacy Linux SDL and
interactive WASM according to their respective target settings. It does not
change app counts nor automatically enable Store on embedded targets. Build
and framebuffer checks do not qualify physical hardware or web-preview launches.

### Instance-local reader and diagnostics state

The Store's current page, catalogue/chapter cursor, TextView, backing detail
text and package diagnostics status/pending flag are one optional native
`private_object<StoreState>()` owned by the PocketOS instance. Entering or
leaving Store resets only that instance's reader/navigation; the diagnostic
status and pending request retain their existing relaunch behavior. The crown
mask cache is immutable after creation and deliberately shared. If typed
storage is unavailable, the Store displays an unavailable-memory page and does
not accept package or navigation actions. See
[optional app-private storage](foundation/SUBSYSTEMS.md).
