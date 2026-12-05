# Overbrew - a Harmonic Percolator style hybrid fuzz/drive
#
# Built with DPF: one codebase -> LV2 (+ modgui), VST3, CLAP and a JACK
# standalone app. The DSP is a hand-written circuit solver in
# plugins/Overbrew/OverbrewEngine.cpp.
#
# Targets:
#   make               build all formats into bin/
#   make NOUI=true     DSP only (build hosts without cairo/X11)
#   make FORMATS=vst3  only the listed formats, colon-separated (used by the
#                      CI releases: FORMATS=lv2_sep:vst3:clap / vst3 / au)
#   make install       install the LV2 bundle into $(INSTALL_DIR)
#   make install-all   also VST3, CLAP and the JACK app
#   make test          LV2 C-API test harness (DSP behaviour)
#   make test-ui       drive the real UI under Xvfb (needs xvfb-run, XTest)
#   make test-modgui   check the modgui in headless Chrome (needs PIL)
#   make test-clap     CLAP load/process smoke test
#   make test-all      all of the above
#   make brand         regenerate plugins/Overbrew/BrandPath.hpp (needs fontTools)
#   make presets       regenerate plugins/Overbrew/Presets.hpp from presets/*.json
#   make screenshot    re-render screenshot.png (README image) from the artwork
#   make modgui        re-render the modgui from the artwork
#   make clean

PLUG    := overbrew
BUNDLE  := bin/$(PLUG).lv2

PREFIX      ?= /usr
INSTALL_DIR ?= $(PREFIX)/lib/lv2
VST3_DIR    ?= $(PREFIX)/lib/vst3
CLAP_DIR    ?= $(PREFIX)/lib/clap
BIN_DIR     ?= $(PREFIX)/bin

# Formats built into bin/ (passed to the plugin makefile). The default
# builds everything locally; the release workflow overrides it per
# platform with a colon-separated list.
TARGETS ?= lv2_sep vst3 clap jack
ifneq ($(FORMATS),)
TARGETS := $(subst :, ,$(FORMATS))
endif
WITH_LV2 := $(if $(filter lv2 lv2_sep,$(TARGETS)),true,false)

TTL_GEN := dpf/utils/lv2_ttl_generator

.PHONY: screenshot all plugin ttl brand presets modgui install install-all \
        test test-clap test-ui test-modgui test-all features clean distclean

all: ttl

# queried by the CI action before building
features:
	@echo "features: LV2 (DSP+UI+modgui), VST3, CLAP, JACK standalone"

dpf/Makefile.plugins.mk:
	git submodule update --init --recursive

$(TTL_GEN): dpf/Makefile.plugins.mk
	$(MAKE) -C dpf/utils/lv2-ttl-generator

plugin: dpf/Makefile.plugins.mk
	$(MAKE) -C plugins/Overbrew NOUI=$(NOUI) TARGETS="$(TARGETS)"

ifeq ($(WITH_LV2),true)
# generate the LV2 TTL (incl. presets.ttl from the plugin programs) and
# add the static modgui
ttl: plugin $(TTL_GEN)
	EXE_WRAPPER="$(EXE_WRAPPER)" dpf/utils/generate-ttl.sh bin
	# DPF prefixes audio port symbols with "lv2_"; restore the plugin's
	# original "in"/"out" (pedalboards store connections by symbol)
	sed -i.bak -e 's/lv2:symbol "lv2_in"/lv2:symbol "in"/' \
	           -e 's/lv2:symbol "lv2_out"/lv2:symbol "out"/' $(BUNDLE)/$(PLUG)_dsp.ttl
	rm -f $(BUNDLE)/$(PLUG)_dsp.ttl.bak
	rm -rf $(BUNDLE)/modgui
	cp -r modgui $(BUNDLE)/modgui
	mv $(BUNDLE)/modgui/modgui.ttl $(BUNDLE)/modgui.ttl
else
ttl: plugin
	@echo "TARGETS=$(TARGETS): no LV2 bundle, skipping the TTL/modgui step"
endif

brand:
	python3 tools/gen_brand.py --font Bitcount --text dataforte --ns ob_brand --out plugins/Overbrew/BrandPath.hpp

presets:
	python3 tools/gen_presets.py presets/overbrew.json plugins/Overbrew/Presets.hpp

build/render_modgui: tools/render_modgui.cpp plugins/Overbrew/Artwork.hpp
	mkdir -p build
	$(CXX) -O2 -std=c++17 -Wall -o $@ $< $$(pkg-config --cflags --libs cairo)

