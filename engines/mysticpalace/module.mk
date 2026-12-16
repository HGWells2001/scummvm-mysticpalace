MODULE := engines/mysticpalace

MODULE_OBJS = actionpack_level.o actionpack_program.o actionpack_project.o actionpack_resources.o actionpack_vm.o metaengine.o mysticpalace.o

ifeq ($(ENABLE_MYSTICPALACE), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

include $(srcdir)/rules.mk

DETECT_OBJS += $(MODULE)/detection.o