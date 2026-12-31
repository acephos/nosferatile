# humours: Windows settings

    build\humours.exe [overview | sound | display | power | network | wifi | bluetooth | personalization | apps | proxy | security | update | bar | updater | ms-settings:<page> | --nightlight]

Native 14-page Windows Settings replacement with live sidebar search, Core Audio, Display modes with 15-second auto-revert, Power & Storage, Network, Wi-Fi (read-only, zero password access), Bluetooth, Personalization, Installed Apps, Proxy & VPN, Security, Windows Update, Bar Options, and Suite Updater. Comes in 15 languages and follows `visage.Flesh` + `WinRustStyleChanged`.

## What it does

- **Overview & Sidebar Search:** Device name, CPU, Windows edition, OS build + UBR, RAM, master volume, power plan, and live case-insensitive search filtering sidebar pages and Installed Apps.
- **Sound:** Master volume (+/-10%), mute toggle, and live active output/input Core Audio endpoint enumeration (`IMMDeviceEnumerator`).
- **Display:** Attached displays (resolution, refresh rate, bit depth), supported display modes sorted highest-resolution/Hz first (`EnumDisplaySettingsW`), live mode switching (`ChangeDisplaySettingsExW`) wired directly to the 15-second auto-revert timer (`DisplayRevertPlan`) unless confirmed, and Night Light warm gamma ramp (`SetDeviceGammaRamp`).
- **Power & Storage:** Active power plan cycling (`PowerGetActiveScheme`/`PowerSetActiveScheme`), AC/battery status, and logical drive usage.
- **Network:** Real hardware adapters (`GetAdaptersAddresses`) showing connection state, IPv4, DNS server, and link speed (Mbps).
- **Wi-Fi:** Loads `wlanapi.dll` dynamically to show wireless adapters, visible SSIDs, signal quality %, security status, and saved-profile connect/disconnect (`WlanConnect`/`WlanDisconnect`). **Never reads, logs, displays, or tests Wi-Fi passwords.**
- **Bluetooth:** Loads `BluetoothAPIs.dll` dynamically to list Bluetooth radio state and paired/connected devices.
- **Personalization & Wallpaper:** Active dark/light appearance, current desktop wallpaper (`SPI_GETDESKWALLPAPER`), native wallpaper picker (`GetOpenFileNameW` + `SPI_SETDESKWALLPAPER`), `philtre.exe` launcher, and `ms-settings:personalization`.
- **Installed Apps:** Reads both `HKLM` and `HKCU` `Uninstall` registry keys (`DisplayName`, `DisplayVersion`, `UninstallString`), searchable via sidebar search, with click-to-launch uninstaller support.
- **Proxy & VPN:** Reads WinINET proxy settings (`ProxyEnable`, `ProxyServer`, `AutoConfigURL`), clickable `ProxyEnable` toggle (`RegSetValueExW` + `InternetSetOptionW`), and RAS phonebook presence (`rasphone.pbk`).
- **Security:** Reads Windows Defender real-time protection, Firewall profiles (`Domain`, `Private`, `Public`), and UAC (`EnableLUA`).
- **Windows Update:** Shows feature version, last successful update time, active hours, and opens Windows' own `ms-settings:windowsupdate`.
- **Bar Options & Updater:** Reads shared `%ProgramData%\WinRust` settings (`style.txt`, `corners.txt`, `lang.txt`), launches `philtre.exe` / `sigil.exe`, and checks `transfusion.exe` availability.
- **Windows-owned pages:** Every page includes a `Windows Settings` button launching Windows' corresponding `ms-settings:` URI.

## Measured

5 runs on a Ryzen 5 5600H via `build\medium.exe -asis` on isolated settings:

| Metric | Measured |
|---|---:|
| Binary size (`--opt s --lto full`, icon + 15 languages) | **128,512 B** |
| Window up (Overview / Display) | **24.9 ms / 20.5 ms** |
| Private memory (`Veil` hardware DDB) | **2.2 MB** (2,244 KB), 152 handles |

## Tested

3 automated test suites (`blood test apps\humours`):
- All 14 CLI and `ms-settings:` URI routes.
- Pure 15-second display auto-revert countdown & confirm cancellation, volume clamping `[0..100]` & mute toggle plan, power plan cycle, and case-insensitive search.
- All 14 live Windows readers executed against real system state without mutating any host setting or touching Wi-Fi credentials.

## Notes

- Bluetooth pairing wizard and full Windows Update installation delegate to Windows' own `ms-settings:` pages.
- Some non-English translations were generated automatically and have not been human-reviewed.
