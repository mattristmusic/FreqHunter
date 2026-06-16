#!/bin/bash
# macOS DMG Build Script
#
# This script creates a professional DMG (Disk Image) installer for FreqHunter.
# It stages the plugin artifacts, applies code-signing, and optionally notarizes.
#
# Usage:
#   bash build-dmg.sh [--sign <codesign-identity>] [--notarize <apple-id> <password>]
#
# Environment:
#   CMAKE_BUILD_DIR  — path to the CMake build tree (default: ../../../build)
#   CODESIGN_IDENTITY — macOS code-signing certificate identity (e.g., "Developer ID Application: ...")
#
# Example:
#   CODESIGN_IDENTITY="Developer ID Application: Example (ABC123)" bash build-dmg.sh --notarize user@apple.com <app-password>

set -euo pipefail

CMAKE_BUILD_DIR="${CMAKE_BUILD_DIR:-$(cd ../../../build && pwd)}"
DMG_NAME="FreqHunter-0.4.0.dmg"
VOLUME_NAME="FreqHunter"
STAGING_DIR="/tmp/FreqHunter.dmg.staging"
FINAL_DMG="${CMAKE_BUILD_DIR}/FreqHunter_Installers/${DMG_NAME}"

echo "📦 Building macOS DMG installer..."

# Clean staging.
rm -rf "${STAGING_DIR}"
mkdir -p "${STAGING_DIR}"

# Copy plugin artifacts (VST3, AU, AAX, Standalone).
echo "📋 Staging plugin artifacts..."
find "${CMAKE_BUILD_DIR}/FreqHunter_artefacts/Release" -type d \( -name "*.vst3" -o -name "*.component" -o -name "*.aaxplugin" -o -name "*Standalone*" \) -exec cp -r {} "${STAGING_DIR}/" \;

# Copy documentation.
cp "../../README.md" "${STAGING_DIR}/"
cp "../../JUCE8_AUDIT.md" "${STAGING_DIR}/"

# Code-sign all binaries if CODESIGN_IDENTITY is set.
if [[ -n "${CODESIGN_IDENTITY:-}" ]]; then
    echo "🔐 Code-signing binaries..."
    find "${STAGING_DIR}" -type f \( -name "*.dylib" -o -executable -perm +111 \) | while read -r bin; do
        codesign --force --deep --sign "${CODESIGN_IDENTITY}" "$bin" || echo "⚠️  Failed to sign $bin (may not be a macOS binary)."
    done
    # Sign plugin bundles last (after their contents).
    find "${STAGING_DIR}" -type d \( -name "*.vst3" -o -name "*.component" -o -name "*.aaxplugin" \) | while read -r plugin; do
        codesign --force --deep --sign "${CODESIGN_IDENTITY}" "$plugin"
        echo "✓ Signed $plugin"
    done
fi

# Create DMG using hdiutil.
echo "💿 Creating DMG image..."
mkdir -p "$(dirname "$FINAL_DMG")"
hdiutil create -volname "${VOLUME_NAME}" -srcfolder "${STAGING_DIR}" -ov -format UDZO "${FINAL_DMG}"

echo "✅ DMG created: ${FINAL_DMG}"

# Notarization (optional, requires Apple Developer account).
if [[ "${1:-}" == "--notarize" ]]; then
    if [[ -z "${2:-}" ]] || [[ -z "${3:-}" ]]; then
        echo "❌ --notarize requires: <apple-id> <app-password>"
        exit 1
    fi

    APPLE_ID="$2"
    APP_PASSWORD="$3"

    echo "📤 Notarizing DMG (this may take a few minutes)..."
    xcrun notarytool submit "${FINAL_DMG}" \
        --apple-id "${APPLE_ID}" \
        --password "${APP_PASSWORD}" \
        --team-id "YOUR_TEAM_ID"  # Replace with your Team ID from Apple Developer.

    echo "✅ Notarization complete."
fi

# Cleanup.
rm -rf "${STAGING_DIR}"
echo "✅ Build complete!"
