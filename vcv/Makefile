RACK_DIR ?= ../Rack-SDK
FLAGS += -Wno-array-bounds -Wno-missing-field-initializers -I../firmware/src
SOURCES += $(wildcard src/*.cpp) 
DISTRIBUTABLES += res presets $(wildcard LICENSE*) plugin.json ../docs/EuroTRK-v2.5.0-Extended-Manual-*.txt
include $(RACK_DIR)/plugin.mk
