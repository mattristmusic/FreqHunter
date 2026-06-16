#!/bin/bash
# Linux AppImage Build Script
#
# This script creates a universal Linux AppImage for FreqHunter.
# AppImage is a portable format that bundles all dependencies (within reason)
# and runs on any Linux distro without installation.
#
# Prerequisites:
#   - linuxdeploy (https://github.com/linuxdeploy/linuxdeploy)
#   - linuxdeploy-plugin-appimage (or built appimagetool)
#
# Usage:
#   bash build-appimage.sh
#
# Output:
#   build/FreqHunter_Installers/FreqHunter-0.4.0-x86_64.AppImage

set -euo pipefail

CMAKE_BUILD_DIR="${CMAKE_BUILD_DIR:-$(cd ../../../build && pwd)}"
APPIMAGE_DIR="/tmp/FreqHunter.appimage"
OUTPUT_DIR="${CMAKE_BUILD_DIR}/FreqHunter_Installers"
APPIMAGE_NAME="FreqHunter-0.4.0-x86_64.AppImage"

echo "📦 Building Linux AppImage..."

# Check for linuxdeploy.
if ! command -v linuxdeploy &> /dev/null; then
    echo "❌ linuxdeploy not found. Install from: https://github.com/linuxdeploy/linuxdeploy/releases"
    exit 1
fi

# Clean staging.
rm -rf "${APPIMAGE_DIR}"
mkdir -p "${APPIMAGE_DIR}/AppDir"

# Stage AppDir structure (desktop entry + icon).
mkdir -p "${APPIMAGE_DIR}/AppDir/usr/share/applications"
mkdir -p "${APPIMAGE_DIR}/AppDir/usr/share/icons/hicolor/256x256/apps"

cp "../linux/freqhunter.desktop" "${APPIMAGE_DIR}/AppDir/usr/share/applications/"
# ⚠️ TODO: Add app icon (256x256 PNG) when design is finalized.
# cp "freqhunter-256.png" "${APPIMAGE_DIR}/AppDir/usr/share/icons/hicolor/256x256/apps/"

# Copy plugin artifacts.
echo "📋 Staging plugin artifacts..."
mkdir -p "${APPIMAGE_DIR}/AppDir/usr/lib/freqhunter"
find "${CMAKE_BUILD_DIR}/FreqHunter_artefacts/Release" -type d -name "*.vst3" -exec cp -r {} "${APPIMAGE_DIR}/AppDir/usr/lib/freqhunter/" \;

# Copy documentation.
mkdir -p "${APPIMAGE_DIR}/AppDir/usr/share/doc/freqhunter"
cp "../../README.md" "${APPIMAGE_DIR}/AppDir/usr/share/doc/freqhunter/"

# Create AppRun executable (entry point).
cat > "${APPIMAGE_DIR}/AppDir/AppRun" << 'EOF'
#!/bin/bash
# Simple AppRun: on execution, print plugin info (real implementation would register with DAW).
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="${HERE}/usr/lib:${LD_LIBRARY_PATH:-}"
echo "FreqHunter plugin is installed at: ${HERE}/usr/lib/freqhunter"
EOF
chmod +x "${APPIMAGE_DIR}/AppDir/AppRun"

# Run linuxdeploy to bundle dependencies.
echo "🔗 Bundling dependencies with linuxdeploy..."
linuxdeploy \
    --appdir="${APPIMAGE_DIR}/AppDir" \
    --desktop-file="${APPIMAGE_DIR}/AppDir/usr/share/applications/freqhunter.desktop" \
    --output=appimage \
    --custom-apprun="${APPIMAGE_DIR}/AppDir/AppRun"

# Move AppImage to final location.
mkdir -p "${OUTPUT_DIR}"
if [[ -f "${APPIMAGE_DIR}/"*.AppImage ]]; then
    mv "${APPIMAGE_DIR}/"*.AppImage "${OUTPUT_DIR}/${APPIMAGE_NAME}"
    chmod +x "${OUTPUT_DIR}/${APPIMAGE_NAME}"
    echo "✅ AppImage created: ${OUTPUT_DIR}/${APPIMAGE_NAME}"
else
    echo "❌ AppImage generation failed."
    exit 1
fi

# Cleanup.
rm -rf "${APPIMAGE_DIR}"
echo "✅ Build complete!"
