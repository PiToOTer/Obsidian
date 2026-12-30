# From this folder: bash build.sh   (needs x86_64-w64-mingw32-g++, package g++-mingw-w64-x86-64)
set -e
cd "$(dirname "$0")"
x86_64-w64-mingw32-dlltool -d vh.def -l libViceHook.a
x86_64-w64-mingw32-g++ -std=c++17 -O2 -shared -static -s -Isdk/inc -I. vice_garage.cpp -o Obsidian.asi libViceHook.a -lgdi32
