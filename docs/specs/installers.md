# Installer Building & Distribution

## Overview

FreqHunter uses **OS-native installers** for each platform:
- **Windows**: NSIS `.exe` installer + portable `.zip`
- **macOS**: DMG disk image (code-signed, notarized)
- **Linux**: AppImage (portable, distro-agnostic) + optional `.deb` package

All installers are built from the same CMake-based build tree and staged into `build/FreqHunter_Installers/`.

## Architecture

### Build Pipeline

```
app/CMakeLists.txt (main JUCE plugin build)
    ↓
app/packaging/CMakeLists.txt (installer configuration via CPack)
    ↓
Platform-specific build scripts:
  - windows/FreqHunter.nsi (NSIS configuration)
  - macos/build-dmg.sh (DMake wrapper + code-signing)
  - linux/build-appimage.sh (linuxdeploy wrapper)
    ↓
build/FreqHunter_Installers/
  ├── FreqHunter-0.4.0-win64.exe (Windows NSIS installer)
  ├── FreqHunter-0.4.0-win64.zip (Windows portable)
  ├── FreqHunter-0.4.0.dmg (macOS DMG)
  ├── FreqHunter-0.4.0-x86_64.AppImage (Linux AppImage)
  └── FreqHunter-0.4.0-amd64.deb (Linux Debian package)
```

### What Gets Installed

Each installer bundles:
- **Plugin formats**: VST3, AU (macOS), AAX (Windows/macOS), Standalone (for testing)
- **Documentation**: README.md, licensing info (TODO)
- **License file**: empty placeholder (will be signed at purchase time)

### File Paths (After Installation)

| OS | Format | Install Path |
| --- | --- | --- |
| **Windows** | VST3 | `C:\Program Files\Common Files\VST3\FreqHunter.vst3\` |
| **Windows** | AAX | `C:\Program Files\Common Files\Avid\Audio Plug-Ins\FreqHunter.aaxplugin\` |
| **macOS** | VST3 | `~/Library/Audio/Plug-Ins/VST3/FreqHunter.vst3/` |
| **macOS** | AU | `~/Library/Audio/Plug-Ins/Components/FreqHunter.component/` |
| **macOS** | AAX | `~/Library/Application Support/Avid/Audio Plug-Ins/FreqHunter.aaxplugin/` |
| **Linux** | VST3 | `~/.vst3/FreqHunter.vst3/` (AppImage extracts on-demand) |

*Note: Most installers copy to per-user folders; some DAWs (Studio One, Pro Tools) require admin installation to `Program Files` / `/usr/local`.*

---

## Building Installers Locally

### Prerequisites

#### Windows
- **NSIS** (Nullsoft Scriptable Install System): [download](https://nsis.sourceforge.io/)
- **CMake** ≥ 3.22
- **Visual Studio** or **Clang-CL** (for plugin build)

#### macOS
- **Xcode Command Line Tools** (includes `hdiutil`, `codesign`, `notarytool`)
- **CMake** ≥ 3.22
- (Optional) **Apple Developer Account** for code-signing and notarization

#### Linux
- **CMake** ≥ 3.22
- **linuxdeploy**: `sudo apt install linuxdeploy` (Debian/Ubuntu) or [build from source](https://github.com/linuxdeploy/linuxdeploy)
- **WebKitGTK dev libraries**: `libwebkit2gtk-4.1-dev libgtk-3-dev` (for plugin build)

### Build Steps (All Platforms)

```bash
cd app

# 1. Configure the CMake build tree (fetches JUCE).
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Build the plugin artifacts (VST3, AU, AAX, Standalone).
cmake --build build

# 3. Run tests to verify plugin correctness.
ctest --test-dir build

# 4. Build installers (platform-specific).
# On Windows:
cd build && cpack -C Release -G NSIS && cpack -C Release -G ZIP

# On macOS:
cd ../packaging/macos && bash build-dmg.sh

