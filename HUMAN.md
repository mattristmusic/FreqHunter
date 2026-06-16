IDE Commands:

------------------CMake---------------------

/Applications/CMake.app/Contents/bin/cmake

export PATH="/Applications/CMake.app/Contents/bin:$PATH"

source ~/.zshrc

cmake --version

cd /Users/mattrist/FreqHunter/FreqHunter/app
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

------------------ Web Testing ------------------

python3 -m http.server 8000

Then open:

http://localhost:8000/site/ — the marketing page with the embedded game, or
http://localhost:8000/web/ — the bare game.
