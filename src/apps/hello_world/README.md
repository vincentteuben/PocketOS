# Hello World app

This directory owns the complete built-in Hello World app:

- `hello_world.cpp` contains its implementation;
- `settings.h` contains its catalogue metadata;
- `build.sh` builds it through PocketOS's lightweight host target.

Targets enable it with `#define POCKET_OS_APP_HELLO 1` in their
`pocket_os_settings.h`. No application code belongs in that global setting.

Run `sh src/apps/hello_world/build.sh` from anywhere in the repository.
