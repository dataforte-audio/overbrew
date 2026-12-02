#!/usr/bin/make -f
# DPF build for Overbrew (driven by the top-level Makefile)

NAME = overbrew

FILES_DSP = PluginOverbrew.cpp OverbrewEngine.cpp

ifneq ($(NOUI),true)
FILES_UI  = UIOverbrew.cpp
UI_TYPE   = cairo
endif

include ../../dpf/Makefile.plugins.mk

BUILD_CXX_FLAGS += -Wno-unused-parameter -Wno-unused-variable

# lv2_sep: separate DSP and UI binaries, so the DSP that mod-host loads
# does not depend on X11/cairo.
TARGETS ?= lv2_sep vst3 clap jack

all: $(TARGETS)
