COMPONENT_NAME := suas_rrsa

COMPONENT_SRCS := \
    main.c \
    scheduler.c \
    temperature.c

COMPONENT_SRCDIRS := .

COMPONENT_ADD_INCLUDEDIRS := .

include $(BL60X_SDK_PATH)/make_scripts_riscv/component_wrapper.mk
