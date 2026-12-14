PYTHON ?= python3
SJASM ?= sjasm
BUILD_DIR := build
PROBE_ROM := $(BUILD_DIR)/p1-probe.rom

.DEFAULT_GOAL := prototype
.DELETE_ON_ERROR:
.PHONY: prototype

prototype: $(PROBE_ROM)

$(PROBE_ROM): src/p1-probe.asm tools/probe_art.py
	$(PYTHON) tools/probe_art.py "$(BUILD_DIR)"
	cp src/p1-probe.asm "$(BUILD_DIR)/p1-probe.asm"
	cd "$(BUILD_DIR)" && $(SJASM) p1-probe.asm p1-probe.rom
