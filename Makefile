# make package -> build/Switchboard-mustardos.muxapp (Brick, Brick Hammer, Brick Pro).   pip install ziglang
ZIG ?= python3 -m ziglang
T := -target aarch64-linux-gnu.2.28
SRC := src/main.c src/sb.c src/sb_fx.c src/web.c vendor/brick_input.c vendor/brickio/midi.c vendor/brickio/gfx.c
F := -O2 -std=gnu11 -Wall -Wextra -Wno-misleading-indentation -Wno-unused-result -Wno-missing-field-initializers -Wno-unused-parameter -Ivendor -Ivendor/brickio -Ivendor/third_party/SDL2-2.30.9-headers
S := build/stage-$(shell date +%s)
# (a fresh folder each time: nothing left from an earlier build gets in)
M := $(S)/Switchboard
package: build/switchboard
	mkdir -p $(M)/glyph $(M)/profiles $(M)/patches $(M)/import $(M)/service
	cp build/switchboard vendor/templates/mustardos/*.sh vendor/tools/sysinfo.sh $(M)/ && cp profiles/*.txt $(M)/profiles/ && cp glyph/switchboard.svg $(M)/glyph/
	cp "editor/Switchboard Editor.html" $(M)/
	cp -R presets/brick/patches presets/brick/service $(M)/
	mkdir -p $(M)/templates && cp presets/README.md presets/*/*chart.md presets/*/*.txt $(M)/templates/
	sed -i 's/^APP=.*/APP=switchboard/; s/^# ICON: .*/# ICON: switchboard/; s/^# GRID: .*/# GRID: Switchboard/' $(M)/launch.sh $(M)/mux_launch.sh
	chmod +x $(M)/*.sh $(M)/switchboard && cd $(S) && zip -qr -FS ../Switchboard-mustardos.muxapp Switchboard
build/switchboard: $(SRC) src/sb.h
	mkdir -p build/sdl && python3 vendor/tools/mksdlstub.py build/sdl/stub.c $(SRC)
	$(ZIG) cc $(T) -shared -Wl,-soname,libSDL2-2.0.so.0 -o build/sdl/libSDL2-2.0.so.0 build/sdl/stub.c
	$(ZIG) cc $(T) -mcpu=cortex_a53 $(F) -o $@ $(SRC) build/sdl/libSDL2-2.0.so.0 -lm -lpthread -Wl,--allow-shlib-undefined -s
test:
	mkdir -p build && cc -D_GNU_SOURCE -std=gnu11 -g -fsanitize=address,undefined -w -o build/core_test tests/core_test.c src/sb.c src/sb_fx.c -lm && build/core_test
	cc -D_GNU_SOURCE -std=gnu11 -g -O1 -fsanitize=address,undefined -w -o build/fx_test tests/fx_test.c src/sb.c src/sb_fx.c -lm && build/fx_test
	cc -g -O1 $(F) -o build/sw-host $(SRC) $(SDL2) -lm -lpthread
	python3 tests/app_test.py build/sw-host build/shots && python3 tests/ports_test.py build/sw-host && python3 tests/rk006_test.py build/sw-host build/shots && python3 tests/grid_test.py build/sw-host build/shots && python3 tests/setup_test.py build/sw-host build/shots && python3 tests/fx_app_test.py build/sw-host build/shots
SDL2 ?= $(firstword $(wildcard /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 /usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0))
