# InventoryInspector

Developer plugin for dumping POEFixer inventory service data.

Use it to check whether a game panel is exposed as an inventory or synthetic inventory, similar to Ritual Favours.

## Build

From repo root:

```powershell
.\scripts\build.ps1 -Plugin InventoryInspector
```

Output:

```text
x64/Release/Plugins/InventoryInspector/InventoryInspector.dll
```

## Usage

1. Load `InventoryInspector` in POEFixer.
2. Open the target game UI panel.
3. Keep `Scan inventory id` at `-1` to scan all known inventories.
4. Click `Scan & Dump`.

Output:

```text
Plugins/InventoryInspector/config/inventory_dump.json
```

Useful checks:

- `inventoryCount`
- `itemCount`
- `namedItemCount`
- inventories with `grid.valid = true`
- items with non-empty `baseTypeName`, `uniqueName`, `path`, or fallback `readBaseTypeName`

If the target panel is not represented as inventory data, the dump will not show its reward choices as named items.
