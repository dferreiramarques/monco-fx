#!/bin/sh
# Builds the Windows plugins (cross-compiled with mingw-w64) and every release asset:
#   monco-fx-setup-windows-x64.exe          installer (NSIS), all plugins, chooses formats
#   <Plugin>.vst3 / <Plugin>.clap           single files you can drop straight into the plugin folder
#   monco-fx-<ver>-windows-x64.zip + one zip per plugin, SHA256SUMS.txt
# Asset names without a version stay valid at .../releases/latest/download/<name>.
# Usage: tools/make-release.sh <version>      e.g. tools/make-release.sh 0.2.0
#        NO_BUILD=1 tools/make-release.sh <version>   package bin/ as it is, without rebuilding
set -e
VER="${1:?version}"; VER="${VER#v}"
# the installer's file version must be numeric: 0.2.0-beta -> 0.2.0
NUMVER="${VER%%-*}"
echo "$NUMVER" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "version must look like 0.2.0 or 0.2.0-beta (got: $1)" >&2; exit 1; }
cd "$(dirname "$0")/.."
# NO_BUILD=1 packages what is already in bin/ (the release workflow signs the plugins first)
if [ -z "$NO_BUILD" ]; then
  make clean
  make windows
fi
OUT="release/$VER"; rm -rf "$OUT"; mkdir -p "$OUT"
PLUGINS="Pedalboard KappaHybrid60 ValveChannel GreenRinger KerfComp KerfDrive KerfBits KerfReverb"
pack() {  # name, files...
  name="$1"; shift
  dir="$OUT/stage/$name"; mkdir -p "$dir"
  for f in "$@"; do cp -r "bin/$f" "$dir/"; done
  cp LICENSE packaging/INSTALL.txt packaging/THIRD_PARTY_NOTICES.txt "$dir/"
  (cd "$OUT/stage" && zip -qr "../$name.zip" "$name")
}
all=""
for p in $PLUGINS; do
  pack "$p-$VER-windows-x64" "$p.vst3" "$p.clap" "$p-vst.dll"
  all="$all $p.vst3 $p.clap $p-vst.dll"
  # single-file VST3 (the module itself; Windows hosts accept it in the VST3 folder) and CLAP
  cp "bin/$p.vst3/Contents/x86_64-win/$p.vst3" "$OUT/$p.vst3"
  cp "bin/$p.clap" "$OUT/$p.clap"
done
pack "monco-fx-$VER-windows-x64" $all
rm -rf "$OUT/stage"
makensis -V2 -DVERSION="$VER" -DNUMVER="$NUMVER" -DBIN=../bin -DOUTFILE="../$OUT/monco-fx-setup-windows-x64.exe" packaging/installer.nsi
(cd "$OUT" && sha256sum *.exe *.zip *.vst3 *.clap > SHA256SUMS.txt)
ls -la "$OUT"
