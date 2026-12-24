"""Regression fixtures for the tablet-friendly style pass."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from review_spacing import add_review_spacing


class ReviewSpacing(unittest.TestCase):
    def apply(self, text):
        data = text.encode()
        result = add_review_spacing(data)
        self.assertEqual(add_review_spacing(result), result)
        self.assertEqual([x for x in data.splitlines() if x.strip()],
                         [x for x in result.splitlines() if x.strip()])
        return result.decode()

    def test_function_and_logic_phases(self):
        before = '''void storage() {
    const int used = read();
    const int capacity = size();
    char text[64];
    if ( capacity > 0 )
        format( text, used );
    else
        unavailable( text );
    if ( used < 0 )
        unknown( text );
    render( text );
}
void power() {
    render();
}
'''
        expected = before.replace('char text[64];\n', 'char text[64];\n\n').replace(
            'unavailable( text );\n', 'unavailable( text );\n\n').replace(
            'unknown( text );\n', 'unknown( text );\n\n').replace('}\nvoid power()', '}\n\nvoid power()')
        self.assertEqual(self.apply(before), expected)

    def test_double_gap_between_separate_responsibilities(self):
        before = '''void storage() {
    const int used = read();
    const int capacity = size();
    const int remainder = capacity - used;
    if ( used < 0 )
        unknown();
    render( remainder );
}
// Retained screen layout.
struct Scene {
    int key;
};
'''
        self.assertIn('}\n\n\n// Retained screen layout.', self.apply(before))
        manual = 'void x() {\n    a();\n}\n\n\nvoid y() {\n    b();\n}\n'
        self.assertEqual(self.apply(manual), manual)

    def test_comments_and_guards_stick_together(self):
        before = '''int f() {
    if ( !ready ) return 0;
    if ( !valid ) return 0;
    // Fetch the data for the next stage.
    int a = read();
    int b = size();
    // Calculate the result.
    return a + b;
}
'''
        result = self.apply(before)
        self.assertIn('return 0;\n    if ( !valid )', result)
        self.assertIn('\n\n    // Fetch the data for the next stage.\n    int a', result)
        self.assertIn('\n\n    // Calculate the result.\n    return', result)

    def test_raw_strings_macros_and_art_are_not_touched(self):
        before = '''#define WORK(x) \\
    do { \\
        use(x); \\
        finish(); \\
    } while (0)
const char* mask = R"MASK(first
second
third)MASK";
// clang-format off
void data_a() {
    int a = 1;
    int b = 2;
    print(a,b);
}
void data_b() {
    use();
}
// clang-format on
'''
        self.assertEqual(self.apply(before), before)

    def test_compact_helpers_remain_compact(self):
        before = 'int f() {\n    int a = 1;\n    return a;\n}\n'
        self.assertEqual(self.apply(before), before)


if __name__ == '__main__':
    unittest.main()
