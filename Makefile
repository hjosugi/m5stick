ARDUINO_CLI ?= $(or $(wildcard $(CURDIR)/.arduino/bin/arduino-cli),arduino-cli)
ifneq ($(wildcard .arduino/data/packages/m5stack),)
export ARDUINO_DIRECTORIES_DATA ?= $(CURDIR)/.arduino/data
export ARDUINO_DIRECTORIES_DOWNLOADS ?= $(CURDIR)/.arduino/downloads
export ARDUINO_DIRECTORIES_USER ?= $(CURDIR)/.arduino/user
endif
JOBS ?= 4
BOARDS := m5stack_stickc m5stack_stickc_plus m5stack_stickc_plus2 m5stack_sticks3
COMPACT := -DWC_INBOX=0 -DWC_JAPANESE=0
BATTERY_ONLY := $(COMPACT) -DWC_WEATHER=0 -DWC_TILT=0 -DWC_ROOM=0 -DWC_VOICE=0 \
	-DWC_STEPS=0 -DWC_LIFT=0 -DWC_SOUND=0 -DWC_MOTION=0 -DWC_MAZE=0 -DWC_PRESSURE=0 -DWC_BLE=0
INDEX := https://static-cdn.m5stack.com/resource/arduino/package_m5stack_index.json

.PHONY: test setup build $(BOARDS)

test:
	mkdir -p build
	$(CXX) -std=c++17 -Wall -Wextra -Werror -pedantic tests/watch.cpp -o build/watch-test
	./build/watch-test
	$(CXX) -std=c++17 -Wall -Wextra -Werror -pedantic $(BATTERY_ONLY) tests/watch.cpp -o build/battery-test
	./build/battery-test
	$(PYTHON) -B tests/manage.py

setup:
	$(ARDUINO_CLI) core update-index --additional-urls $(INDEX)
	$(ARDUINO_CLI) core install m5stack:esp32@3.3.8 --additional-urls $(INDEX)
	$(ARDUINO_CLI) lib install M5GFX@0.2.26 M5Unified@0.2.19 NimBLE-Arduino@2.6.0 --no-deps

build: $(BOARDS)

$(BOARDS):
	$(ARDUINO_CLI) compile --jobs $(JOBS) --fqbn m5stack:esp32:$@ --build-path "$(CURDIR)/build/$@" examples/WristClock

SDK ?= ../muse-gadget-sdk
GADGET := $(SDK)/esp32/components/muse_apps/sdk
WASM := build/jst-clock.wasm

.PHONY: muse-test
muse-test: muse-settings-test
	mkdir -p build
	clang --target=wasm32 -mcpu=mvp -ffreestanding -nostdlib -Wall -Wextra -Werror -Oz \
		-I"$(GADGET)" -Wl,--no-entry -Wl,-z,stack-size=8192 examples/jst-clock.c -o $(WASM)
	python3 -B tests/check-app.py "$(GADGET)" "$(WASM)"
	node tests/muse.mjs "$(WASM)"

# Optional Linux check with M5GFX's own fonts and framebuffer.
GFX ?= $(or $(ARDUINO_DIRECTORIES_USER),$(HOME)/Arduino)/libraries/M5GFX/src
LGFX := $(abspath $(GFX))/lgfx
.PHONY: preview preview-compact preview-default
preview-compact: PREVIEW_FLAGS := $(COMPACT)
preview-default: PREVIEW_FLAGS := $(BATTERY_ONLY)
preview preview-compact preview-default:
	mkdir -p build/$@-obj
	cd build/$@-obj && $(CC) -ffunction-sections -fdata-sections -c \
		$(LGFX)/utility/*.c $(LGFX)/Fonts/IPA/lgfx_font_japan.c
	$(CXX) -std=c++17 $(PREVIEW_FLAGS) -I"$(GFX)" -ffunction-sections -fdata-sections -Wl,--gc-sections \
		tests/preview.cpp $(LGFX)/v1/*.cpp $(LGFX)/v1/misc/*.cpp \
		$(LGFX)/v1/platforms/sdl/common.cpp $(LGFX)/v1/panel/Panel_Device.cpp \
		build/$@-obj/*.o -lSDL2 -o build/$@
	./build/$@

PYTHON ?= python3
BOARD ?= plus
.PHONY: manage selected sizes
manage selected sizes: export ARDUINO_CLI := $(ARDUINO_CLI)
manage selected sizes: export JOBS := $(JOBS)
manage:
	$(PYTHON) -B tools/manage.py

selected:
	$(PYTHON) -B tools/manage.py --build

sizes:
	$(PYTHON) -B tools/manage.py --compare "$(BOARD)"

.PHONY: voice-test
voice-test:
	mkdir -p build
	$(CXX) -std=c++17 -Wall -Wextra -Werror -pedantic tests/encode.cpp -o build/encode
	$(PYTHON) -B tests/usb.py

.PHONY: muse-settings-test desktop-test settings
muse-settings-test:
	mkdir -p build
	clang --target=wasm32 -mcpu=mvp -ffreestanding -nostdlib -Wall -Wextra -Werror -Oz \
		-I"$(GADGET)" -Wl,--no-entry -Wl,-z,stack-size=8192 examples/watch-settings.c -o build/watch-settings.wasm
	python3 -B tests/check-app.py "$(GADGET)" build/watch-settings.wasm
	node tests/settings.mjs build/watch-settings.wasm

desktop-test:
	$(PYTHON) -B tests/settings.py
	dbus-run-session -- $(PYTHON) -B tests/desktop.py

settings:
	.local/voice/bin/python -B tools/settings.py

.PHONY: phone-test phone
phone-test:
	node --check tools/phone/app.js
	node tests/phone.mjs

phone:
	$(PYTHON) -m http.server 8768 --bind 127.0.0.1 --directory tools/phone

.PHONY: profile-test
profile-test:
	CXX="$(CXX)" JOBS="$(JOBS)" $(PYTHON) -B tests/profiles.py
