# WhereAreYouGoing

POEFixer plugin that highlights monsters with world-space rings by rarity.

Defaults:

- normal: off
- magic: off
- rare: on, yellow ring, 80 px size, 5 px width
- unique: on, orange-red ring, 80 px size, 5 px width
- destination lines: off

## Settings

Settings persist to:

```text
Plugins/WhereAreYouGoing/config/settings.json
```

Each rarity has:

- enabled toggle
- ring size
- ring width
- color picker

Performance settings:

- fresh render positions
- scan interval
- max targets
- ring segments

Destination lines use POEFixer actor action destinations first, then pathfinding route nodes. Attack/cast target wins over movement target.

## Build

From repo root:

```powershell
.\scripts\build.ps1 -Plugin WhereAreYouGoing
```

Output:

```text
x64/Release/Plugins/WhereAreYouGoing/WhereAreYouGoing.dll
```

## Development Notes

- SDK headers are vendored at repo root in `sdk/`.
- ImGui sources are vendored at repo root in `imgui/`.
- Rings project from dynamic feet candidates based on terrain height and model bounds.
- Destination lines prefer Actor action destination while ability is active, then fall back to first Pathfinding node.
- Overlay uses cached target scans, low-segment rings, and capped target counts to avoid full entity scans and expensive per-target reads every frame.
- Fresh Render component positions are optional; they track moving enemies better but cost more FPS.

## References

- https://github.com/POEFixer/FixerWiki/wiki/Plugin-Development-Guide
- https://github.com/POEFixer/ExamplePlugin
