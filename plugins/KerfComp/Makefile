#!/usr/bin/make -f
NAME = KerfComp
FILES_DSP = KerfCompPlugin.cpp
FILES_UI  = KerfCompUI.cpp
DPF_PATH = ../../dpf
DPF_TARGET_DIR = ../../bin
DPF_BUILD_DIR = ../../build/$(NAME)
include $(DPF_PATH)/Makefile.plugins.mk
TARGETS += vst2 vst3 clap
all: $(TARGETS)
