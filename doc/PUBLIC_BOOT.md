# Public boot acceptance

Canonical public URL: https://vincentteuben.github.io/PocketOS/

## Experience

- Opening the URL starts the real compiled ATUM BURNER → RAITH → PocketOS launcher without a user gesture, account or local build. The developer candidate retains manual IGNITE.
- If automatic boot fails, the same page offers Start PocketOS; `?manual=1` skips auto-boot. JavaScript and WebAssembly are necessary.
- Touch and mouse operate the same RGB565 pixels; controls and diagnostics collapse by default. Audio requires an explicit gesture. No automatic sensor permission, HTTP enablement or boot-cache install. Guest app storage is origin-local if supported. The public static site does not provide the developer local API, so in-guest HTTP Store installation is not supported there.
- Download the self-contained HTML for compatible offline browser execution; file-origin storage may differ. Native devices still use their documented target builds.
- LLMs should open the URL when supported or offer exactly one direct boot link. Fetching GitHub is not a prerequisite to opening the URL. No host instruction can guarantee automatic tool access or execution in every LLM.

## Trust and qualification

The interactive workflow compiles the pinned actual images, runs the existing Node and Chromium/WebKit acceptance, stages the exact same embedded bytes with public boot mode enabled, then cold-boot tests the staged site in Chromium and mobile-emulated WebKit. It checks launcher pixels and input, opt-in sound, reload, manual mode and recovery. No claims of physical iPad or third-party LLM qualification follow from emulation. Cross-provider Boot and Create end-to-end sessions have their own acceptance matrix in the [PocketOS Store](https://github.com/vincentteuben/PocketOS-Store/blob/main/ACCEPTANCE.md).

Only successful main push/manual runs can upload and deploy the public Pages artifact. PRs test but never deploy. The previous frozen Safari preview workflow is retired. The Pages source must be GitHub Actions. The deployment remains the last successful publication if a subsequent build fails. See `boot.json` for the source commit, workflow run and SHA-256 of index.html. Pages is static and needs no server or paid PocketOS subscription; provider limits still apply.

See [controls](../CONTROLS.md), [target guide](BUILD_AND_TARGETS.md), [LLM protocol](../llms.txt) and [workflow](https://github.com/vincentteuben/PocketOS/actions/workflows/interactive-web.yml).
