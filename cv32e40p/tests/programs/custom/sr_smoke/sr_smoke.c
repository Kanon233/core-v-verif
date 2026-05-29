#include <stdint.h>

#define SR_CFG     0x10
#define SR_ADDR    0x11
#define SR_START   0x12
#define SR_STATUS  0x13
#define SR_METRIC  0x14
#define SR_DESC    0x15
#define SR_PERF    0x16

#define SR_CMD_IMM(FUNCT7, RS1, RS2)                                      \
  ({                                                                       \
    uint32_t rd_val;                                                       \
    uint32_t rs1_val = (uint32_t)(RS1);                                    \
    uint32_t rs2_val = (uint32_t)(RS2);                                    \
    asm volatile (".insn r 0x77, 0, %3, %0, %1, %2"                       \
                  : "=r"(rd_val)                                          \
                  : "r"(rs1_val), "r"(rs2_val), "i"(FUNCT7));            \
    rd_val;                                                               \
  })

static inline uint32_t sr_cmd(uint8_t funct7, uint32_t rs1, uint32_t rs2) {
  switch (funct7) {
    case SR_CFG:    return SR_CMD_IMM(SR_CFG, rs1, rs2);
    case SR_ADDR:   return SR_CMD_IMM(SR_ADDR, rs1, rs2);
    case SR_START:  return SR_CMD_IMM(SR_START, rs1, rs2);
    case SR_STATUS: return SR_CMD_IMM(SR_STATUS, rs1, rs2);
    case SR_METRIC: return SR_CMD_IMM(SR_METRIC, rs1, rs2);
    case SR_DESC:   return SR_CMD_IMM(SR_DESC, rs1, rs2);
    case SR_PERF:   return SR_CMD_IMM(SR_PERF, rs1, rs2);
    default:        return 0xffffffffu;
  }
}

volatile uint32_t sr_smoke_status;
volatile uint32_t sr_smoke_total_cycles;
volatile uint32_t sr_smoke_busy_cycles;

int main(void) {
  uint32_t cfg = (1u & 0x3u) | ((0u & 0x1u) << 2) | ((4u & 0xffu) << 3);
  sr_cmd(SR_CFG, cfg, 0);

  sr_cmd(SR_ADDR, 0x20u | (0x80u << 16), 0);
  sr_cmd(SR_DESC, 0x24051713u, 0x05440516u);
  sr_cmd(SR_START, 11u | (0xffu << 16), 0);

  uint32_t status;
  int timeout = 1000000;
  do {
    status = sr_cmd(SR_STATUS, 0, 0);
    timeout--;
  } while ((status & 0x1u) && timeout > 0);

  uint32_t total_cycles = sr_cmd(SR_PERF, 0, 0);
  uint32_t busy_cycles  = sr_cmd(SR_PERF, 1, 0);

  sr_smoke_status = status;
  sr_smoke_total_cycles = total_cycles;
  sr_smoke_busy_cycles = busy_cycles;

  return (status & 0x1u) ? 1 : 0;
}
