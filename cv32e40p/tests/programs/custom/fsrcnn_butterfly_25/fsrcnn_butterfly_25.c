#include <stdint.h>

#define SR_CMD(F7, RS1, RS2) ({ uint32_t _rd; \
    asm volatile(".insn r 0x77,0,%3,%0,%1,%2" \
                 : "=r"(_rd) : "r"(RS1), "r"(RS2), "i"(F7)); _rd; })

#define N_TILES 25
#define N_DESC 9

static const uint32_t fsrcnn_desc_word0[N_DESC] = {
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

static const uint32_t fsrcnn_desc_word1[N_DESC] = {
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

volatile uint32_t fsrcnn_status[N_TILES];
volatile uint32_t fsrcnn_done_marker;

int main(void) {
    /* Wait for sr_ddr_preload of all 25 tiles + weights (~25k lines). 60k nops headroom. */
    for (volatile int i = 0; i < 60000; i++) { __asm__ volatile ("nop"); }

    for (uint32_t t = 0; t < N_TILES; t++) {
        uint32_t src_base = 16u + t * 196u;
        uint32_t dst_base = 0x2000u + t * 196u;

        /* CFG (clears descriptor list): mode=0, layer_cfg=35 */
        SR_CMD(0x10, 0u, 35u);

        /* ADDR: src/dst per-tile, weight shared at 22000 */
        SR_CMD(0x11, src_base | (dst_base << 16), 22000u);

        /* DESC: re-push N_DESC descriptors */
        for (int j = 0; j < N_DESC; j++) {
            SR_CMD(0x15, fsrcnn_desc_word0[j], fsrcnn_desc_word1[j]);
        }

        /* START: patch_id = 401 + t, launch_token = 255 */
        SR_CMD(0x12, (401u + t) | (255u << 16), 0u);

        /* Poll workaround for rv_ctrl_frontend stale-done race
           (Codex diagnosis: top_done from prior tile re-latches run_done_seen
            in the START command cycle before delayed start_pulse clears done_q).
           1) Wait busy=1 (run actually launched)
           2) Wait busy=0 (run actually complete) */
        uint32_t st;
        int timeout;
        timeout = 2000000;
        do {
            st = SR_CMD(0x13, 0, 0);
            timeout--;
        } while (((st & 1u) == 0u) && timeout > 0);
        timeout = 200000000;
        do {
            st = SR_CMD(0x13, 0, 0);
            timeout--;
        } while (((st & 1u) != 0u) && timeout > 0);

        fsrcnn_status[t] = st;
    }

    fsrcnn_done_marker = 0xDEADBEEFu;

    /* Hold long enough for 4900-word DDR dump + drain after last real done.
       (4900 words * 3 cyc + 500 drain = ~15.2k cyc; 200000 nops at ~4 cyc each
        = 800k cyc, comfortably above the dump window.) */
    for (volatile int i = 0; i < 200000; i++) { __asm__ volatile ("nop"); }
    return 0;
}
