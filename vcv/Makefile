RACK_DIR ?= ../Rack-SDK
FLAGS += -Wno-array-bounds -Wno-missing-field-initializers -I../firmware/src
SOURCES += $(wildcard src/*.cpp) ../firmware/src/tracker.c
DISTRIBUTABLES += res presets $(wildcard LICENSE*) plugin.json
include $(RACK_DIR)/plugin.mk
LDFLAGS += -Wl,--disable-auto-image-base -Wl,--image-base,0x10000000
