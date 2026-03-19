#!/usr/bin/env bash
set -e

#========================================
# ymodbus 协议栈 Linux 构建脚本
# 在本目录（components/ymodbus）下运行：
#   ./build_ymodbus_linux.sh
#========================================

# 当前脚本所在目录（ymodbus 根目录）
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
YMODBUS_DIR="${SCRIPT_DIR}"

# 构建输出目录
BUILD_DIR="${YMODBUS_DIR}/build/linux"
INCLUDE_DIR="${BUILD_DIR}/include"
OBJ_DIR="${BUILD_DIR}/obj"
LIB_NAME="libymodbus.a"

# 编译器与通用参数
CC=gcc
AR=ar
CFLAGS="-std=c11 -Wall -Wextra -O2"
# 如需调试信息可改为：CFLAGS="-std=c11 -Wall -Wextra -O0 -g"

echo "==> ymodbus Linux build"
echo "YMODBUS_DIR = ${YMODBUS_DIR}"
echo "BUILD_DIR   = ${BUILD_DIR}"

#========================================
# 准备目录
#========================================

mkdir -p "${BUILD_DIR}"
mkdir -p "${INCLUDE_DIR}"
mkdir -p "${OBJ_DIR}"

#========================================
# 生成 Linux 平台用的 ymodbus_cfg.h
#========================================
# 注意：不会覆盖原 inc/ymodbus_cfg.h，仅在 build/linux/include 下生成，
# 仅供此 Linux 构建使用。

cat > "${INCLUDE_DIR}/ymodbus_cfg.h" << 'EOF'
/*
 * ymodbus Linux 平台配置
 */

#ifndef __YMODBUS_CFG_H__
#define __YMODBUS_CFG_H__

/* 平台：Linux */
#define LINUX

/* 根据需要启用主站/从站 */
#define YMODBUS_USING_SLAVE
#define YMODBUS_USING_MASTER

#endif /* __YMODBUS_CFG_H__ */
EOF

echo "Generated ${INCLUDE_DIR}/ymodbus_cfg.h"

#========================================
# 编译 ymodbus 源文件
#========================================

INCLUDES="-I${INCLUDE_DIR} -I${YMODBUS_DIR}/inc -I${YMODBUS_DIR}/ports"

SRC_FILES=(
  "${YMODBUS_DIR}/src/ymodbus_core.c"
  "${YMODBUS_DIR}/src/ymodbus_utils.c"
  "${YMODBUS_DIR}/src/ymodbus_master.c"
  "${YMODBUS_DIR}/src/ymodbus_slave.c"
  "${YMODBUS_DIR}/src/ymodbus_registers.c"
)

OBJ_FILES=()

echo "Compiling ymodbus sources for Linux..."

for SRC in "${SRC_FILES[@]}"; do
  BASENAME="$(basename "${SRC}" .c)"
  OBJ="${OBJ_DIR}/${BASENAME}.o"
  OBJ_FILES+=("${OBJ}")
  echo "  ${SRC} -> ${OBJ}"
  ${CC} ${CFLAGS} ${INCLUDES} -c "${SRC}" -o "${OBJ}"
done

#========================================
# 生成静态库 libymodbus.a
#========================================

LIB_PATH="${BUILD_DIR}/${LIB_NAME}"
echo "Creating static library ${LIB_PATH}"
${AR} rcs "${LIB_PATH}" "${OBJ_FILES[@]}"

echo
echo "==> Done."
echo "静态库已生成：${LIB_PATH}"
echo
echo "在你的 Linux 应用中使用示例："
echo
echo "  编译："
echo "    gcc -std=c11 -Wall -Wextra -O2 \\"
echo "      -I${INCLUDE_DIR} -I${YMODBUS_DIR}/inc -I${YMODBUS_DIR}/ports \\"
echo "      -c main.c -o main.o"
echo
echo "  链接："
echo "    gcc -o app main.o ${LIB_PATH} -lpthread"

