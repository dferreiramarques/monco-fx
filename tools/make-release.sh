#!/bin/sh
# Builds the Windows plugins (cross-compiled with mingw-w64) and packs the release zips.
# Usage: tools/make-release.sh <version>      e.g. tools/make-release.sh 0.1.0
set -e
VER="${1:?version}"
cd "$(dirname "$0")/.."
make clean
make windows
OUT="release/$VER"; rm -rf "$OUT"; mkdir -p "$OUT"
pack() {  # name, files...
  name="$1"; shift
  dir="$OUT/stage/$name"; mkdir -p "$dir"
  for f in "$@"; do cp -r "bin/$f" "$dir/"; done
  cp LICENSE packaging/INSTALL.txt packaging/THIRD_PARTY_NOTICES.txt "$dir/"
  (cd "$OUT/stage" && zip -qr "../$name.zip" "$name")
}
pack "monco-fx-$VER-windows-x64" GreenRinger.vst3 GreenRinger.clap GreenRinger-vst.dll ValveChannel.vst3 ValveChannel.clap ValveChannel-vst.dll KappaHybrid60.vst3 KappaHybrid60.clap KappaHybrid60-vst.dll
pack "GreenRinger-$VER-windows-x64" GreenRinger.vst3 GreenRinger.clap GreenRinger-vst.dll
pack "ValveChannel-$VER-windows-x64" ValveChannel.vst3 ValveChannel.clap ValveChannel-vst.dll
pack "KappaHybrid60-$VER-windows-x64" KappaHybrid60.vst3 KappaHybrid60.clap KappaHybrid60-vst.dll
rm -rf "$OUT/stage"
(cd "$OUT" && sha256sum *.zip > SHA256SUMS.txt)
ls -la "$OUT"
