# make package -> build/Switchboard-mustardos.muxapp (Brick, Brick Hammer, Brick Pro).   pip install ziglang
ZIG ?= python3 -m ziglang
T := -target aarch64-linux-gnu.2.28
SRC := src/main.c src/sb.c src/sb_fx.c src/loopremix/loopremix.c src/web.c vendor/brick_input.c vendor/brickio/midi.c vendor/brickio/gfx.c src/update.c vendor/brickio/appupdate.c vendor/brickio/https.c
F := -O2 -std=gnu11 -Wall -Wextra -Wno-misleading-indentation -Wno-unused-result -Wno-missing-field-initializers -Wno-unused-parameter -Isrc/loopremix -Ivendor -Ivendor/brickio -Ivendor/third_party/SDL2-2.30.9-headers -Ithird_party/mbedtls/include
S := build/stage-$(shell date +%s)
# (a fresh folder each time: nothing left from an earlier build gets in)
M := $(S)/Switchboard
package: build/switchboard
	mkdir -p $(M)/glyph $(M)/profiles $(M)/patches $(M)/import $(M)/service
	cp build/switchboard vendor/templates/mustardos/*.sh vendor/tools/sysinfo.sh vendor/cacert.pem LICENSE $(M)/ && cp third_party/mbedtls/LICENSE $(M)/LICENSE-mbedtls.txt && cp profiles/*.txt $(M)/profiles/ && cp glyph/switchboard.svg $(M)/glyph/
	cp "editor/Switchboard Editor.html" $(M)/
	cp -R presets/brick/patches presets/brick/service $(M)/
	mkdir -p $(M)/templates && cp presets/README.md presets/*/*chart.md presets/*/*.txt $(M)/templates/
	sed -i 's/^APP=.*/APP=switchboard/; s/^# ICON: .*/# ICON: switchboard/; s/^# GRID: .*/# GRID: Switchboard/' $(M)/launch.sh $(M)/mux_launch.sh
	chmod +x $(M)/*.sh $(M)/switchboard && cd $(S) && zip -qr -FS ../Switchboard-mustardos.muxapp Switchboard
include vendor/brickio/tools/mbedtls.mk
# HTTPS for the updater: Mbed TLS (Apache-2.0), one pinned release, fetched and not kept here
build/zig/libmbedtls.a: $(MBED_SRC)
	$(MAKE) -f $(MBED_MK) MBED_OUT=build/zig CC="$(ZIG) cc $(T) -mcpu=cortex_a53" AR="$(ZIG) ar"
build/host/libmbedtls.a: $(MBED_SRC)
	$(MAKE) -f $(MBED_MK) MBED_OUT=build/host CC=cc AR=ar
build/switchboard: $(SRC) $(wildcard src/*.h src/loopremix/*.h) build/zig/libmbedtls.a
	mkdir -p build/sdl && python3 vendor/tools/mksdlstub.py build/sdl/stub.c $(SRC)
	$(ZIG) cc $(T) -shared -Wl,-soname,libSDL2-2.0.so.0 -o build/sdl/libSDL2-2.0.so.0 build/sdl/stub.c
	$(ZIG) cc $(T) -mcpu=cortex_a53 $(F) -o $@ $(SRC) build/zig/libmbedtls.a build/sdl/libSDL2-2.0.so.0 -lm -lpthread -Wl,--allow-shlib-undefined -s
# make -j3 test runs them side by side
APPS := app remix_app ports rk006 grid setup fx_app update
test: t-core t-fx t-remix $(APPS:%=t-%)
t-core:
	mkdir -p build && cc -D_GNU_SOURCE -std=gnu11 -g -fsanitize=address,undefined -w -Isrc/loopremix -o build/core_test tests/core_test.c src/sb.c src/sb_fx.c src/loopremix/loopremix.c -lm && build/core_test
t-fx:
	mkdir -p build && cc -D_GNU_SOURCE -std=gnu11 -g -O1 -fsanitize=address,undefined -w -Isrc/loopremix -o build/fx_test tests/fx_test.c src/sb.c src/sb_fx.c src/loopremix/loopremix.c -lm && build/fx_test
t-remix:
	mkdir -p build && cc -std=gnu11 -g -O1 -Wall -Wextra -fsanitize=address,undefined -Isrc/loopremix -o build/remix_test tests/remix_test.c src/loopremix/loopremix.c -lm && build/remix_test
$(APPS:%=t-%): t-%: build/sw-host
	python3 tests/$*_test.py build/sw-host build/shots
build/sw-host: $(SRC) $(wildcard src/*.h src/loopremix/*.h) build/host/libmbedtls.a
	mkdir -p build && cc -g -O1 $(F) -o $@ $(SRC) build/host/libmbedtls.a $(SDL2) -lm -lpthread
.PHONY: package test t-core t-fx t-remix $(APPS:%=t-%)
SDL2 ?= $(firstword $(wildcard /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 /usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0))