# On Linux:
cd ../packaging/linux && bash build-appimage.sh
```

### Installer Output

All generated installers appear in:

```
build/FreqHunter_Installers/
```

Artifacts are named with the version from `CMakeLists.txt`:

```
FreqHunter-0.4.0-win64.exe   # Windows NSIS
FreqHunter-0.4.0-win64.zip   # Windows portable (no install required)
FreqHunter-0.4.0.dmg         # macOS
FreqHunter-0.4.0-x86_64.AppImage  # Linux
FreqHunter-0.4.0-amd64.deb   # Linux Debian
```

---

## Code-Signing & Notarization

### macOS Code-Signing

Before notarization, binaries must be code-signed with a valid Apple certificate.

```bash
export CODESIGN_IDENTITY="Developer ID Application: Your Name (ABC123DEF)"
cd packaging/macos && bash build-dmg.sh
```

The script will sign all dylibs and plugin bundles automatically.

**Verify signing:**
```bash
codesign -dv build/FreqHunter_Installers/FreqHunter-0.4.0.dmg
```

### macOS Notarization (Post-Build)

Notarization is required for distribution outside the Mac App Store. It verifies the binary is safe and not malware-signed.

```bash
cd packaging/macos

# Submit the DMG for notarization.
xcrun notarytool submit build/FreqHunter_Installers/FreqHunter-0.4.0.dmg \
    --apple-id your-apple-id@example.com \
    --password your-app-password \
    --team-id ABC123DEF456

# Check status (returns the ID above):
xcrun notarytool info <submission-id> \
    --apple-id your-apple-id@example.com \
    --password your-app-password

# Once approved, staple the notarization ticket to the DMG.
xcrun stapler staple build/FreqHunter_Installers/FreqHunter-0.4.0.dmg
```

For **automated notarization** in CI, use an **App-Specific Password** (not your Apple ID password). See [Apple's docs](https://support.apple.com/en-us/HT201371).

### Windows Code-Signing

Windows code-signing (Authenticode) is optional but recommended for Windows Defender SmartScreen bypass and trust signals.

**Using signtool (Windows SDK):**

```cmd
cd build\FreqHunter_Installers
signtool.exe sign /f "path\to\cert.pfx" /p <password> /t http://timestamp.digicert.com FreqHunter-0.4.0-win64.exe
```

**Using osslsigncode (cross-platform):**

```bash
osslsigncode sign -pkcs12 cert.pfx -pass <password> -t http://timestamp.digicert.com \
    -in FreqHunter-0.4.0-win64.exe -out FreqHunter-0.4.0-win64-signed.exe
```

---

## Distribution & Download Links

### Hosting

Installers should be hosted on a **CDN** (CloudFront, Fastly) or **object storage** (S3) for fast, global downloads. Example structure:

```
https://downloads.freqhunter.com/
  ├── releases/
  │   ├── 0.4.0/
  │   │   ├── FreqHunter-0.4.0-win64.exe
  │   │   ├── FreqHunter-0.4.0-win64.zip
  │   │   ├── FreqHunter-0.4.0.dmg
  │   │   ├── FreqHunter-0.4.0-x86_64.AppImage
  │   │   └── CHECKSUMS.txt
  │   └── latest/  (symlink to latest stable)
  └── checksums/
      └── FreqHunter-0.4.0.sha256
```

### Website Integration

The download buttons on `site/index.html` (lines 424–426) currently point to `#compete` (placeholder).

#### At Release Time

Replace the download links with actual CDN URLs:

```html
<!-- Before (placeholder) -->
<a class="bigbtn ghost" href="#compete" data-cta="download">⬇ Download — Locked</a>

<!-- After (at launch) -->
<a class="bigbtn ghost" href="https://downloads.freqhunter.com/releases/latest/FreqHunter-latest-win64.exe" 
   data-cta="download-win" download>⬇ Download — Windows</a>
<a class="bigbtn ghost" href="https://downloads.freqhunter.com/releases/latest/FreqHunter-latest.dmg" 
   data-cta="download-mac" download>⬇ Download — macOS</a>
<!-- etc. -->
```

Or use a **download page** (e.g., `/downloads`) with platform detection and multiple mirrors.

### Checksum Verification

