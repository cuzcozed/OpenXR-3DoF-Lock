# OpenXR 3DoF Lock

Locks the HMD's position in OpenXR while leaving orientation live.
OpenXR / VDXR equivalent of [SteamVR-3DoF-Lock](https://github.com/Yusuf-Demiryurek/SteamVR-3DoF-Lock).

## How it works

OpenXR API layer. Intercepts `xrLocateViews`, `xrLocateSpace`, `xrLocateSpaces` (when the extension is enabled), and `xrEndFrame`. Works with VDXR, SteamVR's OpenXR runtime, Oculus's OpenXR runtime, WMR, Monado.

## Download

Download `OpenXR-3DoF-Lock-win64.zip` from the [Releases](../../releases/latest) page, extract it, and double-click `install.bat`.

## Usage

1. Virtual Desktop Streamer: select VDXR as OpenXR runtime.
2. Start `panel.exe` (install.bat launches it).
3. Start any OpenXR game.
4. Press **Ctrl+Alt+F11** to lock, again to unlock.

## Limitations

- Position only. Orientation stays live.
- Leaning is suppressed while locked (same as SteamVR version).
- OpenXR only. Native Oculus/SteamVR OpenVR apps are not covered.
- Not for anti-cheat-protected online games.

## License

MIT