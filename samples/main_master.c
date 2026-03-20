/*
 * ymodbus Linux 示例：主站 (Master) 仿真演示
 *
 * 演示内容：
 * - 初始化一个主站实例和一个本地从站实例（均为 RTU）
 * - 主站通过 send_cb/rcv_cb 走内存环回链路
 * - 执行写单寄存器、读保持寄存器、写多寄存器等主站 API
 *
 * 编译：
 *   cd samples && make make EXAMPLE=master 或 make debug EXAMPLE=master
 * 运行：
 *   ./ymodbus_master_sample
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <ymodbus_core.h>
#include <ymodbus_master.h>
#include <ymodbus_registers.h>
#include <ymodbus_rtu.h>
#include <ymodbus_slave.h>

#define YMODBUS_LOG_TAG "ymodbus.master.sample"
#include <ymodbus_log.h>

#define SLAVE_ADDR         1
#define HOLDING_START_ADDR 0
#define HOLDING_QUANTITY   32

struct loopback_bus {
    struct ymodbus *slave_mb;
    uint8_t slave_resp[YMODBUS_RTU_ADU_MAX_LENGTH];
    uint16_t slave_resp_len;
};

static struct ymodbus mb_master;
static struct ymodbus mb_slave_link;
static uint8_t master_buf[YMODBUS_RTU_ADU_MAX_LENGTH];
static uint8_t slave_buf[YMODBUS_RTU_ADU_MAX_LENGTH];
static struct ymodbus_slave slave;
static uint16_t holding_regs[HOLDING_QUANTITY];
static struct loopback_bus sim_bus;

static struct ymodbus_registers reg_holding = {
    .start_addr = HOLDING_START_ADDR,
    .end_addr = HOLDING_START_ADDR + HOLDING_QUANTITY - 1,
    .regs = holding_regs,
    .read = NULL,
    .write = NULL,
    .is_static = false,
    .list = { NULL },
};

static void dump_regs(const char *title, const uint16_t *regs, uint16_t quantity)
{
    uint16_t i;
    printf("%s", title);
    for (i = 0; i < quantity; i++) {
        printf(" 0x%04X", regs[i]);
    }
    printf("\n");
}

/* 从站 send_cb：将响应帧保存到内存总线，供主站 rcv_cb 读取 */
static int slave_send_cb(void *data, void *req_buf, uint16_t req_len)
{
    struct loopback_bus *bus = (struct loopback_bus *)data;

    if (!bus || !req_buf)
        return -EINVAL;
    if (req_len > sizeof(bus->slave_resp))
        return -EMSGSIZE;

    memcpy(bus->slave_resp, req_buf, req_len);
    bus->slave_resp_len = req_len;
    return (int)req_len;
}

/* 主站 send_cb：把请求帧“发到”本地从站处理 */
static int master_send_cb(void *data, void *req_buf, uint16_t req_len)
{
    struct loopback_bus *bus = (struct loopback_bus *)data;
    uint16_t resp_len = 0;
    int ret;

    if (!bus || !bus->slave_mb || !req_buf)
        return -EINVAL;
    if (req_len > bus->slave_mb->bufsz)
        return -EMSGSIZE;

    memcpy(bus->slave_mb->buf, req_buf, req_len);
    bus->slave_resp_len = 0;

    ret = ymodbus_slave_request_handle(bus->slave_mb, req_len, &resp_len);
    if (ret)
        return ret;
    if (bus->slave_resp_len == 0 || bus->slave_resp_len != resp_len)
        return -EIO;

    return (int)req_len;
}

/* 主站 rcv_cb：从内存总线拿从站回包 */
static int master_rcv_cb(void *data, void *buf, uint16_t bufsz)
{
    struct loopback_bus *bus = (struct loopback_bus *)data;
    uint16_t len;

    if (!bus || !buf)
        return -EINVAL;
    if (bus->slave_resp_len == 0)
        return -ENODATA;
    if (bufsz < bus->slave_resp_len)
        return -EMSGSIZE;

    len = bus->slave_resp_len;
    memcpy(buf, bus->slave_resp, len);
    bus->slave_resp_len = 0;
    return (int)len;
}

int main(void)
{
    uint16_t rd_buf[4] = {0};
    uint16_t wr_buf[2] = {0xABCD, 0x55AA};
    int ret;
    uint16_t i;

    printf("=== ymodbus Linux sample (Master loopback simulation) ===\n");

    for (i = 0; i < HOLDING_QUANTITY; i++)
        holding_regs[i] = (uint16_t)(0x1000 + i);

    memset(&sim_bus, 0, sizeof(sim_bus));

    ret = ymodbus_init("mb_slave_link", &mb_slave_link, YMODBUS_TYPE_RTU, slave_buf, sizeof(slave_buf), NULL, slave_send_cb, &sim_bus);
    if (ret) {
        LOG_E("init slave link failed: %d", ret);
        return 1;
    }

    ret = ymodbus_slave_init(&slave, "slave1", &mb_slave_link, SLAVE_ADDR);
    if (ret) {
        LOG_E("init slave failed: %d", ret);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }

    ret = ymodbus_registers_add(&slave, &reg_holding, YMODBUS_REGISTERS_TYPE_HOLDING_REGISTERS);
    if (ret) {
        LOG_E("add holding registers failed: %d", ret);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }

    sim_bus.slave_mb = &mb_slave_link;

    ret = ymodbus_init("mb_master", &mb_master, YMODBUS_TYPE_RTU, master_buf, sizeof(master_buf), master_rcv_cb, master_send_cb, &sim_bus);
    if (ret) {
        LOG_E("init master failed: %d", ret);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }

    dump_regs("Initial holding[0..3]:", holding_regs, 4);

    ret = ymodbus_master_write_single_register(SLAVE_ADDR, &mb_master, 1, 0x1234);
    if (ret) {
        LOG_E("write single register failed: %d", ret);
        ymodbus_detach(&mb_master);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }

    ret = ymodbus_master_read_holding_registers(SLAVE_ADDR, &mb_master, 0, 4, rd_buf);
    if (ret) {
        LOG_E("read holding registers failed: %d", ret);
        ymodbus_detach(&mb_master);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }
    dump_regs("After write single, read[0..3]:", rd_buf, 4);

    ret = ymodbus_master_write_multiple_registers(SLAVE_ADDR, &mb_master, 2, 2, wr_buf);
    if (ret) {
        LOG_E("write multiple registers failed: %d", ret);
        ymodbus_detach(&mb_master);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }

    ret = ymodbus_master_read_holding_registers(SLAVE_ADDR, &mb_master, 0, 4, rd_buf);
    if (ret) {
        LOG_E("read holding registers failed: %d", ret);
        ymodbus_detach(&mb_master);
        ymodbus_detach(&mb_slave_link);
        return 1;
    }
    dump_regs("After write multiple, read[0..3]:", rd_buf, 4);

    ymodbus_detach(&mb_master);
    ymodbus_detach(&mb_slave_link);

    printf("=== done ===\n");
    return 0;
}
