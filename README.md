# WhereAreYouGoing for POEFixer

POEFixer plugin that highlights monsters with world-space rings by rarity.

Defaults:

- normal: off
- magic: off
- rare: on, yellow ring, 80 px size, 5 px width
- unique: on, orange-red ring, 80 px size, 5 px width
- movement prediction lines: off

## Requirements

- Visual Studio 2022 or Build Tools 2022
- Windows SDK
- POEFixer host with plugin support

## Build

From this repo:

```powershell
.\scripts\build.ps1
```

Or open `WhereAreYouGoing.sln` in Visual Studio and build `x64 Release`.

The project outputs to:

```text
x64/Release/Plugins/WhereAreYouGoing/WhereAreYouGoing.dll
```

Copy or point this folder into the POEFixer host plugin directory as needed:

```text
<POEFixerHost>\Plugins\WhereAreYouGoing\WhereAreYouGoing.dll
```

## Development Notes

- SDK headers are vendored from `POEFixer/ExamplePlugin` in `sdk/`.
- ImGui sources are vendored from `POEFixer/ExamplePlugin` in `imgui/`.
- Settings persist to `Plugins/WhereAreYouGoing/config/settings.json`.
- Each rarity has its own enabled toggle, size, width, and color picker.
- Rings project from dynamic feet candidates based on terrain height and model bounds.
- Movement lines are estimated from observed position deltas; current SDK does not expose actual monster attack/move targets.
- Overlay uses cached target scans, low-segment rings, and capped target counts to avoid full entity scans and expensive per-target reads every frame.
- Fresh Render component positions are optional in settings; they track moving enemies better but cost more FPS.
- The wiki says the host scans `Plugins/<PluginName>/<PluginName>.dll`. If the host does not unload DLLs on disable, rebuilds may require host restart.
- Target/movement line drawing is intentionally out of scope for this first version.

## References

- https://github.com/POEFixer/FixerWiki/wiki/Plugin-Development-Guide
- https://github.com/POEFixer/ExamplePlugin
