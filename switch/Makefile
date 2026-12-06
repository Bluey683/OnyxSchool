# Nintendo Switch homebrew build (devkitA64 + libnx + switch-mesa)
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set. Run: export DEVKITPRO=/opt/devkitpro)
endif

TOPDIR      ?= $(CURDIR)
TARGET      := OnyxSchool
# Leave BUILD unset: devkitPro uses it internally for its recursive build mode.
SOURCES     := source
DATA        := data
INCLUDES    := $(DEVKITPRO)/portlibs/switch/include
ARCH        := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS      += -g -Wall -Wextra -O2 -ffunction-sections -fdata-sections $(ARCH)
CXXFLAGS    := $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
ASFLAGS     := -g $(ARCH)
LDFLAGS     += -specs=$(DEVKITPRO)/libnx/switch.specs -Wl,--gc-sections
LIBDIRS     := $(DEVKITPRO)/portlibs/switch $(DEVKITPRO)/libnx
LIBS        := -lEGL -lGLESv2 -lglapi -ldrm_nouveau -lnx

include $(DEVKITPRO)/libnx/switch_rules

ifeq ($(strip $(CPPFILES)),)
$(error No C++ sources found in $(SOURCES). Expected switch/source/main.cpp)
endif

.PHONY: all clean
all: $(TARGET).nro

clean:
	rm -rf $(TARGET).elf $(TARGET).nro $(TARGET).nacp
