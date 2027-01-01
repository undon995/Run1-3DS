# Unofficial Run (2008) 3DS native engine, based on devkitPro's 3DS template.
.SUFFIXES:
ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM is not set. Launch devkitPro MSYS2 or export DEVKITARM=/opt/devkitpro/devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules
TARGET := Run1_2008_3DS
BUILD := build
SOURCES := source
INCLUDES := include
export APP_TITLE := Run Classic 3DS
export APP_DESCRIPTION := Version 1.0 - Run by Player_03, for 3DS
export APP_AUTHOR := Run 1 3DS project
# The same user-supplied original app icon appears in Homebrew Launcher (.3dsx).
export APP_ICON := $(TOPDIR)/assets/icon.png

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -Wall -Wextra -O2 -ffunction-sections -fdata-sections $(ARCH)
CFLAGS += $(INCLUDE) -D__3DS__ $(CFLAGS_EXTRA)
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS := -g $(ARCH)
LDFLAGS = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lcitro2d -lcitro3d -lctru -lm
LIBDIRS := $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)
CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
export LD := $(CC)
export OFILES := $(CFILES:.c=.o) $(SFILES:.s=.o)
export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export _3DSXDEPS := $(OUTPUT).smdh
export _3DSXFLAGS += --smdh=$(OUTPUT).smdh
.PHONY: all clean
SHEETS := $(patsubst assets/%.t3s,build/%.t3x,$(wildcard assets/*.t3s))
build/%.t3x: assets/%.t3s $(wildcard assets/gfx/*.png) | $(BUILD)
	@echo $*.t3x
	@tex3ds -i $< -o $@
all: $(BUILD) $(SHEETS)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
$(BUILD):
	@mkdir -p $@
clean:
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).3dsx $(OUTPUT).smdh
else
$(OUTPUT).3dsx: $(OUTPUT).elf $(_3DSXDEPS)
$(OUTPUT).elf: $(OFILES)
data.o: $(wildcard *.t3x) $(wildcard $(TOPDIR)/assets/*.pcm)
-include $(DEPSDIR)/*.d
endif
