# POEFixer Plugins

Personal plugin pack for POEFixer.

## Plugins

### WhereAreYouGoing

Highlights monsters with configurable world-space rings. By default it shows rare and unique monsters only.

Output DLL:

```text
x64/Release/Plugins/WhereAreYouGoing/WhereAreYouGoing.dll
```

Plugin details and technical notes live in:

```text
plugins/WhereAreYouGoing/README.md
```

### UiInspector

Developer helper for dumping POEFixer UI trees to JSON.

Build output:

```text
x64/Release/Plugins/UiInspector/UiInspector.dll
```

Plugin details live in:

```text
plugins/UiInspector/README.md
```

### InventoryInspector

Developer helper for dumping POEFixer inventory service data to JSON.

Build output:

```text
x64/Release/Plugins/InventoryInspector/InventoryInspector.dll
```

Plugin details live in:

```text
plugins/InventoryInspector/README.md
```

## Building

Requirements:

- Visual Studio 2022 or Build Tools 2022
- Windows SDK

Build all plugins:

```powershell
.\scripts\build.ps1
```

Build one plugin:

```powershell
.\scripts\build.ps1 -Plugin WhereAreYouGoing
```

Or open `POEFixerPlugins.sln` in Visual Studio and build the plugin project you want.

## Installing

Copy the built plugin folder into POEFixer's plugin directory.

Example:

```text
x64/Release/Plugins/WhereAreYouGoing/
```

goes to:

```text
<POEFixerHost>/Plugins/WhereAreYouGoing/
```

POEFixer expects:

```text
<POEFixerHost>/Plugins/<PluginName>/<PluginName>.dll
```
