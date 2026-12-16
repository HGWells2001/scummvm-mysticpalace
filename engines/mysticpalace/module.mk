MODULE := engines/mysticpalace

MODULE_OBJS = actionpack_program.o metaengine.o

ifeq ($(ENABLE_MYSTICPALACE), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

include $(srcdir)/rules.mk

DETECT_OBJS += $(MODULE)/detection.o