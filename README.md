# DuckUSB

**English** | [简体中文](README_zh.md)

[![Build APK](https://github.com/KillaKev/DuckUSB/actions/workflows/build.yml/badge.svg)](https://github.com/KillaKev/DuckUSB/actions/workflows/build.yml)

Apps read USB debugging, wireless debugging and Developer Options as OFF while they stay ON. The "USB debugging enabled" notification is hidden.

| | |
|---|---|
| **Xposed** (`:app`) | APK. Enable in LSPosed, tick the `system` scope, reboot. |
| **Zygisk** (`:zygisk`) | Zip for KernelSU / Magisk plus a manager APK. Flash, reboot. |

## How

One hook in `system_server` on the settings provider's `call` and `query`, rewritten per caller uid. Nothing is injected into the fooled apps. Uids below 10000 and the OS file-transfer components read the truth, so adb, MTP and the Settings toggle keep working.

| | |
|---|---|
| `adb_enabled`, `adb_wifi_enabled`, `development_settings_enabled` | `0` |
| `persist.sys.usb.config` | `mtp` in the property area only; the persisted `adb` survives reboot |
| USB debugging notification | swallowed, boot-time one cancelled |

## Build

```
git submodule update --init --recursive
./gradlew :app:assembleRelease            # Xposed APK
./gradlew :zygisk:zygote:assembleRelease  # Zygisk module zip
./gradlew :zygisk:app:assembleRelease     # Zygisk manager APK
```

JDK 21; Zygisk needs NDK 29 and CMake 3.31.6. Unsigned without signing material.

## Releases

Tags `xposed-vX.Y.Z` and `zygisk-vX.Y.Z` publish each variant independently.

## Fork notes

This fork (`KillaKev/DuckUSB`) tracks [Bouteillepleine/DuckUSB](https://github.com/Bouteillepleine/DuckUSB) and signs builds with its own key, not upstream's. Two fork-only commits make that work; keep both when rebasing onto upstream.

| | |
|---|---|
| `common/.../Config.kt` `MANAGER_CERT_SHA256` | Pinned to this fork's signing cert (`c43d3eb3…1e92`). The module only answers a manager signed with the pinned cert. With upstream's pin a fork build loads its hook fine but ignores its own manager, which then shows **"Reboot needed"** forever, and logcat shows `SettingsProvider: call() with invalid method: duckusb_get_service`. Rebooting does not help. |
| `.github/workflows/build.yml` | A missing `DUCKUSB_LEGACY_KEYSTORE_BASE64` is a warning, not an error. The legacy key only exists to carry upstream's key-rotation lineage, which a fork does not have. |

If the fork's signing key ever changes, re-pin: take the SHA-256 of the signing certificate in the built manager APK (`apksigner verify --print-certs DuckUSB-zygisk-manager.apk`) and put it in `MANAGER_CERT_SHA256`. Fork builds will not update over upstream-signed installs; uninstall those first.

The module's description line in the root manager ("✅ Active") only reflects `config.json`. Whether the hook is actually live is what the manager app shows.

## License

GPL-3.0 © XxxY
