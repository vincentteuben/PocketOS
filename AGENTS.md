# PocketOS RC4 ESP-IDF qualification branch

This branch is explicitly authorized by the maintainer to qualify the standalone
RC4 source archive. It is not a main merge candidate; preserve main, historical
RC4 archive and native contracts. No RAITH/Arduino runtime. Do not mix the
current main source baseline with this archive. Host changes require host
regression tests; IDF changes require actual matrix CI. Record physical tests
as not run until the owner supplies evidence. Never fabricate firmware PASS,
target benchmark results or acceptance. Maintain the archive's existing docs
layout in this isolated branch. See TEST_TAB5.md.
