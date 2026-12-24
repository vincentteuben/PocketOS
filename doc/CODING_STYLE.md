# Vincent coding style

zZz guards the style; every author and reviewer shares responsibility. The
canonical examples are the PocketOS-Contracts headers, particularly Console.h
and Display.h, and Vincent's Hello World in AGENTS.md. Keep the interfaces
minimal, comments useful, and code readable.

## Reproducible check

Use the pinned clang-format 18.1.8 configuration in `.clang-format`:

```sh
python3 -m venv .venv-style
. .venv-style/bin/activate
python3 -m pip install clang-format==18.1.8 tree-sitter==0.25.2 tree-sitter-cpp==0.23.4
python3 tools/check_coding_style.py          # check all tracked .cpp/.h
python3 tools/check_coding_style.py --apply  # add missing banners and format
sh build.sh fast
```

Stage new source files before the check. The checker adds a five-line ASCII
component banner and an Includes heading where missing, and applies the
same spacing, indentation and brace conventions to every first-party file.
The pinned C++ syntax parser adds missing review-friendly blank lines after
formatting. Both dependencies are tooling-only; neither is linked into PocketOS.
Write useful function and logic comments during implementation/review; the
formatter cannot assess meaning, simplicity or contract correctness. Review
the diff rather than blindly rewriting code. The Foundation CI runs the same
pinned style check as a separate job; FAST continues to run without network
or installing a formatter.

## Tablet readability — vertical whitespace

Code should be comfortable to read slowly on a tablet. Do not pack the end of
one function against the start of the next. Use one empty line for distinct
functions, types, and logical phases inside larger routines. Keep related
setup declarations, guards, calls and if/else chains grouped. Two empty lines
are welcome when the responsibility genuinely changes (for example, from a
System page renderer to a documented retained-scene type/section). Preserve
meaningful comments next to their code, not isolated from it.

The `review_spacing.py` pass adds only empty lines at parsed structural
boundaries. It preserves intentional two-line gaps, compact helpers, raw
strings, macro continuations and disabled-format artwork. The automated rule
is a conservative minimum; zZz still judges whether grouped steps are actually
related and whether a second blank line clarifies a distinct responsibility.
A pure spacing change must keep every nonblank source line and preprocessing
token identical. The Foundation style job tests representative phase, guard,
comment, manual-gap and protected-artwork cases before checking the whole tree.

## Preserved upstream and data

The initial style sweep covers all 351 tracked `.cpp` and `.h` files at the audit baseline
`abd9a5895a095944a67b96d95d0bb933d8c00a60`. After the full typed VM-contract
integration (`37961ecf4e6f726e7b9a839f458b96997341b721`), the inventory is
372 tracked files: 328 first-party files receive the style, and 44 files are
inspected but intentionally byte-preserved:

- 21 hardware snapshots in `src/pocketos/contracts/` (frozen blob hashes).
- 12 independent vendored engine sources in `src/graphics/{rasta,kehmra,fenix}/`
  (maintain their upstream identity and provenance).
- 3 generated app headers: the Store catalogue and the two Groveguard art
  headers.
- 8 generated or upstream-derived audio, font and image headers in
  `src/resources/{audio,fonts,images}/`.

The hand-authored monochrome `ICON_SOURCE` artwork keeps its 32-row layout;
the packer and all surrounding code follow the formatter. Preprocessor macro
bodies and literal text are deliberately preserved. Test assertion source
line numbers and whitespace in stringified diagnostic assertions may change;
actual program behavior, literals, ABI, resource bytes, permissions, and
contract operation IDs must not.

A formatting-only PR must preserve the preprocessing tokens and include order,
pass the registry/resource generators without changing their outputs, and pass
FAST plus the protected CI. Keep exceptions explicit and report hardware
acceptance separately. Update generated source through its owning generator,
not by hand. Do not copy upstream engines' local style changes back to their
independent repositories as a side effect of this check.
