#!/usr/bin/make -f
# Build all pedals. Windows cross-build from Linux:  make windows
PLUGINS = GreenRinger
MINGW = WINDOWS=true CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++ AR=x86_64-w64-mingw32-ar

all:
	@for p in $(PLUGINS); do $(MAKE) -C plugins/$$p || exit 1; done
windows:
	@for p in $(PLUGINS); do $(MAKE) -C plugins/$$p $(MINGW) || exit 1; done
clean:
	rm -rf bin build
.PHONY: all windows clean