Generate SHA256 checksums for each installer:

```bash
cd build/FreqHunter_Installers
sha256sum * > CHECKSUMS.txt

# Upload CHECKSUMS.txt alongside installers.
```

Users can verify:
```bash
sha256sum -c CHECKSUMS.txt
```

---

## Continuous Integration (CI) Build Checklist

*Not implemented yet; post-launch consideration.*

### GitHub Actions Workflow (Draft)

```yaml
name: Build Installers

on:
  push:
    tags: ['v*']

jobs:
  windows:
    runs-on: windows-latest
    steps:
      - uses: actions/checkout@v3
      - name: Build plugin
        run: |
          cd app
          cmake -B build -DCMAKE_BUILD_TYPE=Release
          cmake --build build
      - name: Build installers
        run: |
          cd build
          cpack -C Release -G NSIS
          cpack -C Release -G ZIP
      - name: Upload artifacts
        uses: actions/upload-artifact@v3
        with:
          name: windows-installers
          path: build/FreqHunter_Installers/

  macos:
    runs-on: macos-latest
    steps:
      - uses: actions/checkout@v3
      - name: Build plugin
        run: |
          cd app
          cmake -B build -DCMAKE_BUILD_TYPE=Release
          cmake --build build
      - name: Build DMG
        env:
          CODESIGN_IDENTITY: ${{ secrets.MACOS_CODESIGN_IDENTITY }}
        run: |
          cd app/packaging/macos
          bash build-dmg.sh
      - name: Notarize DMG
        env:
          APPLE_ID: ${{ secrets.APPLE_ID }}
          APP_PASSWORD: ${{ secrets.APPLE_APP_PASSWORD }}
          TEAM_ID: ${{ secrets.APPLE_TEAM_ID }}
        run: |
          # Notarization step here
      - name: Upload artifacts
        uses: actions/upload-artifact@v3
        with:
          name: macos-installers
          path: build/FreqHunter_Installers/

  linux:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Install deps
        run: |
          sudo apt-get update
          sudo apt-get install -y linuxdeploy libwebkit2gtk-4.1-dev libgtk-3-dev
      - name: Build plugin
        run: |
          cd app
          cmake -B build -DCMAKE_BUILD_TYPE=Release
          cmake --build build
      - name: Build AppImage
        run: |
          cd app/packaging/linux
          bash build-appimage.sh
      - name: Upload artifacts
        uses: actions/upload-artifact@v3
        with:
          name: linux-installers
          path: build/FreqHunter_Installers/
```

---

## Troubleshooting

### Windows NSIS Installer Not Found

Ensure NSIS is in your `PATH`:

```cmd
# Test:
nsis.exe --version

# If not found, add to PATH:
setx PATH "%PATH%;C:\Program Files (x86)\NSIS"
```

### macOS DMG Build Fails

- Check `hdiutil` is available: `which hdiutil`
- Ensure Xcode Command Line Tools are installed: `xcode-select --install`
- Verify staging directory has write permissions: `ls -la /tmp/FreqHunter.dmg.staging`

### Linux AppImage Missing Dependencies

If the AppImage crashes on a different distro:
1. Install **glibc ≥ 2.29** on the target system
2. Check WebKitGTK version compatibility
3. Build on the oldest supported Ubuntu LTS (18.04 or 20.04)

### Codesign "File is not a Mach-O file" Error

This usually means the architecture doesn't match the certificate. Verify:
```bash
file build/FreqHunter_artefacts/Release/VST3/FreqHunter.vst3/Contents/MacOS/FreqHunter
```

Should output `Mach-O 64-bit dynamically linked shared library arm64` (or `x86_64`).

---

## Future Enhancements

- **Auto-updater**: Delta patches (OTA updates without full re-download)
- **Package managers**: Homebrew (macOS), Scoop (Windows), Flatpak (Linux)
- **MSI (Windows)**: WiX Toolset alternative to NSIS (better enterprise compatibility)
- **Disk image branding**: Custom DMG background + icon layout (macOS)
- **Crash reporter**: Automatic bug report submission on plugin crash
