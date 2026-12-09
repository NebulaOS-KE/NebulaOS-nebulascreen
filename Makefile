#
# Makefile
#
ifdef CROSS_COMPILE
CC 	= $(CROSS_COMPILE)gcc
CXX = $(CROSS_COMPILE)g++
CPP = $(CC) -E
AS 	= $(CROSS_COMPILE)as
LD	= $(CROSS_COMPILE)ld
AR	= $(CROSS_COMPILE)ar
NM	= $(CROSS_COMPILE)nm
STRIP 	= $(CROSS_COMPILE)strip
endif

LVGL_DIR_NAME 	?= lvgl
LVGL_DIR 		?= .

WARNINGS		:= -Wall -Wextra -Wno-unused-function -Wno-error=strict-prototypes -Wpointer-arith \
					-fno-strict-aliasing -Wno-error=cpp -Wuninitialized -Wmaybe-uninitialized -Wno-unused-parameter -Wno-missing-field-initializers -Wtype-limits -Wsizeof-pointer-memaccess \
					-Wno-format-nonliteral -Wno-cast-qual -Wunreachable-code -Wno-switch-default -Wreturn-type -Wmultichar -Wformat-security -Wno-error=pedantic \
					-Wno-sign-compare -Wdouble-promotion -Wclobbered -Wempty-body -Wtype-limits -Wshift-negative-value \
					-Wno-unused-value -Wno-unused-parameter -Wno-missing-field-initializers -Wuninitialized -Wmaybe-uninitialized -Wall -Wextra -Wno-unused-parameter \
					-Wno-missing-field-initializers -Wtype-limits -Wsizeof-pointer-memaccess -Wno-format-nonliteral -Wpointer-arith -Wno-cast-qual \
					-Wunreachable-code -Wno-switch-default -Wreturn-type -Wmultichar -Wformat-security -Wno-sign-compare
CFLAGS 			?= -O3 -g0 -MD -MP -I$(LVGL_DIR)/ $(WARNINGS) 
LDFLAGS 		?= -static -lm -Llibhv/lib -Lspdlog/build -l:libhv.a -latomic -lpthread -lstdc++fs -l:libspdlog.a
BIN 			= nebulascreen
BUILD_DIR 		= ./build
BUILD_OBJ_DIR 	= $(BUILD_DIR)/obj
BUILD_BIN_DIR 	= $(BUILD_DIR)/bin
SPDLOG_DIR		= spdlog

prefix 			?= /usr
bindir 			?= $(prefix)/bin

