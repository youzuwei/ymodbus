/*
 * ymodbus Linux 示例：从站 (Slave) 演示
 *
 * 演示内容：
 * - 初始化 Modbus RTU 设备与从站
 * - 添加线圈、保持寄存器
 * - 注入一条读保持寄存器请求，由协议栈处理并通过 send_cb 回包
 *
 * 编译：在 samples/ 目录下执行 make
 * 运行：./ymodbus_sample
 *
 * 实际使用时，将 rcv_cb/send_cb 替换为串口/RS485 或 TCP 的收发即可。
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* 使用 Linux 平台配置（Makefile 通过 -I 提供 build/linux/include/ymodbus_cfg.h） */
#include <ymodbus_core.h>
#include <ymodbus_slave.h>
#include <ymodbus_registers.h>
#include <ymodbus_utils.h>
#include <ymodbus_rtu.h>

#define YMODBUS_LOG_TAG "ymodbus.sample"
#include <ymodbus_log.h>

/* --------------- 从站数据与句柄 --------------- */
#define SLAVE_ADDR        1
#define HOLDING_START     0
#define HOLDING_QUANTITY  16
#define COIL_QUANTITY     8

static struct ymodbus mb_rtu;
static uint8_t mb_buf[YMODBUS_RTU_ADU_MAX_LENGTH];
static struct ymodbus_slave slave;

/* 保持寄存器与线圈的存储 */
static uint16_t holding_buf[HOLDING_QUANTITY];
static uint8_t coil_buf[(COIL_QUANTITY + 7) / 8];

static struct ymodbus_registers reg_holding = {
    .start_addr = HOLDING_START,
    .end_addr   = HOLDING_START + HOLDING_QUANTITY - 1,
    .regs       = holding_buf,
    .read       = NULL,
    .write      = NULL,
    .is_static  = false,
    .list       = { NULL },
};

static struct ymodbus_registers reg_coils = {
    .start_addr = 0,
    .end_addr   = COIL_QUANTITY - 1,
    .regs       = coil_buf,
    .read       = NULL,
    .write      = NULL,
    .is_static  = false,
    .list       = { NULL },
};

/* --------------- 收发回调（示例：从站只用到 send_cb 回包） --------------- */
static int mb_rcv_cb(void *data, void *buf, uint16_t bufsz)
{
    (void)data;
    (void)buf;
    (void)bufsz;
    /* 本示例由 main 直接往 mb->buf 写入测试帧，不通过 rcv_cb 收数 */
    return 8;
}

static int mb_send_cb(void *data, void *req_buf, uint16_t req_len)
{
    (void)data;
    printf("[send_cb] response %u bytes: ", (unsigned)req_len);
    const uint8_t *p = (const uint8_t *)req_buf;
    for (uint16_t i = 0; i < req_len; i++)
        printf("%02X ", p[i]);
    printf("\n");
    return (int)req_len;
}

/* --------------- 构建一条 RTU 读保持寄存器请求（从站地址 1，起始 0，数量 2） --------------- */
static void build_read_holding_request(uint8_t *buf, uint16_t *len)
{
    buf[0] = SLAVE_ADDR;
    buf[1] = YMODBUS_FC_READ_HOLDING_REGISTERS;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;
    buf[5] = 2;
    uint16_t crc = ymodbus_utils_crc(buf, 6);
    buf[6] = (uint8_t)(crc >> 8);
    buf[7] = (uint8_t)(crc & 0xFF) ;
    *len = 8;
}

int main(void)
{
    int ret;
    uint16_t resp_len;

    printf("=== ymodbus Linux sample (Slave) ===\n");

    /* 初始化 Modbus RTU 设备 */
    ret = ymodbus_init("mb_rtu", &mb_rtu, YMODBUS_TYPE_RTU,
                       mb_buf, sizeof(mb_buf),
                       mb_rcv_cb, mb_send_cb, NULL);
    if (ret != 0) {
        LOG_E("ymodbus_init failed: %d", ret);
        return 1;
    }

    /* 初始化从站并挂到 mb_rtu */
    ret = ymodbus_slave_init(&slave, "slave1", &mb_rtu, SLAVE_ADDR);
    if (ret != 0) {
        LOG_E("ymodbus_slave_init failed: %d", ret);
        ymodbus_detach(&mb_rtu);
        return 1;
    }

    /* 添加保持寄存器区 */
    ret = ymodbus_registers_add(&slave, &reg_holding, YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS);
    if (ret != 0) {
        LOG_E("ymodbus_registers_add holding failed: %d", ret);
        ymodbus_detach(&mb_rtu);
        return 1;
    }

    /* 添加线圈区 */
    ret = ymodbus_registers_add(&slave, &reg_coils, YMODBUS_REGISTERS_TYPE_COILS);
    if (ret != 0) {
        LOG_E("ymodbus_registers_add coils failed: %d", ret);
        ymodbus_detach(&mb_rtu);
        return 1;
    }

    /* 预填保持寄存器值，便于观察读回结果 */
    for (int i = 0; i < HOLDING_QUANTITY; i++)
        holding_buf[i] = (uint16_t)(0x1000 + i);

    /* 注入一条读保持寄存器请求到 mb->buf，并交给从站处理 */
    uint16_t req_len;
    build_read_holding_request(mb_rtu.buf, &req_len);

    printf("Inject request: read holding regs addr=0 qty=2 (%u bytes)\n", (unsigned)req_len);
    ret = ymodbus_slave_request_handle(&mb_rtu, req_len, &resp_len);
    if (ret != 0) {
        LOG_E("ymodbus_slave_request_handle failed: %d", ret);
    } else {
        printf("Slave handled request, response length: %u\n", (unsigned)resp_len);
    }

    /* 清理（可选，进程退出时也可不调） */
    ymodbus_detach(&mb_rtu);

    printf("=== done ===\n");
    return ret != 0 ? 1 : 0;
}
