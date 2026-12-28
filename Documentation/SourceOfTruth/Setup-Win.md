# Project setup (Windows)

## Requirements

| Tool | Version | Notes |
|---|---|---|
| Unreal Engine | 5.9 | |
| Visual Studio or Build Tools 2026 | 18.x | Visual Studio 2022 works only from 17.14 |
| MSVC compiler | **14.50**, 14.50.35723 or later | See below |
| Windows SDK | 10.0.26100 | 10.0.22621 is the minimum |
| .NET Framework SDK | 4.8 | |
| Git LFS | any recent | Run `git lfs install` once before cloning |

This is a C++ project, so Unreal must compile it before the editor can open it.

**Compiler version.** Unreal 5.9 refuses MSVC 14.51, because a compiler bug causes memory corruption. Visual Studio 2026 18.10 installs 14.51 by default, so 14.50 has to be added separately. Both can be installed together, and Unreal picks 14.50 by itself. The full list of allowed and banned versions is in the engine folder, in `Engine/Config/Windows/Windows_SDK.json`.

To add 14.50, open Visual Studio Installer, choose **Modify → Individual components**, and select **MSVC Build Tools v14.50 for x64/x86** and the matching **ATL**. For Build Tools 2026, this command does the same:

```powershell
Start-Process "C:\Program Files (x86)\Microsoft Visual Studio\Installer\setup.exe" -Verb RunAs -Wait -ArgumentList 'modify --installPath "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools" --add Microsoft.VisualStudio.Component.VC.14.50.18.0.x86.x64 --add Microsoft.VisualStudio.Component.VC.14.50.18.0.ATL --passive --norestart'
```

## Open the project

Open `SuperFlight.uproject`. If Unreal offers to rebuild missing modules, accept.

The first launch compiles shaders and can take several minutes on the splash screen. Later launches are faster.

To create the Visual Studio solution, right-click `SuperFlight.uproject` and choose **Generate Visual Studio project files**.

## Build from the command line

Close the editor first. Run from the repo root, and replace `D:\UE\UE_5.9` with your engine folder:

```powershell
& 'D:\UE\UE_5.9\Engine\Build\BatchFiles\Build.bat' SuperFlightEditor Win64 Development "-Project=$PWD\SuperFlight.uproject" -WaitMutex
```

## If the project does not open

Read the logs in this order:

1. `%LOCALAPPDATA%\UnrealBuildTool\Log.txt`: compiler and build problems.
2. `Saved\Logs\SuperFlight.log`: editor startup problems.

| Message | Fix |
|---|---|
| `UnrealBuildTool has banned the MSVC 14.51...` | Install MSVC 14.50, as described above |
| `Unable to build while Live Coding is active` | Close the editor, or press `Ctrl+Alt+F11` in it to compile there |
| `Visual Studio is installed, but is out of date...` | Install MSVC 14.50, or update Visual Studio 2022 to 17.14 or later |
