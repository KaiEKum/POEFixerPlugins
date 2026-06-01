# DevProbe for POEFixer

Small POEFixer plugin development baseline.

`DevProbe` is a native C++ DLL plugin. It logs lifecycle events and writes a live JSON snapshot to:

```text
Plugins/DevProbe/config/dev_state.json
```

This gives Codex and humans a cheap cooperation loop: run POEFixer, enable the plugin, then inspect the JSON/log output while iterating.

## Requirements

- Visual Studio 2022 or Build Tools 2022
- Windows SDK
- POEFixer host with plugin support

## Build

From this repo:

```powershell
.\scripts\build.ps1
```

Or open `DevProbe.sln` in Visual Studio and build `x64 Release`.

The project outputs to:

```text
x64/Release/Plugins/DevProbe/DevProbe.dll
```

Copy or point this folder into the POEFixer host plugin directory as needed:

```text
<POEFixerHost>\Plugins\DevProbe\DevProbe.dll
```

## Development Notes

- SDK headers are vendored from `POEFixer/ExamplePlugin` in `sdk/`.
- First iteration has no plugin-side ImGui dependency. It only uses host services and filesystem output.
- The wiki says the host scans `Plugins/<PluginName>/<PluginName>.dll`. If the host does not unload DLLs on disable, rebuilds may require host restart.
- Next useful step: test whether disable/re-enable releases the DLL. If not, add host-side shadow-copy or reload support.

## References

- https://github.com/POEFixer/FixerWiki/wiki/Plugin-Development-Guide
- https://github.com/POEFixer/ExamplePlugin
