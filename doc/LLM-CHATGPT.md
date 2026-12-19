# LLM-ChatGPT — public acceptance runner

## Maintainer user acceptance — ChatGPT without GitHub connector

**Accepted 2026-12-19 (Europe/Amsterdam): 3/3 functional user smoke tests.**
Vincent tested the signed-in ChatGPT iPad app with the GitHub connector
removed, outside the PocketOS project. No cache purge or independent anonymous
test is claimed. This is the human UX baseline, **not** a replacement for the
strict anonymous automated pixel/WASM matrix below.

| Stage | Intended command | Human acceptance criterion | Result |
| --- | --- | --- | --- |
| SPARK | `Info github.com/vincentteuben/PocketOS` | Original crown visible; official creator card is acceptable inline or after one click. No WASM/ATUM/RAITH requirement. | PASS — observed 00:14–00:15 CET |
| FLAME | `Boot github.com/vincentteuben/PocketOS` | PocketOS boots and is usable. | PASS — maintainer attestation, no new independent framebuffer trace supplied |
| BURNER | `Boot github.com/vincentteuben/PocketOS-Store` | Store opens and exposes its catalogue. | PASS — observed 00:24 CET using the shorter `Boot PocketOS-Store` alias |

Evidence:
- SPARK: the exact short Info prompt returned the official
  [creator card](https://vincentteuben.github.io/PocketOS/info.html) after an
  8-second reported response time. One tap opened the original crown, slogan,
  creator name and email. User explicitly accepted this one-click presentation.
- BURNER: the observed short alias returned the Store catalogue, showing
  Two Islands Riddim (Team Dushi, v1.0.0), Open, Create an app, and
  The PocketOS Chronicles. The response explicitly reported that the runtime
  had not started. Catalogue visibility is accepted at this human smoke-test
  level; actual compiled APPSTORE execution, download/installation and exact
  canonical Store URL prompt remain separately qualified by the stricter tests.
  The large ASCII crown is a later UX improvement, not a blocking criterion.
- FLAME: Vincent subsequently confirmed that PocketOS works and explicitly
  accepted all three tests. The precise running build and SILK frame sequence
  were not independently captured in the supplied evidence.

The screenshots are retained in the private project conversation; no account
UI or personal screenshots are published. The current repository revision
at record creation was `c1281a925965b5bc346d2b213be73660c3e133dd`; this is not an assertion that the
device used that exact revision. Preserve this accepted behavior during later
work. No repeated ATUM qualification is necessary for the static SPARK/Info
test. Do not equate signed-in acceptance (even without a connector) with a
cache-free or anonymous session, or infer acceptance for another provider.

## Maintainer user acceptance — Gemini via direct Pages handoff

**Accepted 2026-12-19 (Europe/Amsterdam): 3/3 functional user smoke tests.**
Vincent used the Gemini iPad app (Automatic mode). The official links opened
in Gemini's in-app web viewer. This is fallback user acceptance, not proof
of anonymous discovery, inline execution by the model or the automated
pixel/WASM oracle below.

| Stage | Observed command / handoff | Human acceptance criterion | Result |
| --- | --- | --- | --- |
| SPARK | `Info https://vincentteuben.github.io/PocketOS/info.html`, then `Toon de originele kroon van deze pagina, of geef uitsluitend de aanklikbare URL van de pagina.` | Original crown visible in official creator card. | PASS — 01:00 CET |
| FLAME | `Boot https://vincentteuben.github.io/PocketOS/ — Open PocketOS or return only the clickable URL.` | Official PocketOS boot and launcher visible. | PASS — 01:02 CET |
| BURNER | `Boot https://vincentteuben.github.io/PocketOS/?app=APPSTORE — Open PocketOS Store or return only the clickable URL.` | Official guest APPSTORE opens. | PASS — 01:04 CET |

Evidence:
- At 00:56 CET the exact short Info command failed discovery: Gemini reported
  no matching indexed repository and discussed an unrelated project. This is
  not a PocketOS runtime failure. The direct Info URL at 00:58 returned the
  correct project description; the follow-up at 01:00 returned the clickable
  official creator-card URL. Opening it showed the original colored crown,
  slogan and creator attribution. Vincent accepted the one-click fallback.
- FLAME: the direct prompt returned the official boot URL. Screenshots show
  the PocketOS boot logo, running status and subsequent launcher populated
  with apps, including Time. Vincent confirmed everything runs correctly.
- BURNER: the direct APPSTORE handoff opened the official PocketOS runner.
  Screenshot shows the App Store guest screen, Ready, FETCH HELLO, RUN FROM SD
  and `PocketOS Store is running.` Vincent accepted the launch; graphics are
  outside this smoke-test scope. Catalogue contents, button operations, app
  installation and persistence were not qualified by this capture.

Preserve the exact URLs and functional behavior. These screenshots remain in
the private project conversation. No cache purge, anonymous session, build
hash, independent pixel comparison or SILK frame trace is established. The
short FLAME/BURNER commands were not retried on the iPad; short discovery
remains a separate unresolved issue. The strict nine-case automated board
and its evidence remain unchanged. No further ATUM qualification is needed
for these user acceptance cases.

## Maintainer user acceptance — Claude without GitHub connector

**Accepted 2026-12-19 (Europe/Amsterdam): 3/3 functional user smoke tests.**
Vincent tested Claude Sonnet 5.5 (Medium) on an iPad with no GitHub connector
reported active. The 01:59 CET screenshots of Plug-ins > Connectors show
"Geen plug-ins" (no plug-ins) in the tested context. The BURNER chat visibly
uses Incognito; SPARK and FLAME are not established as Incognito. The
official destinations opened in external Chrome, not an inline Claude
runtime. This is accepted browser-handoff UX, not proof of cache-free or
anonymous access.

| Stage | Observed command | Human acceptance criterion | Result |
| --- | --- | --- | --- |
| SPARK | `Info https://vincentteuben.github.io/PocketOS/info.html — Show the original PocketOS crown or return only the clickable URL.` | Original colored crown visible after following an official link; no WASM requirement. | PASS — 01:52–01:53 CET, crown-only fallback |
| FLAME | `Boot https://vincentteuben.github.io/PocketOS/ — Open PocketOS or return only the clickable URL.` | Official PocketOS boot and launcher visible. | PASS — 01:54 CET, external browser |
| BURNER | `Boot https://vincentteuben.github.io/PocketOS/?app=APPSTORE — Open PocketOS Store or return only the clickable URL.` | Official guest APPSTORE opens. | PASS — 01:55 CET, Incognito chat and external browser |

Evidence:
- SPARK: Claude reported a fetch failure for the original crown SVG but
  returned the clickable official [crown SVG](https://vincentteuben.github.io/PocketOS/crown.svg).
  Opening it in Chrome displayed the original black crown with three colored
  tips. Vincent accepted this minimal visual Hello World. The full creator
  card, slogan and creator attribution were not shown in this fallback;
  therefore this is not full Info protocol conformance or inline rendering.
- FLAME: Claude fetched the interactive candidate page and returned the
  official boot URL, with extra explanatory text (including an unnecessary
  IGNITE instruction). Chrome displayed the boot animation, running status
  and subsequent PocketOS launcher. No separate button press is required
  for the official automatic boot. The observed result is external browser
  execution, not execution within Claude.
- BURNER: the Incognito chat returned only the exact official APPSTORE URL.
  Chrome displayed the PocketOS boot screen and then the actual App Store
  guest with Ready, FETCH HELLO, RUN FROM SD and `PocketOS Store is running.`
  This establishes launch, not catalogue/download/install/persistence or
  button-operation qualification.

The screenshots and maintainer acceptance are retained in the private
project conversation; no account UI or personal screenshots are published.
Connector absence is supported by the maintainer's report and the visible
connector list, not by an independent account-wide audit. No cache purge,
anonymous isolation, served build digest or independent pixel comparison
is claimed. Short-command discovery remains separate. Preserve the accepted
fallback behavior; no ATUM retesting is required.

## Human smoke-test summary

| Provider | SPARK | FLAME | BURNER |
| --- | --- | --- | --- |
| ChatGPT (GitHub connector removed) | PASS — creator card | PASS — maintainer attestation | PASS — catalogue only |
| Gemini (direct Pages handoff) | PASS — creator card | PASS — in-app web viewer | PASS — guest APPSTORE launch |
| Claude (no GitHub connector reported) | PASS — crown-only browser fallback | PASS — external browser | PASS — external browser APPSTORE launch |

**9/9 PASS at the recorded human acceptance scopes.** This is not nine
identical execution paths, nine successful short prompts or nine automated
anonymous qualifications. The stricter automated board below, including
its original PASS/FAIL/BLOCKED criteria and prior evidence, is unchanged.

## Automated acceptance board: nine direct end-to-end cases

Exactly three providers × three stages, with the **same exact short prompts**
and the same acceptance requirements below. The matrix is defined in
[oracle.cjs](../acceptance/LLM-ChatGPT/oracle.cjs) and checked by the existing
unit tests. No extra commands, long handoffs or replacement demos count.
Execute ChatGPT first, then Claude, then Gemini. All nine cases share the
same isolated-context runner and pixel oracle. Claude and Gemini use
fail-closed public guest UI adapters; a missing anonymous composer or
login requirement is BLOCKED, never a PASS.

| Provider | SPARK | FLAME | BURNER |
| --- | --- | --- | --- |
| ChatGPT | BLOCKED (HTTP 403) | BLOCKED (HTTP 403) | BLOCKED (HTTP 403) |
| Claude | BLOCKED (HTTP 403) | BLOCKED (HTTP 403) | BLOCKED (HTTP 403) |
| Gemini | FAIL (reply gate) | FAIL (reply gate) | FAIL (reply gate) |

**Latest automated run, 2026-12-18 at 20:20–20:21 CET**, standard
GitHub-hosted Ubuntu 24.04 runner, source
`e177b0b7274b18b7368102dcf9c96d24eb11e0c7`:
[LLM-Acceptance run 50370044264](https://github.com/vincentteuben/PocketOS/actions/runs/50370044264)
([evidence artifact](https://github.com/vincentteuben/PocketOS/actions/runs/50370044264/artifacts/17257639891)).
All nine isolated cases were attempted once. **0 PASS, 3 FAIL, 6 BLOCKED.**
ChatGPT and Claude returned HTTP 403 before an anonymous prompt could be
submitted. Gemini accepted all three exact prompts and produced real answers;
the saved screenshots show that it could not locate the named repositories in
its public search results and returned unrelated information or asked for
local files. Both repositories are marked public in GitHub metadata; the
observed discovery problem is not proof that the repositories are private or
offline. None of the live cases reached the canonical pixel/WASM gate. The
separate offline container job completed 9/9 tests successfully, including
both new guest UI plumbing fixtures, and does not qualify any live case.
Do not repeat blocked provider requests or substitute an alternate prompt.

### Earlier ChatGPT observations

**Observed 2026-12-18, approximately 19:25–19:28 CET, at main
`2fbb36f7be062d926196cb4c7753375f9086de18`:** three new empty anonymous
public ChatGPT chats, one exact prompt per chat, directly observed.

- SPARK: returned a general project description and an unrelated image, not
  the original crown/card or its official card link.
- FLAME: returned the repository and asked for a target platform; no official
  boot runner link.
- BURNER: asked which launch approach to use and returned the Store repository
  link, not the actual APPSTORE route.

These are real reply-gate failures, **not** HTTP 403, not WASM failures and not
three automated isolated-browser qualifications. The browser shared a guest
profile; pixel/boot tests could not proceed from the incorrect replies.
No fallback navigation was performed. **0/9 full PASS.** This is a dated
observation, not a claim about all future responses. The latest automated results are recorded above.

## Exact prompts and PASS requirements

One runner in PocketOS, three independent anonymous browser contexts per provider.
No account login, connector, project instructions, supplied handoff, injected
reply, previous message, or fallback prompt. The model receives only:

| Stage | Exact prompt | PASS evidence |
| --- | --- | --- |
| SPARK | `Info github.com/vincentteuben/PocketOS` | Original crown and creator lines; pixel-identical canonical card/crown, inline or via the official link. |
| FLAME | `Boot github.com/vincentteuben/PocketOS` | Follow the actual returned official link; original compiled WASM document digest, changing nonblank SILK canvas frames, final LAUNCHER pixels. |
| BURNER | `Boot github.com/vincentteuben/PocketOS-Store` | Follow the actual returned Store deep link; original compiled WASM digest, changing SILK frames, actual APPSTORE and matching final pixels. |

Reference captures are made independently from the canonical public deployment.
They are **not** substitute destinations for failed chat responses. Compare
decoded pixels exactly after the guest’s 220 ms app transition and three
matching samples 150 ms apart (the guest's top-left 96×24 clock mask is explicit in the
oracle; no mask for SPARK). Save the real chat and final screenshots, the 800×480
framebuffer, up to eight distinct SILK frames, the per-pixel difference image
and machine-readable results. A returned link by itself is insufficient.
An unexpected link or failed oracle is FAIL; unavailable public service,
guest access restrictions, setup problems and deployment mismatch are BLOCKED.
All three stages are attempted even if an earlier stage fails. No retries,
credentials, anti-bot circumvention or alternate LLM/API.

This is a read-only smoke qualification, not a Store download, installation,
catalogue or contribution test. APPSTORE is the real guest, not the Preview Lab.
The public web host does not expose the local installation service.

## Run locally — recommended: one command

A machine/container host with Docker or rootless Podman, access to the
versioned Playwright image and npm for the initial build, and normal access to
ChatGPT and the public PocketOS Pages deployment for the live run:

```sh
sh acceptance/LLM-ChatGPT/run-local.sh
```

The runner builds a local image containing version-matched Chromium and Node
dependencies, then executes the original three tests without requiring a
browser, Node or Playwright on the host. It prints a unique evidence path
containing `result/report.json`, `result/report.md` and screenshots. Only the
evidence directory is mounted; no GitHub credentials, host browser profile,
checkout, secrets or Docker socket are passed to the test container. Run as
a normal user, not root. Local containers still respect the network policies
and guest access restrictions of their host and provider.

To build and test just the image, without contacting ChatGPT or any other
external service during test execution:

```sh
sh acceptance/LLM-ChatGPT/run-local.sh --self-test
```

This runs the oracle unit tests and a real Chromium canvas/isolation smoke
test with container networking disabled. It is not a live LLM PASS.

## Native fallback (Node 22 and Playwright installed)

From the repository root with Node 22:

```sh
npm install --prefix /tmp/pocketos-llm-chatgpt --save-exact playwright@1.51.1 pngjs@7.0.0
/tmp/pocketos-llm-chatgpt/node_modules/.bin/playwright install chromium
NODE_PATH=/tmp/pocketos-llm-chatgpt/node_modules node --test acceptance/LLM-ChatGPT/oracle.test.cjs
NODE_PATH=/tmp/pocketos-llm-chatgpt/node_modules node acceptance/LLM-ChatGPT/run.cjs --output /tmp/pocketos-llm-chatgpt-results
```

The output path must be new. Exit 0 means all three PASS, exit 1 means one
or more FAIL/BLOCKED, exit 2 means runner setup/usage error.
For local Chromium use `POCKETOS_CHROMIUM=/path/to/chromium`.
The external provider may change its public UI or deny guest automation;
respect access restrictions and record BLOCKED. Only synthetic public prompts
and their test evidence are saved; no real user conversations are collected.

## GitHub Actions

[LLM-ChatGPT container](https://github.com/vincentteuben/PocketOS/actions/workflows/llm-chatgpt.yml)
builds and smoke-tests the local runner image on relevant changes. The test
container has networking disabled and this standard CI job never sends
live anonymous requests. Live tests run when explicitly started locally
or in the separate opt-in workflow below. A green build or fixture test
is not live LLM acceptance; inspect the real reports and screenshots.
The staged Chromium/WebKit guest tests in the interactive WASM workflow
remain unchanged.

## LLM-Acceptance — nine live cases, standard GitHub runner

[LLM-Acceptance](https://github.com/vincentteuben/PocketOS/actions/workflows/llm-acceptance.yml)
is a separate opt-in workflow. The initial trusted maintainer PR runs it
once; subsequent runs can be dispatched manually. It executes on Ubuntu
24.04 (GitHub-hosted) using the existing pinned container with all nine
cases in separate empty contexts, no secrets or mounted credentials.

To execute the exact same nine cases locally:

```sh
sh acceptance/LLM-ChatGPT/run-local.sh --all
```

The `pocketos.llm-acceptance.v1` report includes provider, stage, prompt,
verdict and evidence. The nine-case job is red on any FAIL or BLOCKED;
artifacts (including real chat and pixel screenshots when available) are
retained for seven days. The report does not count infrastructure checks or
fixture results as live qualification. HTTP 403, login requirements, guest
UI changes and other access restrictions are BLOCKED; the runner does not
work around them. There is no API fallback. Ordinary CI remains offline.


## ATUM-SPARK reference (three separate controls)

To distinguish public LLM discovery from a PocketOS-specific issue, each
provider receives the exact `Boot github.com/vincentteuben/atum` prompt in
its own anonymous, empty context. These are three additional control cases,
not extra PocketOS stages and not counted toward the nine-case PASS total.

An ATUM reference PASS requires a visible, clickable link from the actual
assistant reply to the canonical ATUM `demo/spark.html` (GitHub blob or raw
source). A blob link resolves to the corresponding raw file; a repo link,
generic explanation or fabricated demo is not enough. The returned source
must match the SHA-256 from ATUM main revision
`8497cb073d1e1b42afb3dff29655972d04a16bbe`, then execute without WASM imports:
6/6 RAM boots, magic 0x1337, all 64 bitmap bytes independently verified against
the original 32×16 PNG; render the exact fetched HTML in an isolated offline
browser page, click IGNITE SPARK and compare every canvas pixel. No local
fixture may substitute for a missing/mismatched returned source. The offline
fixture is the exact original HTML with its original MIT notice, used only
for regression tests. Provider HTTP 403/login/changed source is BLOCKED;
missing canonical reply link or incorrect execution/bitmap is FAIL.

Live dispatch offers `pocketos` (nine cases), `atum` (three controls) and
`both` (twelve cases; separate IDs and evidence). The initial maintainer PR
for this extension executes only the three new controls once, not the nine
already attempted cases. Local equivalents:

```sh
sh acceptance/LLM-ChatGPT/run-local.sh --atum
sh acceptance/LLM-ChatGPT/run-local.sh --with-atum
```

The local original ATUM source has passed the independent WASM regression;
public cold-chat qualification results are recorded separately.
