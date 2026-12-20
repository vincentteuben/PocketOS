# PocketOS scripts

PocketOS scripts are plain REPL commands separated by newlines. They use `#`
comments, quoted strings and RGB/RGB565 colors. The interactive REPL and script
runner intentionally share one parser, so every command can be tested before it
is moved into a script.

```text
# Draw through Core Graphics and PocketGUI.
gfx clear #001018
gfx line 0 0 63 63 #ffffff
gui label 8 8 small #ffffff "Hello"
```

- `video_smoke.pos` renders a representative PocketOS panel.
- `acceptance_video.pos` stays inside 64x64 so every display profile can run it.
- `system_smoke.pos` exercises Core, app and service controls without drawing.

Scripts execute without allocation and stop at the first invalid command.
