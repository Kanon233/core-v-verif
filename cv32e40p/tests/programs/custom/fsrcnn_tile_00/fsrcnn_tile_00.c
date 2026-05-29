#include <stdint.h>

#define SR_CMD(F7, RS1, RS2) ({ uint32_t _rd; \
    asm volatile(".insn r 0x77,0,%3,%0,%1,%2" \
                 : "=r"(_rd) : "r"(RS1), "r"(RS2), "i"(F7)); _rd; })

static const uint32_t fsrcnn_desc_word0[9] = {
    5181440u,
    5713921u,
    6246402u,
    5730307u,
    6246404u,
    5730309u,
    5197830u,
    6234119u,
    28271624u
};

static const uint32_t fsrcnn_desc_word1[9] = {
    9779201u,
    1117240u,
    5442572u,
    5442572u,
    5442572u,
    5442572u,
    1128460u,
    9765944u,
    1114372u
};

volatile uint32_t fsrcnn_status;
volatile uint32_t fsrcnn_perf[7];
volatile uint32_t fsrcnn_done_marker;

int main(void) {
    /* Wait for sr_ddr_preload to finish (initial block, ~thousands of cycles
       depending on preload size). 30k nops is comfortably above the 998-line
       FSRCNN preload duration. */
    for (volatile int i = 0; i < 30000; i++) { __asm__ volatile ("nop"); }

    /* CFG: mode=0, relu=0, num_stripes=0, layer_cfg=35 */
    SR_CMD(0x10, (0u) | ((0u) << 2) | ((0u) << 3),
                 35u);

    /* ADDR: src=16, dst=1024, weight=22000 */
    SR_CMD(0x11, 16u | (1024u << 16), 22000u);

    /* DESC: push 9 descriptor pairs */
    for (int i = 0; i < 9; i++) {
        SR_CMD(0x15, fsrcnn_desc_word0[i], fsrcnn_desc_word1[i]);
    }

    /* START: patch_id=401, launch_token=255 */
    SR_CMD(0x12, 401u | (255u << 16), 0);

    /* Poll status until done (bit 1 set). bit0=busy, bit1=run_done_seen, bit2=error. */
    uint32_t st;
    int timeout = 200000000;
    do {
        st = SR_CMD(0x13, 0, 0);
        timeout--;
    } while (((st & 2u) == 0u) && timeout > 0);

    fsrcnn_status = st;
    for (int i = 0; i < 7; i++) {
        fsrcnn_perf[i] = SR_CMD(0x16, (uint32_t)i, 0);
    }
    fsrcnn_done_marker = 0xDEADBEEFu;

    /* Hold for sr_ddr_dump to complete: 196 words * ~3 cycles = ~600 cycles.
       8000 nops is plenty. */
    for (volatile int i = 0; i < 8000; i++) { __asm__ volatile ("nop"); }

    /* Return 1 only on error (bit 2). bit 0 (busy) at this point should be 0
       since the run completed. */
    return (st & 4u) ? 1 : 0;
}
