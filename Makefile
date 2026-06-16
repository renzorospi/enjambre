# ENJAMBRE — arpegiador orgánico para Game Boy
# por Renzo Rospigliosi
#
#   make        -> enjambre.gb
#   make run    -> lanza en SameBoy
#   make clean

GBDK_HOME ?= $(HOME)/gbdk
LCC        = $(GBDK_HOME)/bin/lcc

ROM  = enjambre.gb
SRCS = main.c data.c audio.c save.c gfx.c sync.c enjambre.c
HDRS = types.h audio.h gfx.h assets.h save.h sync.h scales.h

LFLAGS = \
  -Wm-yt0x13 \
  -Wm-ya1    \
  -Wm-ynENJAMBRE

all: $(ROM)

$(ROM): $(SRCS) $(HDRS)
	$(LCC) $(LFLAGS) -o $(ROM) $(SRCS)

run: $(ROM)
	@if command -v sameboy >/dev/null 2>&1; then \
	  sameboy $(ROM); \
	else \
	  open -a SameBoy $(ROM) || open $(ROM); \
	fi

clean:
	rm -f $(ROM) enjambre.sav *.asm *.ihx *.lst *.map *.noi *.o *.rel *.sym *.cdb

.PHONY: all run clean
