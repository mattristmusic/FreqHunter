IDE Commands:

# -----------------------CMake--------------------------

/Applications/CMake.app/Contents/bin/cmake

export PATH="/Applications/CMake.app/Contents/bin:$PATH"

source ~/.zshrc

cmake --version

cd /Users/mattrist/FreqHunter/FreqHunter/app
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# ------------------Build Installers---------------------

After building the plugin, create OS-native installers:

cd /Users/mattrist/FreqHunter/FreqHunter/app

# Windows (NSIS installer + portable ZIP)
cd build && cpack -C Release -G NSIS && cpack -C Release -G ZIP

# macOS (DMG disk image; optional code-signing)
export CODESIGN_IDENTITY="Developer ID Application: Your Name (ABC123)"
cd ../packaging/macos && bash build-dmg.sh

# Linux (AppImage + DEB package; requires linuxdeploy)
cd ../packaging/linux && bash build-appimage.sh

Output: build/FreqHunter_Installers/
See: docs/specs/installers.md

# -------------------- Web Testing -----------------------

python3 -m http.server 8000

Then open:

http://localhost:8000/site/ — the marketing page with the embedded game, or
http://localhost:8000/web/ — the bare game.


# ----------------------Dev Server-------------------------

cd /Users/mattrist/FreqHunter/FreqHunter && python3 -m http.server 8099

cd /Users/mattrist/FreqHunter/FreqHunter/server &&npx tsx devserver.mts

http://localhost:8099/web/index.html?api=http://localhost:8000

