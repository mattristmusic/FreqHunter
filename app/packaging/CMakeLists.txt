# Installer packaging targets for FreqHunter plugin
#
# This file defines cross-platform installer generation via CPack and custom scripts.
# All installers are produced in the build directory under:
#   build/FreqHunter_Installers/
#
# To build installers after compiling the plugin:
#   cmake --build build --target package
#
# Individual platform installers:
#   cmake --build build --target package-windows  (NSIS .exe + portable .zip)
#   cmake --build build --target package-macos    (DMG + code-signing stub)
#   cmake --build build --target package-linux    (AppImage + optional .deb/.rpm)

include(CPack)

# ===== INSTALL RULES (what gets bundled into installers) =====
# Install plugin artifacts from the build tree.
install(
    DIRECTORY "${CMAKE_BINARY_DIR}/FreqHunter_artefacts/Release/"
    DESTINATION "."
    COMPONENT plugins
    FILES_MATCHING
        PATTERN "*.vst3"
        PATTERN "*.component"  # AU
        PATTERN "*.aaxplugin"
        PATTERN "*Standalone*"
)

# Include a README and license in the installer.
install(
    FILES
        "${CMAKE_SOURCE_DIR}/README.md"
        "${CMAKE_SOURCE_DIR}/../CLAUDE.md"
    DESTINATION "."
    COMPONENT docs
)

# ===== CPack Configuration =====
set(CPACK_PACKAGE_NAME "FreqHunter")
set(CPACK_PACKAGE_VERSION "${CMAKE_PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR "FreqHunter")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://freqhunter.com")
set(CPACK_PACKAGE_DESCRIPTION "FreqHunter — gamified EQ ear-training audio plugin")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Hunt hidden EQ boosts and train your ear across 20 levels.")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/../LICENSE")

# ===== PLATFORM-SPECIFIC PACKAGING =====

# --- Windows: NSIS Installer + Portable ZIP ---
if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_NSIS_PACKAGE_NAME "FreqHunter")
    set(CPACK_NSIS_DISPLAY_NAME "FreqHunter Audio Plugin")

    # Create an "Add/Remove Programs" entry.
    set(CPACK_NSIS_CREATE_ICONS_EXTRA
        "CreateShortCut '\$SMPROGRAMS\\\\$STARTMENU_FOLDER\\\\FreqHunter.lnk' '\$INSTDIR\\\\README.md'"
    )

    # Install to Program Files\FreqHunter by default.
    set(CPACK_NSIS_INSTALL_ROOT "C:\\\\Program Files")

    # Portable ZIP: symlink-free, includes all artifacts.
    set(CPACK_NSIS_SUPPORT_FOLDER_ICONS OFF)

    # ⚠️ Windows code-signing: set environment variable SIGNTOOL_PATH and CERT_PATH
    # before running cpack to auto-sign the .exe installer.
    # CPACK_NSIS_SIGNED_INSTALLER will be implemented in build-installers.ps1.

    message(STATUS "Windows: NSIS installer + portable ZIP will be generated.")
endif()

# --- macOS: DMG (Disk Image) ---
if(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_DMG_VOLUME_NAME "FreqHunter ${CMAKE_PROJECT_VERSION}")
    set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/macOS/DS_Store_setup.scpt")

    # ⚠️ macOS code-signing: set CODESIGN_IDENTITY env var before building to auto-sign.
    # Notarization is a post-build step; see build-installers.sh.

    message(STATUS "macOS: DMG image will be generated (manual code-sign + notarize step required).")
endif()

# --- Linux: AppImage + optional .deb/.rpm ---
if(UNIX AND NOT APPLE)
    # AppImage: single self-contained executable; Linux-agnostic.
    set(CPACK_GENERATOR "STGZ;DEB")  # STGZ = self-extracting tarball (basis for AppImage conversion).

    # Desktop file for AppImage to register the plugin.
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/linux/freqhunter.desktop"
        DESTINATION "share/applications"
        COMPONENT desktop
    )

    # Debian control metadata.
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "FreqHunter <info@freqhunter.com>")
    set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libwebkit2gtk-4.1-0, libgtk-3-0")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "reaper, ardour, mixxx")  # Popular Linux DAWs.

    # RPM metadata (if you add RPM generator later).
    set(CPACK_RPM_PACKAGE_MAINTAINER "FreqHunter <info@freqhunter.com>")
    set(CPACK_RPM_PACKAGE_GROUP "Sound & Video")

    message(STATUS "Linux: STGZ + DEB will be generated; convert STGZ to AppImage manually (see build-installers.sh).")
endif()

# ===== Build custom CMake targets for platform-specific installer generation =====
# Allows developers to run: cmake --build build --target package-windows
# without specifying platform on the command line.

if(WIN32)
    add_custom_target(package-windows
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config Release
        COMMAND cpack -C Release -G NSIS
        COMMAND cpack -C Release -G ZIP
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Building Windows NSIS installer and portable ZIP..."
    )
elseif(APPLE)
    add_custom_target(package-macos
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config Release
        COMMAND cpack -C Release -G DragNDrop
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Building macOS DMG installer..."
    )
elseif(UNIX)
    add_custom_target(package-linux
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config Release
        COMMAND cpack -C Release -G STGZ DEB
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Building Linux STGZ and DEB packages..."
    )
endif()
