#!/bin/sh
# Builds plugins on Windows itself (Git Bash + WinLibs mingw-w64), into bin-win/ and build-win/.
#   tools/build-windows.sh Pedalboard [KerfComp ...]
# Windows' mingw32-make lowercases the stem of DPF's DistrhoPluginMain_%.cpp.o rules (VST3 -> vst3), so the
# format entry points are compiled here first, with the right DISTRHO_PLUGIN_TARGET_*, and make only links.
set -e
cd "$(dirname "$0")/.."
WL=$(ls -d "$LOCALAPPDATA"/Microsoft/WinGet/Packages/BrechtSanders.WinLibs.POSIX.UCRT_*/mingw64/bin 2>/dev/null | head -1)
[ -n "$WL" ] && PATH="$(cygpath -u "$WL"):$PATH"
MK="WINDOWS=true CC=gcc CXX=g++ AR=ar"
mingw32-make -C dpf/dgl opengl $MK
F="-Wall -pipe -MD -MP -fno-gnu-unique -posix -D__STDC_FORMAT_MACROS=1 -D__USE_MINGW_ANSI_STDIO=1 -mstackrealign -DNDEBUG -O3 -ffast-math -fdata-sections -ffunction-sections -mtune=generic -msse -msse2 -mfpmath=sse -fvisibility=hidden -DHAVE_OPENGL -DDGL_OPENGL -DHAVE_DGL -std=gnu++11 -fvisibility-inlines-hidden -DDGL_USE_FILE_BROWSER -I../../dpf/distrho -I../../dpf/dgl -I../../dpf/dgl/src/pugl-upstream/include"
for P in "$@"; do
    B=build-win/$P
    mkdir -p "$B"
    for T in VST3 CLAP; do
        (cd plugins/$P && g++ ../../dpf/distrho/DistrhoPluginMain.cpp $F -I. -DDISTRHO_PLUGIN_TARGET_$T -c -o ../../$B/DistrhoPluginMain_$T.cpp.o)
        if grep -q "DISTRHO_PLUGIN_HAS_UI *1" plugins/$P/DistrhoPluginInfo.h; then
            (cd plugins/$P && g++ ../../dpf/distrho/DistrhoUIMain.cpp $F -I. -DDISTRHO_PLUGIN_TARGET_$T -c -o ../../$B/DistrhoUIMain_$T.cpp.o)
        fi
    done
    mingw32-make -C plugins/$P $MK DPF_BUILD_DIR=../../$B DPF_TARGET_DIR=../../bin-win vst3 clap
done
