# nano-drone, as a NanoApps app. Build through scripts/dev, which links this
# folder into vendor/NanoApps/apps/drone and runs ./start there.
#
# make runs inside that symlink, but relative paths resolve from this real
# folder, so everything outside it goes through $(NANOAPPS), which scripts/dev
# exports. The fallback covers running make by hand from here.

NANOAPPS ?= ../vendor/NanoApps
LAB      ?= $(NANOAPPS)/../nano-audio-lab

APP_NAME := drone
CORE     := $(LAB)/core
SRCS     := drone.c ui.c engine.c \
            platform/audio_device.c platform/sys_device.c \
            $(CORE)/nal_drone.c $(CORE)/nal_player.c $(CORE)/nal_tune.c $(CORE)/nal_presets.c $(CORE)/nal_osc.c \
            $(CORE)/nal_noise.c $(CORE)/nal_loop.c $(CORE)/nal_math.c
EXTRA_CFLAGS += -I$(CORE)
LV_SURFACE := 1

include $(NANOAPPS)/sdk/hb_app.mk
