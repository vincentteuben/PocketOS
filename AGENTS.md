# PocketOS agent instructions

## RC1 feature freeze — active (maintainer direction, 2026-12-25)

The supported release scope and evidence are recorded in
[RC1 readiness](doc/RC1_READINESS.md). Until Vincent explicitly lifts the
freeze, do not integrate new apps, drivers, ports, ABI/contract operations,
UI redesigns, dependencies or feature work. Defer feature proposals and stale
PRs; do not delete other contributors' work. Only reproducible defects,
regressions, release-blocking corrections and qualification documentation/tests
are eligible, with the smallest possible changes and protected PR verification.
Requalify affected software and repeat the corresponding physical test after
any code/configuration fix. Do not tag RC1 or claim physical acceptance before
Vincent records the hardware results. Keep actual CI results and unsupported
capabilities distinct; do not claim independent security certification.

## Vincent coding style — mandatory (zZz)

The canonical C/C++ coding style is the current
[PocketOS-Contracts](https://github.com/vincentteuben/PocketOS-Contracts)
style, particularly [Console.h](https://github.com/vincentteuben/PocketOS-Contracts/blob/main/Console.h)
and [Display.h](https://github.com/vincentteuben/PocketOS-Contracts/blob/main/Display.h).
Read the relevant contracts before writing code. Apply the same style to all
new and modified first-party C/C++ code, including apps, core, VM, platform
ports, examples and tests. The entire PocketOS team is responsible for it.

- Give new source files a compact `//` ASCII-art component banner, followed
  by `//  PocketOS - <component>` and, when needed, a short purpose statement.
  Use ASCII diagrams when they clarify architecture, data flow or a contract.
- Group includes under `// Includes`. Keep headers self-contained and
  dependencies minimal. Preserve required include guards and licenses.
- Use four spaces for indentation, no tabs, one statement per line and
  opening braces on the same line as the declaration or control statement.
- Put a space just inside non-empty function and control parentheses:
  `write( data, size )`, `if ( ready )`, `int main( void )`. Keep empty
  parentheses as `available()`. Use spaces after commas and around binary
  operators. Follow the established contract style for pointer declarations
  (`const void* data`), identifiers and existing interfaces.
- Use short, useful `//` comments above functions and logical steps. Explain
  purpose, ownership, assumptions and non-obvious behavior. Keep the friendly
  PocketOS tone; avoid boilerplate, redundant commentary and noise.
- Use vertical whitespace as visual structure, especially for evening code
  review on a tablet. Leave at least one empty line between distinct function
  and type definitions, and between setup, decisions and subsequent actions
  in longer routines. Use two empty lines between genuinely separate areas
  of responsibility; do not remove intentional two-line gaps. Keep related
  declarations, guards and if/else chains together, and keep comments attached
  to the code they describe. The [coding style guide](doc/CODING_STYLE.md)
  defines the repeatable spacing check. Never add whitespace inside literal
  content, macro continuations or generated artwork.
- Keep algorithms, public interfaces and examples small, straightforward
  and readable. Do not introduce layers or dependencies just to demonstrate
  a simple operation. Use plain C when C is requested.
- Respect the contracts: a style-only edit must not change semantics, ABI,
  public names, behavior or performance. Leave generated and third-party
  code alone. Bring touched first-party code into style without mass
  reformatting unrelated files or mixing sweeping cleanup with functional work.

### Canonical C example (Vincent-approved)

```c
//
//  #   # ##### #     #      ###
//  #   # #     #     #     #   #
//  ##### ####  #     #     #   #
//  #   # #     #     #     #   #
//  #   # ##### ##### #####  ###
//
//  PocketOS - Hello World
//

// Includes
#include <stdio.h>

// Application entry point.
int main( void ) {
    // Say hello to the world.
    printf( "Hello World!\n" );

    // All done! ;-)
    return 0;
}
```

This is a hosted C coding-style example, not a PocketOS hardware contract
or a claim that every target supplies stdio.

### Style review

zZz (Night Shift) is the coding-style guardian. All team members, including
CP, must follow this standard when authoring code and reviewing changes.
Before submitting a PR, review its diff against the contracts and this
example: banner, indentation, spacing, comments, naming, simplicity and
unchanged contract semantics. Correct violations in the touched code and
report any necessary exception. zZz's style review is part of the team's
definition of done; it never substitutes for Bob's FAST tests, Frank's
contract review, Kevin's security checks or the protected merge procedure.
Report style review and test evidence honestly.


## Controls and target consistency

CONTROLS.md is the authoritative user-facing control map. Every change to
input, gesture defaults, key bindings, physical button mappings, host window
controls or console routing must update the affected section of CONTROLS.md
and the relevant regression tests in the same commit.

Do not create competing control tables in target READMEs. Link to CONTROLS.md
and retain target-specific setup and acceptance evidence. Distinguish shared
SILK actions from app-specific, physical and host-specific actions. Report
unsupported mappings and distinguish implemented, CI verified and hardware
verified. Keep Ubuntu/Windows desktop semantics aligned; any intentional
difference must be documented. Never infer physical acceptance from CI.

Preserve existing platform and contract compatibility unless the change is
explicitly approved. Use pinned dependencies, verify actual CI, and never
claim a push or test has succeeded before checking evidence.

## Graphics unit-test standard (Testnators)

Follow [the graphical unit-test standard](doc/GRAPHICS_TESTS.md). For
deterministic raster rules, use small, manually authored complete RGB565
expected images (including unchanged pixels) with unsigned comparisons and
coordinate diagnostics. Test clipping, guards and damage separately; retain
semantic, animated and hardware integration coverage. Never generate the
unit-test oracle from the renderer under test. Run `sh build.sh fast` before
proposing changes; target-specific hardware/transport checks remain separate.

## Design-first applications

Keep one editable, self-contained `design.svg` in each built-in app directory.
Update it with any visual, input, navigation or capability changes. See
[the app design standard](doc/APP_DESIGN.md). Keep the shared palette and
control map canonical. Design sheets are source artwork/documentation, not
runtime assets or substitutes for manually specified pixel tests. Review
NULL-render evidence and verify `fast` before proposing the PR.

Use the canonical [PocketOS SemiBold font](design/PocketOS-SemiBold.ttf)
for editable UI typography (family PocketOS-SemiBold, weight 600). Follow
[the font guide](design/FONT.md) and regenerate/check the native atlases and
resource master whenever the TTF changes. Keep the original logo and clock
artwork separate.

## Sprint crown ritual (Eline)

Each sprint day with a crown award gets a genuinely new design reflecting
that day's milestones. Eline invites a different rotating teammate to
co-design it. Never reuse yesterday's artwork, merely rename a PNG, or
change only its date. Archive the final PNG in
`journal/YYYY-MM-DD_sprint_crown.png`; preserve past accepted crowns.
Before pushing, compare with earlier crown images (at minimum reject an
identical Git blob SHA, and visually check that the design is distinct).
If a duplicate was accidentally archived, replace only the duplicate with
an original design, keeping the previous day's crown intact. Do not claim
an all-green release crown when release acceptance is incomplete.

## Community mode — mandatory scope boundary

Read [llms.txt](llms.txt) and [doc/COMMUNITY.md](doc/COMMUNITY.md). Boot, Ask and Info requests are read-only. Ask answers from retrieved public sources using a relevant fictional team persona; Info renders only the original creator card or links to the official card. Create requests require a proposal and explicit build approval, then work only in the authenticated user's fork of PocketOS-Store, in an isolated app branch. A community "push to main!" is never permission to write official branches or merge a Store submission. Never modify official OS/Contracts/ATUM/RAITH/ports as part of app generation. A user's app acceptance only authorizes submission for independent maintainer review. Authorized upstream maintenance still uses PRs and existing acceptance rules. Where the existing sprint crown ritual says push to main, use the protected maintainer PR path instead; do not bypass branch rules.

## Documentation and story continuity

Use `doc/` for all shared technical documentation; do not recreate `docs/`. See [the index](doc/README.md). Keep target-local READMEs near their sources. Keep the public README short (crown, what, Boot, Create, Ask, Info, philosophy, creator attribution and crown).

Every authorized community app build creates one fictional journal episode in `apps/<id>/JOURNAL.md` inside the same Store fork and app branch. Follow [the team guide](doc/TEAM.md) and the [Store Create UX](https://github.com/vincentteuben/PocketOS-Store/blob/main/CREATE.md). Present a short teaser and the full chapter with the preview. Do not write to the central journal on every Create request; the chapter is submitted with the accepted app through the independent Store PR. Never imply fictional events are real tool results, real personal information or actual test evidence. Keep story and engineering evidence separate.