#Collect the files to compile
MAINSRC = 		$(wildcard $(LVGL_DIR)/src/*.cpp)

include $(LVGL_DIR)/lvgl/lvgl.mk
include $(LVGL_DIR)/lv_drivers/lv_drivers.mk

CSRCS 			+= $(wildcard $(LVGL_DIR)/assets/*.c)
CSRCS			+= $(wildcard $(LVGL_DIR)/lv_touch_calibration/*.c)

ASSET_DIR		= material
ifdef GUPPY_SMALL_SCREEN
ASSET_DIR		= material_46
DEFINES			+= -D GUPPY_SMALL_SCREEN
endif


ifdef GUPPY_ROTATE
DEFINES			+= -D GUPPY_ROTATE
endif


CSRCS 			+= $(wildcard $(LVGL_DIR)/assets/$(ASSET_DIR)/*.c)

# NebulaScreen (Run 15): NEBULASCREEN_VERSION; GUPPYSCREEN_VERSION is still
# accepted from older build scripts.
NEBULASCREEN_VERSION	?= $(GUPPYSCREEN_VERSION)
ifneq ($(NEBULASCREEN_VERSION),)
DEFINES			+= -D NEBULASCREEN_VERSION="\"${NEBULASCREEN_VERSION}\""
endif

OBJEXT 			?= .o

# Sorted (1.0.6): $(wildcard) and LVGL's own $(shell find ...) list files in
# directory order, which differs between machines - and so did the link order
# and the binary (1.0.4 and 1.0.5 on GitHub vs locally differ only there).
# No source is listed twice, so sorting only fixes the order.
AOBJS 			= $(sort $(ASRCS:.S=$(OBJEXT)))
COBJS 			= $(sort $(CSRCS:.c=$(OBJEXT)))

MAINOBJ 		= $(sort $(MAINSRC:.cpp=$(OBJEXT)))
DEPS                    = $(addprefix $(BUILD_OBJ_DIR)/, $(patsubst %.o, %.d, $(MAINOBJ)))

OBJS 			= $(AOBJS) $(COBJS) $(MAINOBJ)
TARGET 			= $(addprefix $(BUILD_OBJ_DIR)/, $(patsubst ./%, %, $(OBJS)))

INC 				:= -I./ -I./lvgl/ -I./lv_touch_calibration -I./spdlog/include -Ilibhv/include
LDLIBS	 			:= -lm

DEFINES				+= -D _GNU_SOURCE -DSPDLOG_COMPILED_LIB

ifdef EVDEV_CALIBRATE
DEFINES +=  -D EVDEV_CALIBRATE
endif

# SIMULATION is enabled by default, need CROSS_COMPILE variable to do MIPS build
ifndef CROSS_COMPILE
DEFINES +=  -D LV_BUILD_TEST=0 -D SIMULATOR
LDLIBS += -lSDL2
endif

# Every function and object in its own section, so the linker can drop what
# nothing references (--gc-sections below). All of LVGL, lv_drivers and the
# icon set are compiled as plain objects and would otherwise be linked whole.
SECTION_FLAGS			:= -ffunction-sections -fdata-sections
GC_LDFLAGS				:= -Wl,--gc-sections

COMPILE_CC				= $(CC) $(CFLAGS) $(SECTION_FLAGS) $(INC) $(DEFINES)
COMPILE_CXX				= $(CC) $(CFLAGS) $(SECTION_FLAGS) $(INC) $(DEFINES)

## MAINOBJ -> OBJFILES

all: default

libhv.a:
	$(MAKE) -C libhv -j$(nproc) libhv

libspdlog.a:
	@mkdir -p $(SPDLOG_DIR)/build
	@cmake -B $(SPDLOG_DIR)/build -S $(SPDLOG_DIR)/ -DCMAKE_CXX_COMPILER=$(CXX)
	$(MAKE) -C $(SPDLOG_DIR)/build -j$(nproc)

# Wi-Fi goes through NebulaOS (machine.nebulaos.wifi.*) since 2026-10-11; the
# wpa_supplicant client library is no longer linked. Kept as a no-op so older
# firmware build scripts that still call it keep working.
wpaclient:
	@true

## Offline, host-native pure-logic test binaries (2026-08-06) - no LVGL, no SDL2, no
## cross-compile: these always build with the plain host g++ regardless of CROSS_COMPILE,
## since they're meant to run right here, not on the printer. See tests/minitest.h and
## the matching tests/test_*.cpp.
.PHONY: test test-subscription-baseline-ordering test-config-theme-parse-safety test-plr-status test-nebulaos-display test-nebulaos-network test-nebulaos-macros test-nebulaos-calibration-flow test-nebulaos-calibration-status test-nebulaos-system test-nebulaos-settings test-nebulaos-image test-nebulaos-z-adjust test-nebulaos-refusal test-nebulascreen-fb test-touch-beep-client test-touch-wake-gate test-touch-calibration-check test-print-estimate test-nebulaos-camera test-print-start test-print-start-settings

test: test-nebulascreen-paths test-subscription-baseline-ordering test-config-theme-parse-safety test-plr-status test-nebulaos-display test-nebulaos-network test-nebulaos-macros test-nebulaos-calibration-flow test-nebulaos-calibration-status test-nebulaos-system test-nebulaos-settings test-nebulaos-image test-nebulaos-z-adjust test-nebulaos-refusal test-nebulascreen-fb test-touch-beep-client test-touch-wake-gate test-print-estimate test-nebulaos-camera test-skew-gcode test-print-start test-print-start-settings

# G108: the touch click goes to Klipper's nebulaos_beeper (no hardware access).
test-touch-beep-client:
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -pthread -I. \
		src/touch_beep_client.cpp tests/test_touch_beep_client.cpp \
		-o build/test_touch_beep_client
	./build/test_touch_beep_client

# #27 (2026-11-22): the tap that wakes the dark display never presses anything.
test-touch-wake-gate:
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -I. tests/test_touch_wake_gate.cpp -o build/test_touch_wake_gate
	./build/test_touch_wake_gate

# Issue #7 (2026-11-11): a touch calibration that does not line up is never saved.
test-touch-calibration-check:
	@mkdir -p build
	gcc -std=c99 -Wall -Wextra -c lv_touch_calibration/lv_tc_check.c -o build/lv_tc_check.o
	g++ -std=c++17 -Wall -Wextra -I. \
		build/lv_tc_check.o tests/test_touch_calibration_check.cpp \
		-o build/test_touch_calibration_check
	./build/test_touch_calibration_check

# NebulaScreen rename (Run 15): device names and the legacy-config mapping.
test-nebulascreen-paths: libhv.a
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulascreen_paths.cpp tests/test_nebulascreen_paths.cpp \
		-o build/test_nebulascreen_paths
	./build/test_nebulascreen_paths

# 2026-08-06 crash-fix regression test: Config::init()/ThemeConfig::init()
# must fall back to defaults, never crash, when a stat()-present file fails
# to actually parse (see tests/test_config_theme_parse_safety.cpp header).
test-config-theme-parse-safety: libhv.a libspdlog.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I./spdlog/include -I. -DSPDLOG_COMPILED_LIB \
		src/config.cpp src/nebulascreen_paths.cpp src/theme.cpp tests/test_config_theme_parse_safety.cpp \
		-Lspdlog/build -l:libspdlog.a -lstdc++fs \
		-o build/test_config_theme_parse_safety
	./build/test_config_theme_parse_safety

# NebulaOS power-loss recovery panel logic (src/plr_status.cpp): what the panel offers
# for each nebulaos_power_loss_recovery state, and the exact commands it sends.
test-plr-status: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/plr_status.cpp tests/test_plr_status.cpp \
		-o build/test_plr_status
	./build/test_plr_status

# NebulaOS display contract helpers (src/nebulaos_display.cpp): brightness levels and
# selection from machine.nebulaos.display.status, error messages.
test-nebulaos-display: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_display.cpp tests/test_nebulaos_display.cpp \
		-o build/test_nebulaos_display
	./build/test_nebulaos_display

# G121 (Run 22): Nebula Camera controls page helpers (src/nebulaos_camera.cpp).
test-nebulaos-camera: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_camera.cpp tests/test_nebulaos_camera.cpp \
		-o build/test_nebulaos_camera
	./build/test_nebulaos_camera

# G112 (2026-10-31): the print start step list (src/print_start.cpp).
# #31: the skew screen's G-code (src/skew_gcode.h).
test-skew-gcode: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		tests/test_skew_gcode.cpp \
		-o build/test_skew_gcode
	./build/test_skew_gcode

test-print-start:
	g++ -std=c++17 -Wall -Wextra -I. \
		src/print_start.cpp tests/test_print_start.cpp \
		-o build/test_print_start
	./build/test_print_start

# #37 (2026-12-07): Settings > Printer > Print start switches (src/print_start_settings.cpp).
test-print-start-settings: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/print_start_settings.cpp tests/test_print_start_settings.cpp \
		-o build/test_print_start_settings
	./build/test_print_start_settings

# Run 21: print progress and time left exactly like Mainsail (src/print_estimate.cpp).
test-print-estimate: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/print_estimate.cpp tests/test_print_estimate.cpp \
		-o build/test_print_estimate
	./build/test_print_estimate

# NebulaOS network contract helpers for the static IP panel (src/nebulaos_network.cpp).
test-nebulaos-network: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_network.cpp tests/test_nebulaos_network.cpp \
		-o build/test_nebulaos_network
	./build/test_nebulaos_network

# NebulaOS guided calibration panel logic (src/nebulaos_calibration_flow.cpp, D3-D5).
test-nebulaos-calibration-flow: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_calibration_flow.cpp tests/test_nebulaos_calibration_flow.cpp \
		-o build/test_nebulaos_calibration_flow
	./build/test_nebulaos_calibration_flow

# Run 19 calibration feedback, menu status lines and saved mesh
# (src/nebulaos_calibration_status.cpp, G104-G106).
test-nebulaos-calibration-status: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_calibration_status.cpp src/nebulaos_calibration_flow.cpp \
		tests/test_nebulaos_calibration_status.cpp \
		-o build/test_nebulaos_calibration_status
	./build/test_nebulaos_calibration_status

# "Power & System" / Logs screen logic (src/nebulaos_system.cpp, D9).
test-nebulaos-system: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_system.cpp tests/test_nebulaos_system.cpp \
		-o build/test_nebulaos_system
	./build/test_nebulaos_system

# Connections, Wi-Fi and Updates screen logic (src/nebulaos_settings.cpp).
test-nebulaos-settings: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_settings.cpp tests/test_nebulaos_settings.cpp \
		-o build/test_nebulaos_settings
	./build/test_nebulaos_settings

# Settings > Updates > System image logic (src/nebulaos_image.cpp, 2026-10-14).
test-nebulaos-image: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_image.cpp tests/test_nebulaos_image.cpp \
		-o build/test_nebulaos_image
	./build/test_nebulaos_image

# Saved Z offset adjustment (src/nebulaos_z_adjust.cpp, G92): commands and fallback.
test-nebulaos-z-adjust: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_z_adjust.cpp tests/test_nebulaos_z_adjust.cpp \
		-o build/test_nebulaos_z_adjust
	./build/test_nebulaos_z_adjust

# NebulaOS refusals (src/nebulaos_refusal.cpp, G91 v3.4): reason texts, the
# JSON-RPC error parsing, the "!! NebulaOS refused:" line filter and (G107) the
# one-popup-per-action dedupe of refusal lines.
test-nebulaos-refusal: libhv.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I. \
		src/nebulaos_refusal.cpp tests/test_nebulaos_refusal.cpp \
		-o build/test_nebulaos_refusal
	./build/test_nebulaos_refusal

# NebulaScreen framebuffer output (src/nebulascreen_fb.cpp, G97): the blit,
# open() failing cleanly.
test-nebulascreen-fb:
	@mkdir -p build
	g++ -std=c++17 -Wall -Wextra -I. \
		src/nebulascreen_fb.cpp tests/test_nebulascreen_fb.cpp \
		-o build/test_nebulascreen_fb
	./build/test_nebulascreen_fb

# GuppyScreen action -> NebulaOS macro mapping (src/nebulaos_macros.cpp).
test-nebulaos-macros:
	g++ -std=c++17 -Wall -Wextra -I. \
		src/nebulaos_macros.cpp tests/test_nebulaos_macros.cpp \
		-o build/test_nebulaos_macros
	./build/test_nebulaos_macros

# Part 3 deployment-verification regression: proves the subscription-baseline ordering
# guarantee against the REAL State class (src/state.cpp) - no LVGL runtime needed, see
# tests/test_subscription_baseline_ordering.cpp's own header comment.
test-subscription-baseline-ordering: libhv.a libspdlog.a
	g++ -std=c++17 -Wall -Wextra -I./libhv/include -I./spdlog/include -I. -I./lvgl \
		-DSPDLOG_COMPILED_LIB \
		src/state.cpp src/notify_consumer.cpp \
		tests/link_stubs_state_deps.cpp \
		tests/test_subscription_baseline_ordering.cpp \
		-Lspdlog/build -l:libspdlog.a \
		-o build/test_subscription_baseline_ordering
	./build/test_subscription_baseline_ordering

$(BUILD_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	@$(COMPILE_CXX) -std=c++17 $(CFLAGS) -c $< -o $@
	@echo "CXX $<"

$(BUILD_OBJ_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	@$(COMPILE_CC)  $(CFLAGS) -c $< -o $@
	@echo "CC $<"

default: $(TARGET)
	@mkdir -p $(dir $(BUILD_BIN_DIR)/)
	$(CXX) -o $(BUILD_BIN_DIR)/$(BIN) $(TARGET) $(GC_LDFLAGS) $(LDFLAGS) $(LDLIBS)
	@echo "CXX $<"

spdlogclean:
	rm -rf $(SPDLOG_DIR)/build

libhvclean:
	$(MAKE) -C libhv clean

clean:
	rm -rf $(BUILD_DIR)

install:
	install -d $(DESTDIR)$(bindir)
	install $(BUILD_BIN_DIR)/$(BIN) $(DESTDIR)$(bindir)

uninstall:
	$(RM) -r $(addprefix $(DESTDIR)$(bindir)/,$(BIN))

build:
	$(MAKE) libhvclean
	$(MAKE) libhv.a
	$(MAKE) spdlogclean
	$(MAKE) libspdlog.a
	$(MAKE) clean
	$(MAKE) -j$(nproc)

-include			$(DEPS)
