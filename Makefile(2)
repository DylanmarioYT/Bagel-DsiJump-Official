ifeq ($(strip $(DEVKITPRO)),)
$(error Please set DEVKITPRO in your environment (install devkitPro + nds-dev))
endif

export PATH := $(DEVKITPRO)/devkitARM/bin:$(DEVKITPRO)/tools/bin:$(PATH)

TARGET := dsijump
ARCH   := -march=armv5te -mtune=arm946e-s -mthumb -mthumb-interwork
CFLAGS := -O2 -Wall -ffunction-sections -fdata-sections $(ARCH) -DARM9 \
          -I$(DEVKITPRO)/libnds/include
LDFLAGS := -specs=ds_arm9.specs -g $(ARCH) -Wl,--gc-sections \
           -L$(DEVKITPRO)/libnds/lib -lnds9

all: $(TARGET).nds

$(TARGET).elf: main.c
	arm-none-eabi-gcc $(CFLAGS) $< -o $@ $(LDFLAGS)

$(TARGET).nds: $(TARGET).elf
	ndstool -c $@ -9 $<

clean:
	rm -f $(TARGET).elf $(TARGET).nds
