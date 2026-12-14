#!/usr/bin/make -f
# Build all pedals/plugins.  Windows cross-build from Linux:  make windows
PLUGINS = GreenRinger ValveChannel Kappa60 Pedalboard KerfComp KerfDrive KerfBits KerfReverb
MINGW = WINDOWS=true CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-ar

all:
	$(MAKE) -C dpf/dgl opengl
	@for p in $(PLUGINS); do $(MAKE) -C plugins/$$p || exit 1; done
windows:
	$(MAKE) -C dpf/dgl opengl $(MINGW)
	@for p in $(PLUGINS); do $(MAKE) -C plugins/$$p $(MINGW) || exit 1; done
# monco-fx engine for browsers (Kerf): needs Emscripten (source emsdk_env.sh)
wasm:
	sh engine/build-wasm.sh
	node engine/test/engine-test.js
clean:
	rm -rf bin build dpf/build
.PHONY: all windows wasm clean
