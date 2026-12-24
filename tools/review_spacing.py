"""Insert review-friendly blank lines at C++ structural boundaries.

Only insert empty physical lines. Never split expressions, alter indentation,
move comments, touch macro continuations, or edit clang-format-off data.
"""
from tree_sitter import Language, Parser
import tree_sitter_cpp

LANGUAGE = Language(tree_sitter_cpp.language())
SCOPES = {"translation_unit", "declaration_list", "field_declaration_list", "preproc_if",
          "preproc_ifdef", "preproc_else", "preproc_elif"}
TYPES = {"class_specifier", "struct_specifier", "union_specifier", "enum_specifier"}
CONTROL = {"if_statement", "for_statement", "for_range_loop", "while_statement", "do_statement",
           "switch_statement", "try_statement", "compound_statement"}
DECLARATIONS = {"declaration", "type_definition", "alias_declaration", "using_declaration"}


def first_row(node):
    return node.start_point.row


def last_row(node):
    return node.end_point.row - int(node.end_point.column == 0)


def line_count(node):
    return last_row(node) - first_row(node) + 1


def definition_kind(node):
    if node.type == "function_definition":
        return "function"
    if node.type == "namespace_definition":
        return "namespace"
    if node.type in TYPES and node.child_by_field_name("body") is not None:
        return "type"
    if node.type in {"declaration", "field_declaration", "type_definition", "template_declaration",
                     "linkage_specification", "export_declaration"}:
        for child in node.named_children:
            kind = definition_kind(child)
            if kind:
                return kind
    return None


def is_guard(node):
    if node.type != "if_statement" or node.child_by_field_name("alternative") is not None:
        return False
    body = node.child_by_field_name("consequence")
    if body is None:
        return False
    if body.type == "compound_statement" and len(body.named_children) == 1:
        body = body.named_children[0]
    return body.type in {"return_statement", "continue_statement", "break_statement", "goto_statement"}


def blocked_rows(lines):
    """Protect manually laid out data and preprocessor logical lines."""
    blocked = set()
    disabled = False
    continuation = False
    for row, line in enumerate(lines):
        marker = line.strip()
        if marker.startswith(b"// clang-format off") or marker.startswith(b"/* clang-format off"):
            disabled = True
        if disabled or continuation or marker.startswith(b"#"):
            blocked.add(row)
        continuation = (continuation or marker.startswith(b"#")) and marker.endswith(b"\\")
        if marker.startswith(b"// clang-format on") or marker.startswith(b"/* clang-format on"):
            disabled = False
    return blocked


def add_review_spacing(source):
    """Keep deliberate one/two-line gaps; add missing definition/phase gaps."""
    lines = source.splitlines(keepends=True)
    if not lines:
        return source
    blocked = blocked_rows(lines)
    gaps = {}

    def ensure_gap(row, count):
        if row <= 0 or row >= len(lines) or row in blocked:
            return
        previous = row - 1
        while previous >= 0 and not lines[previous].strip():
            previous -= 1
        if previous < 0 or previous in blocked or lines[previous].rstrip().endswith(b"\\"):
            return
        if lines[row].lstrip().startswith(b"#") or lines[row].lstrip().startswith(b"}"):
            return
        present = row - previous - 1
        if present < count:
            gaps[row] = max(gaps.get(row, 0), count - present)

    def siblings(node):
        """Associate leading standalone comments with the following item."""
        previous = None
        comments = []
        for child in node.named_children:
            if child.type == "comment":
                if previous is None or first_row(child) > last_row(previous):
                    # Do not detach a comment on the previous statement's line.
                    comments.append(child)
                continue
            start = first_row(child)
            if comments and last_row(comments[-1]) + 1 == start:
                start = first_row(comments[-1])
                for comment in reversed(comments[:-1]):
                    if last_row(comment) + 1 != start:
                        break
                    start = first_row(comment)
            comments = []
            yield child, start
            previous = child

    def visit(node):
        if node.type in SCOPES:
            previous = None
            for child, start in siblings(node):
                kind = definition_kind(child)
                prior = definition_kind(previous) if previous is not None else None
                if previous is not None and start > last_row(previous) and (kind or prior):
                    # Avoid piercing preprocessor directives or splitting a
                    # standalone declaration from its continuation.
                    if not child.type.startswith("preproc_") and not previous.type.startswith("preproc_"):
                        count = 1
                        # Larger, genuinely separate sections may breathe twice:
                        # a new namespace or a documented type after a substantial function.
                        if (prior and kind and ("namespace" in {prior, kind} or
                            (prior == "function" and kind == "type" and line_count(previous) >= 8
                             and start < first_row(child)))):
                            count = 2
                        ensure_gap(start, count)
                previous = child
        elif node.type == "compound_statement" and not node.has_error:
            items = list(siblings(node))
            # Preserve compact helpers; give longer routines visual phases.
            if len(items) >= 3 and line_count(node) >= 6:
                previous = None
                declaration_run = 0
                for child, start in items:
                    if previous is not None and start > last_row(previous):
                        current_control = child.type in CONTROL and line_count(child) > 1
                        prior_control = previous.type in CONTROL and line_count(previous) > 1
                        new_declarations = child.type in DECLARATIONS and previous.type not in DECLARATIONS
                        after_setup = previous.type in DECLARATIONS and child.type not in DECLARATIONS
                        # Keep a compact sequence of related guards together.
                        guard_pair = is_guard(previous) and is_guard(child)
                        documented_step = start < first_row(child)
                        if (documented_step or new_declarations or
                            (after_setup and (declaration_run >= 2 or current_control)) or
                            (not guard_pair and (current_control or prior_control))):
                            if not child.type.startswith("preproc_") and not previous.type.startswith("preproc_"):
                                ensure_gap(start, 1)
                    declaration_run = declaration_run + 1 if child.type in DECLARATIONS else 0
                    previous = child
        for child in node.named_children:
            # A parse error can be caused by an SDK macro; do not make
            # guesses inside the unrecognised construct itself.
            if child.type != "ERROR" and child.type not in {"comment", "preproc_def", "preproc_function_def"}:
                visit(child)

    visit(Parser(LANGUAGE).parse(source).root_node)
    return b"".join(b"\n" * gaps.get(i, 0) + line for i, line in enumerate(lines))
