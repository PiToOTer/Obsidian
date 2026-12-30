# From this folder: bash build.sh   (needs Go and binutils-mingw-w64-x86-64)
# data/Obsidian.asi is the mod built by ../src/build.sh, data/version.txt its version.
set -e
cd "$(dirname "$0")"
(cd data && x86_64-w64-mingw32-windres -O coff -o ../app_windows_amd64.syso app.rc)
GOFLAGS=-mod=vendor GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-H windowsgui -s -w" -o Obsidian-Launcher.exe .
