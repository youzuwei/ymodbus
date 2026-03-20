# ymodbus samples Makefile (Linux / WSL Ubuntu)
# 在 samples/ 目录下执行:
#   make EXAMPLE=slave   # 生成 ymodbus_slave_sample
#   make EXAMPLE=master  # 生成 ymodbus_master_sample

YMODBUS_DIR  := $(abspath ..)
BUILD_DIR    := $(YMODBUS_DIR)/build/linux
INCLUDE_DIR  := $(BUILD_DIR)/include
OBJ_DIR      := $(BUILD_DIR)/obj
LIB_NAME     := libymodbus.a
LIB_PATH     := $(BUILD_DIR)/$(LIB_NAME)

CC   ?= gcc
AR   ?= ar
# 默认发布选项；调试时用 make debug 或 make CFLAGS="-O0 -g"
CFLAGS   ?= -std=c11 -Wall -Wextra -O2

INCLUDES := -I$(INCLUDE_DIR) -I$(YMODBUS_DIR)/inc -I$(YMODBUS_DIR)/ports

# 通过 EXAMPLE 选择构建例程：slave 或 master（默认 slave）
EXAMPLE ?= slave
ifeq ($(EXAMPLE),slave)
APP_TARGET := ymodbus_slave_sample
else ifeq ($(EXAMPLE),master)
APP_TARGET := ymodbus_master_sample
else
$(error Invalid EXAMPLE='$(EXAMPLE)'. Use EXAMPLE=slave or EXAMPLE=master)
endif

YMODBUS_SRCS := \
	$(YMODBUS_DIR)/src/ymodbus_core.c \
	$(YMODBUS_DIR)/src/ymodbus_utils.c \
	$(YMODBUS_DIR)/src/ymodbus_master.c \
	$(YMODBUS_DIR)/src/ymodbus_slave.c \
	$(YMODBUS_DIR)/src/ymodbus_registers.c

YMODBUS_OBJS := $(patsubst $(YMODBUS_DIR)/src/%.c,$(OBJ_DIR)/%.o,$(YMODBUS_SRCS))

.PHONY: all clean debug cfg help

all: $(APP_TARGET)

help:
	@echo "Usage:"
	@echo "  make EXAMPLE=slave"
	@echo "  make EXAMPLE=master"
	@echo "  make debug EXAMPLE=slave"
	@echo "  make debug EXAMPLE=master"

# 带调试符号的构建，便于 GDB 单步、断点
debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -O0 -g" EXAMPLE=$(EXAMPLE) $(APP_TARGET)
	@echo "  => 使用 gdb 调试: gdb ./$(APP_TARGET)"

# 生成 Linux 用 ymodbus_cfg.h（优先于 inc/ymodbus_cfg.h）
$(INCLUDE_DIR)/ymodbus_cfg.h:
	@mkdir -p $(INCLUDE_DIR)
	@echo "  GEN     $(INCLUDE_DIR)/ymodbus_cfg.h"
	@printf '%s\n' \
		'#ifndef __YMODBUS_CFG_H__' \
		'#define __YMODBUS_CFG_H__' \
		'#define LINUX' \
		'#define YMODBUS_USING_SLAVE' \
		'#define YMODBUS_USING_MASTER' \
		'#endif' > "$@"

# 静态库依赖 cfg 和所有 .o
$(LIB_PATH): $(INCLUDE_DIR)/ymodbus_cfg.h $(YMODBUS_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(AR) rcs "$@" $(YMODBUS_OBJS)
	@echo "  AR      $@"

$(OBJ_DIR)/%.o: $(YMODBUS_DIR)/src/%.c $(INCLUDE_DIR)/ymodbus_cfg.h
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
	@echo "  CC      $<"

# 示例程序
$(APP_TARGET): main_$(EXAMPLE).c $(LIB_PATH)
	$(CC) $(CFLAGS) $(INCLUDES) -c main_$(EXAMPLE).c -o main_$(EXAMPLE).o
	$(CC) -o $(APP_TARGET) main_$(EXAMPLE).o $(LIB_PATH) -lpthread
	@echo "  LD      $(APP_TARGET)"

clean:
	rm -f main_$(EXAMPLE).o $(APP_TARGET)
	rm -rf $(BUILD_DIR)
	@echo "  CLEAN   samples and build/linux"
