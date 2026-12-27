#define EVOLVE_LIB
#include "../src/evolve.c"
#include <assert.h>

int main(void) {
    /* 1. Enable basic instruction set */
    for (const char *p = "<>{}-+.,[]km"; *p; p++) has[(uint8_t)*p] = 1;

    /* 2. match() circular & mirror symmetry */
    uint8_t a[L], b[L];
    for (int i = 0; i < L; i++) a[i] = (uint8_t)i;
    for (int i = 0; i < L; i++) b[i] = (uint8_t)((i + 17) % L);
    assert(match(a, b) == L);
    for (int i = 0; i < L; i++) b[i] = (uint8_t)(L - 1 - i);
    assert(match(a, b) == L);

    /* 3. fertility() rejects uniform blank paint */
    uint8_t blank[L] = {0};
    assert(fertility(blank) == 0.0);

    /* 4. compute_era() classification */
    uint8_t stone[L] = {'.', '>', '{', '}'};
    assert(compute_era(stone) == 1);

    uint8_t bronze[L];
    memset(bronze, '.', L);
    memcpy(bronze, "<>{}-+.,[]", 10);
    assert(compute_era(bronze) == 2 || compute_era(bronze) == 3);

    uint8_t ai[L];
    memset(ai, '>', L);
    memcpy(ai, "<>{}-+.,[][]km", 14);
    assert(compute_era(ai) == 4);

    /* 5. Earth mask & Ice-Age bridge dilation */
    earth = 1;
    int land_cnt = 0;
    for (int i = 0; i < N; i++)
        if ((earth_mask[i >> 3] >> (i & 7)) & 1) land_cnt++;
    assert(land_cnt == 27657);

    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            int near = 0;
            for (int dy = -3; dy <= 3 && !near; dy++) {
                int ny = y + dy;
                if (ny < 0 || ny >= H) continue;
                for (int dx = -3; dx <= 3 && !near; dx++) {
                    if (dx * dx + dy * dy > 10) continue;
                    int nx = (x + dx + W) & (W - 1);
                    int idx = ny * W + nx;
                    if ((earth_mask[idx >> 3] >> (idx & 7)) & 1) near = 1;
                }
            }
            if (near) { int idx = y * W + x; bridge_mask[idx >> 3] |= (uint8_t)(1 << (idx & 7)); }
        }
    }
    int bridge_cnt = 0;
    bridge = 1;
    for (int i = 0; i < N; i++) bridge_cnt += is_land(i);
    assert(bridge_cnt > land_cnt);

    /* 6. Kin-sense (k) and memory (m) opcodes */
    uint8_t t[2 * L];
    memset(t, 'A', L);
    memset(t + L, 'A', L);
    t[0] = 'k'; t[1] = '>'; t[2] = 'm';
    uint8_t cell_mem = 42;
    run_tape(t, &cell_mem);
    assert(t[0] == 61);      /* 61 of 64 bytes matched neighbor */
    assert(t[1] == 42);      /* loaded persistent memory 42 */
    assert(cell_mem == '>'); /* stored old t[1] into memory */

    printf("All E.V.O.L.V.E unit tests passed (land=%d, bridge=%d).\n", land_cnt, bridge_cnt);
    return 0;
}
