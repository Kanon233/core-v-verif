#include <stdint.h>

#define SR_CMD(F7, RS1, RS2) ({ uint32_t _rd; \
    asm volatile(".insn r 0x77,0,%3,%0,%1,%2" \
                 : "=r"(_rd) : "r"(RS1), "r"(RS2), "i"(F7)); _rd; })

static const uint32_t abpn_desc_word0[10] = {
    5179392u,
    5711873u,
    5195778u,
    5711875u,
    5195780u,
    5711877u,
    6242310u,
    6750215u,
    5997320u,
    28271625u,
};

static const uint32_t abpn_desc_word1[10] = {
    5446659u,
    5446684u,
    5446684u,
    5446684u,
    5446684u,
    5446684u,
    5442588u,
    1117187u,
    1117196u,
    1114892u,
};

volatile uint32_t abpn_status;
volatile uint32_t abpn_perf[7];
volatile uint32_t abpn_done_marker;

int main(void) {
    /* sr_ddr_preload runs in initial block (~11k cycles for 5523 words, no fetch gate). Spin
       at startup so cv32e40p doesn't issue START before preload completes. */
    for (volatile int i = 0; i < 20000; i++) { __asm__ volatile ("nop"); }

    SR_CMD(0x10, 0, 0);
    SR_CMD(0x11, 16u | (4096u << 16), 22000u);
    for (int i = 0; i < 10; i++) {
        SR_CMD(0x15, abpn_desc_word0[i], abpn_desc_word1[i]);
    }
    SR_CMD(0x12, 8000u | (255u << 16), 0);

    uint32_t st;
    int timeout = 100000000;
    do {
        st = SR_CMD(0x13, 0, 0);
        timeout--;
    } while (((st & 2u) == 0u) && timeout > 0);

    abpn_status = st;
    for (int i = 0; i < 7; i++) {
        abpn_perf[i] = SR_CMD(0x16, (uint32_t)i, 0);
    }
    abpn_done_marker = 0xDEADBEEFu;
    /* Hold ~5000 cycles so testbench sr_ddr_dump (588 words * ~3 cyc = ~1800 cyc) finishes
       before main returns and triggers $finish. */
    for (volatile int i = 0; i < 5000; i++) { __asm__ volatile ("nop"); }
    return (st & 1u) ? 1 : 0;
}
