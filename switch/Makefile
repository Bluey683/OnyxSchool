# Nintendo Switch homebrew build (devkitA64 + libnx + switch-mesa)
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set. Run: export DEVKITPRO=/opt/devkitpro)
endif

TOPDIR     := $(CURDIR)
TARGET     := OnyxSchool
BUILD      := build
SOURCES    := source
INCLUDES   := $(DEVKITPRO)/portlibs/switch/include
ARCH       := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS     += -g -Wall -Wextra -O2 -ffunction-sections -fdata-sections $(ARCH)
CXXFLAGS   += $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
LD         := $(CXX)
LDFLAGS    += -specs=$(DEVKITPRO)/libnx/switch.specs -Wl,--gc-sections
LIBDIRS    := $(DEVKITPRO)/portlibs/switch $(DEVKITPRO)/libnx
LIBS       := -lEGL -lGLESv2 -lglapi -ldrm_nouveau -lnx

include $(DEVKITPRO)/libnx/switch_rules

.PHONY: all clean
all: $(TARGET).nro

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).nro $(TARGET).nacp