modgui: build/render_modgui
	mkdir -p modgui
	build/render_modgui modgui

# README image: the pedal at its default settings, 1.5x the design size
screenshot: build/render_modgui
	build/render_modgui --preview screenshot.png 1.5

install: ttl
	mkdir -p "$(DESTDIR)$(INSTALL_DIR)"
	rm -rf "$(DESTDIR)$(INSTALL_DIR)/$(PLUG).lv2"
	cp -r $(BUNDLE) "$(DESTDIR)$(INSTALL_DIR)/"

install-all: install
	mkdir -p "$(DESTDIR)$(VST3_DIR)" "$(DESTDIR)$(CLAP_DIR)" "$(DESTDIR)$(BIN_DIR)"
	rm -rf "$(DESTDIR)$(VST3_DIR)/$(PLUG).vst3"
	cp -r bin/$(PLUG).vst3 "$(DESTDIR)$(VST3_DIR)/"
	cp bin/$(PLUG).clap "$(DESTDIR)$(CLAP_DIR)/"
	cp bin/$(PLUG) "$(DESTDIR)$(BIN_DIR)/$(PLUG)"

test: ttl
	mkdir -p build
	$(CC) -O2 -o build/ob_test tests/ob_test.c -ldl -lm
	build/ob_test $(CURDIR)/$(BUNDLE)/$(PLUG)_dsp.so

# CLAP: load through the factory, activate, process, list parameters
test-clap: ttl
	mkdir -p build
	$(CC) -O2 -std=c11 -Idpf/distrho/src -o build/clap_check tests/clap_check.c -ldl -lm
	build/clap_check bin/$(PLUG).clap net.dataforte.$(PLUG) 5

# Drives the real UI under Xvfb with XTest: host->UI values, slider clicks
# and drags, wheel, double-click reset, the switches, the footswitch,
# resizing and letterboxing. Ports: harmonics 2 .. bypass 6.
UI_SHOTS ?= build/ui-shots
test-ui: ttl
	mkdir -p build $(UI_SHOTS)
	$(CC) -O2 -o build/ui_test tests/ui_test.c -ldl -lm -lX11 -lXtst
	xvfb-run -a -s "-screen 0 1400x1400x24" build/ui_test \
	  $(CURDIR)/$(BUNDLE)/$(PLUG)_ui.so http://dataforte.net/plugins/$(PLUG) \
	  $(CURDIR)/$(BUNDLE)/ 320x580 portmap:lv2_enabled=6 \
	  size:320x580 shot:$(UI_SHOTS)/default.png \
	  set:2=5 shot:$(UI_SHOTS)/host-values.png \
	  click:47.5,200 expect:2\>7.5 \
	  drag:47.5,240,-80 expect:2\>8.1 \
	  wheel:47.5,240,-5 expect:2\<9.0 \
	  dclick:47.5,240 expect:2=6.5 \
	  click:107.5,480 expect:4=0 click:107.5,480 expect:4=1 \
	  click:212.5,480 expect:5=1 click:212.5,480 expect:5=2 click:212.5,480 expect:5=0 \
	  click:160,537.5 expect:6=0 click:160,537.5 expect:6=1 \
	  resize:640x1160 size:640x1160 shot:$(UI_SHOTS)/640x1160.png \
	  drag:47.5,240,-160 expect:2\>8.0 \
	  resize:800x580 shot:$(UI_SHOTS)/800x580-letterbox.png \
	  program:0,1 shot:$(UI_SHOTS)/preset.png

# Renders the modgui in headless Chrome at the default values and checks
# every control against the cairo artwork (needs google-chrome + PIL).
test-modgui: build/render_modgui
	build/render_modgui --preview build/modgui-ref.png 1.6 > /dev/null
	python3 tests/modgui_check.py modgui build build/modgui-ref.png \
	  harmonics=6.5:0:10 balance=9:0:10 model=1:0:1 clip=0:0:2 led=on

test-all: test test-clap test-ui test-modgui

clean:
	$(MAKE) -C plugins/Overbrew clean
	rm -rf bin build

distclean: clean
	$(MAKE) -C dpf clean

# --- website fragment -------------------------------------------------------
# site/ holds the page data (plugin.json, body.md) plus a hero render and one
# image per preset, generated from the artwork. `make site-check` compares a
# digest of the inputs with site/.render-stamp, so a fragment that no longer
# matches its artwork fails CI without needing a renderer.
site: build/render_modgui
	python3 tools/gen_site.py

site-check:
	python3 tools/gen_site.py --check

.PHONY: site site-check
