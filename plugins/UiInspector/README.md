# UiInspector

Developer plugin for dumping POEFixer UI trees.

Use it when the built-in debug panel can find a parent UI element, but child inspection is too shallow or too manual.

## Build

From repo root:

```powershell
.\scripts\build.ps1 -Plugin UiInspector
```

Output:

```text
x64/Release/Plugins/UiInspector/UiInspector.dll
```

## Usage

1. Load `UiInspector` in POEFixer.
2. Open the target game UI panel.
3. In POEFixer debug UI, copy the parent UI element address.
4. Paste it into UiInspector settings.
5. Click `Dump Subtree`.

Output files:

```text
Plugins/UiInspector/config/ui_dump.json
Plugins/UiInspector/config/ui_hits.json
```

Search uses case-insensitive substring matching against SDK-exposed `text` and `stringId`.

Leave search empty to copy every dumped node into `ui_hits.json`. The status line and JSON include `nonEmptyTextCount` and `nonEmptyStringIdCount`, which are useful for checking whether the SDK exposes any readable UI labels in the current panel.
