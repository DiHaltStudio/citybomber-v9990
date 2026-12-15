PYTHON ?= python3
SJASM ?= sjasm
MAME ?= mame
TECTONIC ?= tectonic
OPENMSX ?= openmsx
ORIGINAL ?= ../arcade/citybomb.zip
JOBS ?= 2
VERSION ?= v1.0.1
BUILD_DIR := v9990/build/arcade
ROM := $(BUILD_DIR)/citybomber.rom
PROBE_ROM := build/p1-probe.rom
PREPARED := v9990/recursos/.prepared
ASM := $(wildcard v9990/*.inc v9990/arcade/*.asm v9990/arcade/*.inc)
CONVERTERS := $(wildcard v9990/*.py v9990/arcade/*.py tools/arcade/*.py tools/arcade/*.lua)

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
.PHONY: all arcade assets prototype release manual manual-images run run-turbor help clean check-tools

all arcade: $(ROM)

assets: $(PREPARED)

# Native arcade media are user-supplied. Only the extraction code and the
# player's control sequences belong in this repository.
$(PREPARED): tools/prepare_original.py tools/make_capture_input.py \
             $(wildcard tools/inputs/*.csv) $(CONVERTERS) assets/original-roms.json \
             $(wildcard $(ORIGINAL))
	$(PYTHON) tools/prepare_original.py --original "$(ORIGINAL)" --mame "$(MAME)" --jobs "$(JOBS)"

$(ROM): $(PREPARED) $(ASM) $(CONVERTERS) assets/cover.jpeg $(wildcard assets/studio/*)
	$(PYTHON) v9990/arcade_art.py "$(BUILD_DIR)"
	$(PYTHON) v9990/art.py "$(BUILD_DIR)" --hud-only
	cp $(ASM) "$(BUILD_DIR)/"
	cd "$(BUILD_DIR)" && $(SJASM) "$(abspath v9990/arcade/panel.asm)" panel.bin
	$(PYTHON) v9990/arcade/pack.py "$(BUILD_DIR)"
	cd "$(BUILD_DIR)" && $(SJASM) game.asm citybomber.rom

prototype: $(PROBE_ROM)
$(PROBE_ROM): src/p1-probe.asm tools/probe_art.py
	$(PYTHON) tools/probe_art.py build
	cp src/p1-probe.asm build/p1-probe.asm
	cd build && $(SJASM) p1-probe.asm p1-probe.rom

manual:
	cd docs/manual && $(TECTONIC) manual-en.tex
	cd docs/manual && $(TECTONIC) manual-es.tex

manual-images:
	$(PYTHON) docs/manual/tools/manual_images.py docs/manual .

release: $(ROM)
	$(PYTHON) tools/package_release.py --version "$(VERSION)" --rom "$(ROM)"

# A downloaded release needs no original arcade files or build tools to play.
run run-turbor:
	@set -e; rom="release/City-Bomber-v9990.rom"; \
	if [ ! -f "$$rom" ]; then \
	  rom="$(ROM)"; \
	  if [ ! -f "$$rom" ]; then \
	    echo "Download City-Bomber-v9990.rom into release/, or build with make."; exit 1; \
	  fi; \
	fi; \
	machine="C-BIOS_MSX1"; \
	if [ "$@" = run-turbor ]; then machine="Panasonic_FS-A1GT"; fi; \
	exec $(OPENMSX) -machine "$$machine" -ext gfx9000 -ext moonsound \
	  -cart "$$rom" -romtype ASCII16

clean:
	$(PYTHON) tools/clean.py

check-tools:
	$(PYTHON) -m unittest discover -s tests -v

help:
	@echo "make ORIGINAL=/path/to/citybomb.zip  Build the full 4 MiB cartridge"
	@echo "make assets                        Extract private inputs with MAME 0.286"
	@echo "make prototype                     Build the independent 16 KiB P1 demo"
	@echo "make manual                        Compile both PDF manuals with Tectonic"
	@echo "make manual-images                 Regenerate the manual illustrations"
	@echo "make release VERSION=v1.0.1         Package ROM, manuals, zip and checksums"
	@echo "make run / run-turbor               Play a downloaded or built ROM"
	@echo "make clean                         Remove generated build data"
	@echo "make check-tools                   Run host-side build tool checks"
