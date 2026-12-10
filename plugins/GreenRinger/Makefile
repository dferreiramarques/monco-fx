#!/usr/bin/make -f
NAME = GreenRinger
FILES_DSP = GreenRingerPlugin.cpp
DPF_PATH = ../../dpf
DPF_TARGET_DIR = ../../bin
DPF_BUILD_DIR = ../../build/$(NAME)
include $(DPF_PATH)/Makefile.plugins.mk
TARGETS += vst2 vst3 clap
all: $(TARGETS)
