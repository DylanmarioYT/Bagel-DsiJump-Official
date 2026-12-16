ifeq ($(strip $(DEVKITPRO)),)
$(error Please set DEVKITPRO)
endif

.RECIPEPREFIX := >

export PATH := $(DEVKITPRO)/devkitARM/bin:$(DEVKITPRO)/tools/bin:$(PATH)

CALICO := $(DEVKITPRO)/calico
LIBNDS := $(DEVKITPRO)/libnds
TARGET := dsijump
ARCH   := -march=armv5te -mtune=arm946e-s -mthumb
CFLAGS := -O2 -Wall -ffunction-sections -fdata-sections $(ARCH) -DARM9 -D__NDS__ -I$(LIBNDS)/include -I$(CALICO)/include
LDFLAGS := -specs=$(CALICO)/share/ds9.specs -g $(ARCH) -Wl,--gc-sections -L$(LIBNDS)/lib -L$(CALICO)/lib -lnds9 -lcalico_ds9
ARM7ELF := $(CALICO)/bin/ds7_maine.elf

all: $(TARGET).nds

$(TARGET).elf: main.c
> arm-none-eabi-gcc $(CFLAGS) $< -o $@ $(LDFLAGS)

$(TARGET).nds: $(TARGET).elf
> ndstool -c $@ -9 $< -7 $(ARM7ELF)

clean:
> rm -f $(TARGET).elf $(TARGET).nds
