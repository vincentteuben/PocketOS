#!/usr/bin/env python3
"""Regression tests for the project's workflow formatting policy."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_ci_policy import check, PUBLISH_GATE


SAMPLE = """name: example
permissions:
  contents: read
jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@1111111111111111111111111111111111111111
        with:
          persist-credentials: false
"""


class PolicyTests(unittest.TestCase):
    def test_pinned_read_only(self):
        self.assertEqual(check("example.yml", SAMPLE), [])

    def test_permission_and_pin(self):
        self.assertTrue(check("example.yml", SAMPLE.replace("contents: read", "contents: write")))
        self.assertTrue(check("example.yml", SAMPLE.replace("1" * 40, "v4")))
        self.assertTrue(check("example.yml", SAMPLE.replace("persist-credentials: false", "persist-credentials: true")))
        self.assertTrue(check("example.yml", SAMPLE.replace("          persist-credentials: false\n", "")))

    def test_publish_exception_is_narrow(self):
        publish = f"""  publish:
    {PUBLISH_GATE}
    permissions:
      pages: write
      id-token: write
    runs-on: ubuntu-latest
"""
        self.assertEqual(check("interactive-web.yml", SAMPLE + publish), [])
        self.assertTrue(check("other.yml", SAMPLE + publish))
        self.assertTrue(check("interactive-web.yml", SAMPLE + publish.replace(f"    {PUBLISH_GATE}\n", "")))
        self.assertTrue(check("interactive-web.yml", SAMPLE + publish.replace("id-token: write", "id-token: write\n      contents: write")))


if __name__ == "__main__":
    unittest.main()
