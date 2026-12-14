#!/bin/sh
# Moves the built Windows plugins to and from a folder laid out for SignPath.
# SignPath signs PE files by extension, and .vst3 / .clap are not on its list, so every
# plugin travels as .dll:  vst3/<Plugin>.dll  clap/<Plugin>.dll  vst2/<Plugin>-vst.dll
#   tools/sign-stage.sh out <dir>   copy bin/ -> <dir>   (before signing)
#   tools/sign-stage.sh in  <dir>   copy <dir> -> bin/   (after signing)
set -e
MODE="${1:?out|in}"; DIR="${2:?dir}"
cd "$(dirname "$0")/.."
PLUGINS="Pedalboard KappaHybrid60 ValveChannel GreenRinger KerfComp KerfDrive KerfBits KerfReverb"
for p in $PLUGINS; do
  vst3="bin/$p.vst3/Contents/x86_64-win/$p.vst3"
  clap="bin/$p.clap"
  vst2="bin/$p-vst.dll"
  if [ "$MODE" = out ]; then
    mkdir -p "$DIR/vst3" "$DIR/clap" "$DIR/vst2"
    cp "$vst3" "$DIR/vst3/$p.dll"
    cp "$clap" "$DIR/clap/$p.dll"
    cp "$vst2" "$DIR/vst2/$p-vst.dll"
  else
    cp "$DIR/vst3/$p.dll" "$vst3"
    cp "$DIR/clap/$p.dll" "$clap"
    cp "$DIR/vst2/$p-vst.dll" "$vst2"
  fi
done
ls -lR "$DIR"
