/* E.V.O.L.V.E - write the physics, then see whether life starts.
 * C99 + pthreads. No dependencies, no network.
 * build: cc -O3 -std=c99 evolve.c -o evolve -lpthread -lm
 * run:   ./evolve rules.txt [first_seed] [last_seed] */
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "earth.h"

#define W 512
#define H 256
#define N (W * H)
#define L 64
#define MAXT 64

static uint8_t soup[N][L], mem[N], bridge_mask[N / 8];
static int order[N], land_idx[N], nland = 0;
static int nthreads, max_epochs = 3000, steps = 8192, spatial = 0, earth = 0, sense = 0, bridge = 0, paused = 0, delay_ms = 25;
static double mutation = 0.00024;
static char ops[64] = "<>{}-+.,[]";
static uint8_t has[256];
static volatile sig_atomic_t stop;

static inline int is_land(int idx) {
    if (!earth) return 1;
    if ((earth_mask[idx >> 3] >> (idx & 7)) & 1) return 1;
    return bridge && ((bridge_mask[idx >> 3] >> (idx & 7)) & 1);
}

static uint64_t rnd(uint64_t *s) {
    uint64_t z = (*s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void run_tape(uint8_t *t, uint8_t *mx) {
    int ip = 0, a = 0, b = 0, d;
    for (int n = 0; n < steps && ip >= 0 && ip < 2 * L; n++, ip++) {
        if (!has[t[ip]]) continue;
        switch (t[ip]) {
        case '<': a = (a - 1) & 127; break;
        case '>': a = (a + 1) & 127; break;
        case '{': b = (b - 1) & 127; break;
        case '}': b = (b + 1) & 127; break;
        case '-': t[a]--; break;
        case '+': t[a]++; break;
        case '.': t[b] = t[a]; break;
        case ',': t[a] = t[b]; break;
        case 'x': { uint8_t v = t[a]; t[a] = t[b]; t[b] = v; } break; /* swap */
        case '^': t[b] ^= t[a]; break;                                /* xor  */
        case 's': { int v = a; a = b; b = v; } break;           /* trade heads */
        case 'j': a = t[a] & 127; break;                        /* data jump   */
        case 'k': {                                             /* kin-sense   */
            int sim = 0;
            for (int i = 0; i < L; i++) sim += (t[i] == t[L + i]);
            t[a] = (uint8_t)sim;
        } break;
        case 'm': if (mx) { uint8_t v = t[a]; t[a] = *mx; *mx = v; } break; /* memory */
        case '[':
            if (!t[a]) {
                for (d = 1; d && ++ip < 2 * L;) d += (t[ip] == '[') - (t[ip] == ']');
                if (d) return;
            }
            break;
        case ']':
            if (t[a]) {
                for (d = 1; d && --ip >= 0;) d += (t[ip] == ']') - (t[ip] == '[');
                if (d) return;
            }
            break;
        }
    }
}

static void run(uint8_t *t) { run_tape(t, NULL); }

static int step_dir, step_off, step_flip, active_spatial;

static void pair_exec(int idx1, int idx2, int flip) {
    if (active_spatial && (!is_land(idx1) || !is_land(idx2))) return;
    int i1 = flip ? idx2 : idx1, i2 = flip ? idx1 : idx2;
    uint8_t t[2 * L];
    memcpy(t, soup[i1], L); memcpy(t + L, soup[i2], L);
    run_tape(t, &mem[i1]);
    memcpy(soup[i1], t, L); memcpy(soup[i2], t + L, L);
}

static void *worker(void *arg) {
    int tid = (int)(intptr_t)arg;
    if (!active_spatial) {
        for (int p = tid; p < N / 2; p += nthreads)
            pair_exec(order[2 * p], order[2 * p + 1], 0);
        return NULL;
    }
    int off = step_off;
    if (step_dir == 0) {
        for (int p = tid; p < N / 2; p += nthreads) {
            int y = p / (W / 2), x = (p % (W / 2)) * 2 + off;
            int x1 = x & (W - 1), x2 = (x + 1) & (W - 1);
            pair_exec(y * W + x1, y * W + x2, (x ^ y ^ step_flip) & 1);
        }
    } else if (step_dir == 1) {
        for (int p = tid; p < N / 2; p += nthreads) {
            int x = p % W, y = (p / W) * 2 + off;
            int y1 = y & (H - 1), y2 = (y + 1) & (H - 1);
            pair_exec(y1 * W + x, y2 * W + x, (x ^ y ^ step_flip) & 1);
        }
    } else {
        int dx = step_dir == 2 ? 1 : -1;
        for (int p = tid; p < N / 2; p += nthreads) {
            int x = p % W, y = (p / W) * 2 + off;
            int y1 = y & (H - 1), y2 = (y + 1) & (H - 1);
            int x2 = (x + dx + W) & (W - 1);
            pair_exec(y1 * W + x, y2 * W + x2, (x ^ y ^ step_flip) & 1);
        }
    }
    return NULL;
}

static void step(uint64_t *s) {
    pthread_t th[MAXT];
    if (!active_spatial) {
        for (int i = N - 1; i > 0; i--) {
            int j = (int)(rnd(s) % (unsigned)(i + 1)), v = order[i];
            order[i] = order[j]; order[j] = v;
        }
    } else {
        uint64_t r = rnd(s);
        step_dir = (int)(r & 3);
        step_off = (int)((r >> 2) & 1);
        step_flip = (int)((r >> 3) & 1);
    }
    for (int i = 0; i < nthreads; i++)
        if (pthread_create(&th[i], NULL, worker, (void *)(intptr_t)i)) { perror("thread"); exit(1); }
    for (int i = 0; i < nthreads; i++) pthread_join(th[i], NULL);
    for (int m = 0; m < (int)(N * L * mutation); m++) {
        uint64_t r = rnd(s);
        int cell = (int)((r >> 16) % N);
        if (active_spatial && !is_land(cell)) continue;
        soup[cell][r % L] = (uint8_t)(r >> 40);
    }
}

static int match(const uint8_t *p, const uint8_t *c) {
    int best = 0;
    for (int r = 0; r < L; r++) {
        int f = 0, v = 0;
        for (int i = 0; i < L; i++) { f += c[i] == p[(i + r) % L]; v += c[i] == p[(r - i + L) % L]; }
        if (f > best) best = f;
        if (v > best) best = v;
    }
    return best;
}

/* life = a program whose grandchildren, grown on random food, still resemble it */
static double fertility(const uint8_t *g) {
    int seen[256] = {0}, kinds = 0, ok = 0;
    for (int i = 0; i < L; i++) kinds += !seen[g[i]]++;
    if (kinds < 12) return 0;
    uint64_t s = 99;
    for (int k = 0; k < 20; k++) {
        uint8_t t[2 * L], u[2 * L];
        memcpy(t, g, L);
        for (int i = 0; i < L; i++) t[L + i] = (uint8_t)rnd(&s);
        run(t);
        memcpy(u, t + L, L);
        for (int i = 0; i < L; i++) u[L + i] = (uint8_t)rnd(&s);
        run(u);
        ok += match(g, u + L) >= 48;
    }
    return ok / 20.0;
}

static int sample_cell(int i, int total) {
    if (active_spatial && earth && nland > 0)
        return land_idx[(int)(((long long)i * nland) / total)];
    return i * (N / total);
}

static double census(uint8_t *champ) {
    int alive = 0;
    double best = 0;
    for (int i = 0; i < 500; i++) {
        int idx = sample_cell(i, 500);
        double v = fertility(soup[idx]);
        alive += v > 0.25;
        if (v > best) { best = v; memcpy(champ, soup[idx], L); }
    }
    return alive / 500.0;
}

struct Save { char ops[64]; double mutation; int steps, epoch, spatial, earth; uint64_t seed, rng; };

static void checkpoint(struct Save *h) {
    FILE *f = fopen("checkpoint.tmp", "wb");
    if (!f) return;
    int ok = fwrite(h, sizeof *h, 1, f) == 1 && fwrite(soup, sizeof soup, 1, f) == 1 &&
             fwrite(order, sizeof order, 1, f) == 1;
    ok &= fclose(f) == 0;
    if (ok) rename("checkpoint.tmp", "checkpoint.bin");
}

static int restore(struct Save *h, uint64_t seed) {
    struct Save d;
    FILE *f = fopen("checkpoint.bin", "rb");
    if (!f) return 0;
    int ok = fread(&d, sizeof d, 1, f) == 1 && d.seed == seed && d.steps == steps &&
             d.spatial == spatial && d.earth == earth && !strncmp(d.ops, ops, 64) &&
             fread(soup, sizeof soup, 1, f) == 1 && fread(order, sizeof order, 1, f) == 1;
    fclose(f);
    if (ok) *h = d;
    return ok;
}

/* ---- macro signature: 0=ocean, 1=empty land, 2..255=living clan ---- */
static void build_macro(uint8_t *out) {
    for (int i = 0; i < N; i++) {
        if (earth && !is_land(i)) { out[i] = 0; continue; }
        const uint8_t *g = soup[i];
        int seen[256] = {0}, kinds = 0;
        uint32_t h = 2166136261u;
        for (int j = 0; j < L; j++) {
            uint8_t b = g[j];
            kinds += !seen[b]++;
            if (has[b]) { h ^= b; h *= 16777619u; }
        }
        if (kinds < 12) out[i] = 1;
        else {
            uint8_t c = (uint8_t)((h ^ (h >> 8) ^ (h >> 16)) & 0xFF);
            out[i] = c >= 2 ? c : 2;
        }
    }
}

static void save_moment(int epoch, const char *label) {
    static int nmoments = 0;
    if (nmoments >= 24) return;
    char fname[64];
    snprintf(fname, sizeof fname, "moment-%d.bin", epoch);
    FILE *f = fopen(fname, "wb");
    if (f) {
        uint8_t *mac = malloc(N);
        if (mac) {
            build_macro(mac);
            if (fwrite(mac, 1, N, f) != N) { /* best-effort snapshot */ }
            free(mac);
        }
        fclose(f);
    }
    if ((f = fopen("moments.csv", "a"))) {
        fprintf(f, "%d,%s\n", epoch, label);
        fclose(f);
    }
    nmoments++;
}

/* ---- afterlife: clans, tech tiers, hijackers ---- */
#define MAXS 256
#define SAMPLE 500
static int afterlife;
static struct Life {
    uint64_t seed; char ops[64]; int born, n, ruler_id, next_id, max_era;
    struct { uint8_t g[L]; int id, parent, parent_id, named, extinct, gone, peak, hijacked, era; } sp[MAXS];
} life;

static int compute_era(const uint8_t *g) {
    int seen[256] = {0}, distinct_ops = 0, active = 0, loops = 0, ext = 0;
    for (int i = 0; i < L; i++) {
        uint8_t b = g[i];
        if (!has[b]) continue;
        active++;
        if (!seen[b]++) distinct_ops++;
        if (b == '[') loops++;
        if (b == 'x' || b == '^' || b == 's' || b == 'j' || b == 'k' || b == 'm') ext++;
    }
    if (distinct_ops >= 8 && active >= 26 && (loops >= 2 || ext >= 1)) return 4; /* AI Age */
    if (distinct_ops >= 7 && active >= 18) return 3; /* Industrial Age */
    if (distinct_ops >= 5 && active >= 10 && loops >= 1) return 2; /* Bronze Age */
    return 1; /* Stone Age */
}

static const char *era_name(int e) {
    switch (e) {
    case 4: return "AI Age";
    case 3: return "Industrial Age";
    case 2: return "Bronze Age";
    default: return "Stone Age";
    }
}

static void note(int epoch, const char *fmt, int a, int b) {
    FILE *f = fopen("events.log", "a");
    char msg[160];
    snprintf(msg, sizeof msg, fmt, a, b);
    printf("  >> %s\n", msg);
    if (f) { fprintf(f, "world %llu, round %d: %s\n", (unsigned long long)life.seed, epoch, msg); fclose(f); }
}

static int find_by_id(int id) {
    if (!id) return -1;
    for (int k = 0; k < life.n; k++)
        if (life.sp[k].named && life.sp[k].id == id) return k;
    return -1;
}

static void track(int epoch) {
    int count[MAXS] = {0};
    static int dead[SAMPLE];
    int ndead = 0;
    for (int i = 0; i < SAMPLE; i++) {
        int idx = sample_cell(i, SAMPLE);
        uint8_t *p = soup[idx];
        if (fertility(p) <= 0.25) { dead[ndead++] = idx; continue; }
        int best = -1, score = 0;
        for (int k = 0; k < life.n; k++) {
            int m = match(life.sp[k].g, p);
            if (m > score) { score = m; best = k; }
        }
        if (score < 48) {
            int k = -1;
            if (life.n < MAXS) k = life.n++;
            else {
                for (int j = 0; j < MAXS && k < 0; j++) if (!life.sp[j].named && !count[j]) k = j;
                for (int j = 0; j < MAXS && k < 0; j++) if (life.sp[j].extinct && life.sp[j].peak < 25) k = j;
            }
            if (k < 0) continue;
            memset(&life.sp[k], 0, sizeof life.sp[k]);
            memcpy(life.sp[k].g, p, L);
            life.sp[k].parent = score >= 24 && best != k ? best : -1;
            best = k;
        }
        count[best]++;
    }
    int top = -1;
    FILE *f = fopen("life.csv", "a");
    for (int k = 0; k < life.n; k++) {
        if (count[k] > life.sp[k].peak) life.sp[k].peak = count[k];
        if (!life.sp[k].named && count[k] >= 10) {
            life.sp[k].named = 1;
            life.sp[k].id = life.next_id++;
            life.sp[k].era = compute_era(life.sp[k].g);
            int p = life.sp[k].parent;
            life.sp[k].parent_id = (p >= 0 && life.sp[p].named) ? life.sp[p].id : 0;
            if (life.sp[k].parent_id)
                note(epoch, "Clan %d emerged from Clan %d", life.sp[k].id, life.sp[k].parent_id);
            else
                note(epoch, "Clan %d emerged%.0d", life.sp[k].id, 0);
            if (life.sp[k].era > life.max_era) {
                life.max_era = life.sp[k].era;
                if (life.max_era >= 2) {
                    char msg[96];
                    snprintf(msg, sizeof msg, "Clan %d reached the %s", life.sp[k].id, era_name(life.max_era));
                    note(epoch, "Breakthrough: Clan %d reached Era %d", life.sp[k].id, life.max_era);
                    save_moment(epoch, msg);
                }
            }
            FILE *g = fopen("family.txt", "a");
            if (g) {
                fprintf(g, "world %llu species %d parent %d round %d era %d genome",
                        (unsigned long long)life.seed, life.sp[k].id, life.sp[k].parent_id, epoch, life.sp[k].era);
                for (int i = 0; i < L; i++) fprintf(g, " %02x", life.sp[k].g[i]);
                fputc('\n', g);
                fclose(g);
            }
        }
        if (!life.sp[k].named) continue;
        if (f) fprintf(f, "%llu,%d,%d,%d\n", (unsigned long long)life.seed, epoch, life.sp[k].id, count[k]);
        if (count[k]) {
            if (life.sp[k].extinct) {
                life.sp[k].extinct = 0;
                note(epoch, "Clan %d re-emerged%.0d", life.sp[k].id, 0);
            }
            life.sp[k].gone = 0;
        } else if (!life.sp[k].extinct && ++life.sp[k].gone >= 3) {
            life.sp[k].extinct = 1;
            note(epoch, "Clan %d went extinct%.0d", life.sp[k].id, 0);
        }
        if (count[k] && (top < 0 || count[k] > count[top])) top = k;
    }
    if (f) fclose(f);

    int ruler_slot = find_by_id(life.ruler_id);
    if (top >= 0 && life.sp[top].id != life.ruler_id && count[top] >= 25 &&
        (ruler_slot < 0 || count[top] > count[ruler_slot] * 5 / 4)) {
        if (life.ruler_id)
            note(epoch, "Clan %d conquered Clan %d", life.sp[top].id, life.ruler_id);
        life.ruler_id = life.sp[top].id;
        if (ruler_slot >= 0) {
            char lbl[96];
            snprintf(lbl, sizeof lbl, "Clan %d conquered Clan %d", life.sp[top].id, life.sp[ruler_slot].id);
            save_moment(epoch, lbl);
        }
    }
    if (top < 0) return;

    uint64_t r = (uint64_t)epoch;
    uint8_t t[2 * L], junk[L];
    int universal = 0, found = 0, best_hijack_idx = -1, best_hijack_rate = 0;
    for (int k = 0; k < 20; k++) {
        for (int i = 0; i < L; i++) junk[i] = t[i] = (uint8_t)rnd(&r);
        memcpy(t + L, life.sp[top].g, L);
        run(t);
        universal += match(junk, t + L) >= 48;
    }
    if (universal > 1) return;
    for (int d = 0; d < ndead; d++) {
        uint8_t *p = soup[dead[d]];
        int seen[256] = {0}, kinds = 0;
        for (int i = 0; i < L; i++) kinds += !seen[p[i]]++;
        if (kinds < 12 || match(life.sp[top].g, p) >= 40) continue;
        memcpy(t, p, L); memcpy(t + L, life.sp[top].g, L);
        run(t);
        if (match(p, t + L) >= 48) {
            found++;
            if (best_hijack_idx < 0 && fertility(p) == 0.0) {
                int h_ok = 0;
                for (int tr = 0; tr < 20; tr++) {
                    if (tr & 1) { memcpy(t, life.sp[top].g, L); memcpy(t + L, p, L); }
                    else { memcpy(t, p, L); memcpy(t + L, life.sp[top].g, L); }
                    run(t);
                    h_ok += match(p, (tr & 1) ? t : t + L) >= 48;
                }
                if (h_ok >= 10) { best_hijack_idx = dead[d]; best_hijack_rate = h_ok; }
            }
        }
    }
    if (found >= 5 && best_hijack_idx >= 0 && !life.sp[top].hijacked++) {
        note(epoch, "Confirmed hijacker using Clan %d (0%% alone, %d%% with host)",
             life.sp[top].id, best_hijack_rate * 5);
        FILE *hf = fopen("hijackers.txt", "a");
        if (hf) {
            fprintf(hf, "world %llu round %d host %d alone 0/20 host_copy %d/20 junk %d/20 genome",
                    (unsigned long long)life.seed, epoch, life.sp[top].id, best_hijack_rate, universal);
            for (int i = 0; i < L; i++) fprintf(hf, " %02x", soup[best_hijack_idx][i]);
            fputc('\n', hf);
            fclose(hf);
        }
    }
}

static void save_life(void) {
    FILE *f = fopen("life.tmp", "wb");
    if (!f) return;
    int ok = fwrite(&life, sizeof life, 1, f) == 1;
    ok &= fclose(f) == 0;
    if (ok) rename("life.tmp", "life.bin");
}

static void load_life(uint64_t seed) {
    static struct Life d;
    FILE *f = fopen("life.bin", "rb");
    int ok = f && fread(&d, sizeof d, 1, f) == 1 && d.seed == seed && !strncmp(d.ops, ops, 64);
    if (f) fclose(f);
    if (ok) life = d;
    else { memset(&life, 0, sizeof life); life.seed = seed; strcpy(life.ops, ops); life.born = -1; life.next_id = 1; }
}

static void publish(const struct Save *h, double alive) {
    FILE *f = fopen("snapshot.tmp", "wb");
    if (f) {
        int ok = 1;
        if (!active_spatial) ok = fwrite(soup, L, 1024, f) == 1024;
        else {
            for (int y = 0; y < 32 && ok; y++)
                ok &= fwrite(soup[y * W], L, 32, f) == 32;
        }
        ok &= fclose(f) == 0;
        if (ok) rename("snapshot.tmp", "snapshot.bin");
    }
    uint8_t *mac = malloc(N);
    if (mac) {
        build_macro(mac);
        if ((f = fopen("macro.tmp", "wb"))) {
            int ok = fwrite(mac, 1, N, f) == N;
            ok &= fclose(f) == 0;
            if (ok) rename("macro.tmp", "macro.bin");
        }
        free(mac);
    }
    if ((f = fopen("status.tmp", "w"))) {
        fprintf(f, "{\"ops\":\"%s\",\"seed\":%llu,\"epoch\":%d,\"max\":%d,\"alive\":%.3f,\"spatial\":%d,\"earth\":%d,\"bridge\":%d,\"paused\":%d,\"delay\":%d,\"era\":%d,\"mutation\":%.6f,\"ruler\":%d,\"time\":%lld}\n",
                ops, (unsigned long long)h->seed, h->epoch,
                afterlife && life.born >= 0 ? life.born + afterlife : max_epochs,
                alive, active_spatial, earth, bridge, paused, delay_ms, life.max_era, mutation, life.ruler_id, (long long)time(NULL));
        if (fclose(f) == 0) rename("status.tmp", "status.json");
    }
}

static void save_species_file(uint64_t seed, int born, const uint8_t *champ) {
    char name[80];
    snprintf(name, sizeof name, "species-%llu-%d.txt", (unsigned long long)seed, born);
    FILE *f = fopen(name, "w");
    if (!f) return;
    fprintf(f, "physics: %s mutation %g steps %d spatial %d earth %d\nborn: universe %llu, by epoch %d\ngenome:",
            ops, mutation, steps, spatial, earth, (unsigned long long)seed, born);
    for (int i = 0; i < L; i++) fprintf(f, " %02x", champ[i]);
    fprintf(f, "\ncode:   ");
    for (int i = 0; i < L; i++) fputc(has[champ[i]] ? champ[i] : '.', f);
    fputc('\n', f);
    fclose(f);
}

static void process_commands(struct Save *h, double alive) {
    FILE *f = fopen("cmd.txt", "r");
    if (!f) return;
    char line[128];
    int changed = 0;
    while (fgets(line, sizeof line, f)) {
        int x, y, r, sp_id, ms;
        double m;
        if (!strncmp(line, "PAUSE", 5)) { paused = 1; changed = 1; }
        else if (!strncmp(line, "RESUME", 6)) { paused = 0; changed = 1; }
        else if (!strncmp(line, "BRIDGE 1", 8)) { bridge = 1; note(h->epoch, "Ice Age: Land bridges opened%.0d", 0, 0); changed = 1; }
        else if (!strncmp(line, "BRIDGE 0", 8)) { bridge = 0; note(h->epoch, "Oceans rose: Land bridges closed%.0d", 0, 0); changed = 1; }
        else if (sscanf(line, "SPEED %d", &ms) == 1) {
            if (ms < 0) ms = 0;
            if (ms > 500) ms = 500;
            delay_ms = ms;
            changed = 1;
        } else if (sscanf(line, "MUT %lf", &m) == 1) {
            if (m >= 0 && m <= 0.05) { mutation = m; h->mutation = m; changed = 1; }
        } else if (sscanf(line, "KILL %d %d %d", &x, &y, &r) == 3) {
            if (r < 1) r = 1;
            if (r > 64) r = 64;
            for (int dy = -r; dy <= r; dy++) {
                int ny = y + dy;
                if (ny < 0 || ny >= H) continue;
                for (int dx = -r; dx <= r; dx++) {
                    if (dx * dx + dy * dy > r * r) continue;
                    int nx = (x + dx + W) & (W - 1);
                    int idx = ny * W + nx;
                    if (!is_land(idx)) continue;
                    memset(soup[idx], 0, L);
                }
            }
            note(h->epoch, "Death strike at (%d, %d)", x, y);
            changed = 1;
        } else if (sscanf(line, "SPAWN %d %d %d", &x, &y, &sp_id) == 3) {
            int slot = find_by_id(sp_id);
            if (slot < 0 && life.ruler_id) slot = find_by_id(life.ruler_id);
            for (int dy = -3; dy <= 3; dy++) {
                int ny = y + dy;
                if (ny < 0 || ny >= H) continue;
                for (int dx = -3; dx <= 3; dx++) {
                    if (dx * dx + dy * dy > 12) continue;
                    int nx = (x + dx + W) & (W - 1);
                    int idx = ny * W + nx;
                    if (!is_land(idx)) continue;
                    if (slot >= 0) memcpy(soup[idx], life.sp[slot].g, L);
                    else for (int j = 0; j < L; j++) soup[idx][j] = (uint8_t)rnd(&h->rng);
                }
            }
            note(h->epoch, "Seeded clan at (%d, %d)", x, y);
            changed = 1;
        }
    }
    fclose(f);
    remove("cmd.txt");
    if (changed) publish(h, alive);
}

#ifndef EVOLVE_LIB
static int already_done(uint64_t seed) {
    char line[256], want[160];
    FILE *f = fopen("results.csv", "r");
    if (!f) return 0;
    snprintf(want, sizeof want, "\"%s\",%g,%d,%llu,", ops, mutation, steps, (unsigned long long)seed);
    int found = 0;
    while (fgets(line, sizeof line, f)) found |= !strncmp(line, want, strlen(want));
    fclose(f);
    return found;
}

static void universe(uint64_t seed) {
    struct Save h;
    if (restore(&h, seed)) printf("universe %llu: resuming at epoch %d\n", (unsigned long long)seed, h.epoch);
    else {
        memset(&h, 0, sizeof h);
        strcpy(h.ops, ops);
        h.mutation = mutation; h.steps = steps; h.seed = seed; h.spatial = spatial; h.earth = earth;
        h.rng = seed * 0x2545F4914F6CDD1DULL;
        for (int i = 0; i < N; i++) {
            order[i] = i;
            for (int j = 0; j < L; j++) soup[i][j] = (uint8_t)rnd(&h.rng);
        }
    }
    uint8_t champ[L] = {0};
    double alive = 0;
    load_life(seed);
    int born = afterlife && h.epoch ? life.born : -1;
    if (!h.epoch) { life.born = -1; life.n = 0; life.ruler_id = 0; life.next_id = 1; life.max_era = 0; }
    active_spatial = (spatial == 1) || (spatial == 2 && born >= 0);
    if (sense && born >= 0) { has['k'] = 1; has['m'] = 1; }
    while (!stop && (born < 0 ? h.epoch < max_epochs : h.epoch < born + afterlife)) {
        process_commands(&h, alive);
        if (paused) { usleep(100000); continue; }
        step(&h.rng);
        h.epoch++;
        if (active_spatial && delay_ms > 0) usleep((useconds_t)delay_ms * 1000);
        if (h.epoch % 5 == 0 || h.epoch == 1) publish(&h, alive);
        if (h.epoch % 100 == 0) {
            alive = census(champ);
            printf("universe %llu  epoch %5d  alive %5.1f%%\n",
                   (unsigned long long)seed, h.epoch, alive * 100);
            fflush(stdout);
            if (born < 0 && alive >= 0.05) {
                born = life.born = h.epoch;
                if (spatial == 2) active_spatial = 1;
                if (sense) { has['k'] = 1; has['m'] = 1; }
                save_species_file(seed, born, champ);
                if (afterlife) save_moment(h.epoch, "First life emerged");
            }
            checkpoint(&h);
        }
        if (afterlife && born >= 0 && h.epoch % 50 == 0) { track(h.epoch); save_life(); checkpoint(&h); }
    }
    if (stop) { checkpoint(&h); return; }
    FILE *f = fopen("results.csv", "a");
    if (f) {
        fprintf(f, "\"%s\",%g,%d,%llu,%d,%.3f\n", ops, mutation, steps,
                (unsigned long long)seed, born, alive);
        fclose(f);
    }
    if (born >= 0) {
        save_species_file(seed, born, champ);
        printf("\n*** LIFE in universe %llu at epoch %d ***\n\n", (unsigned long long)seed, born);
    }
    remove("checkpoint.bin");
    remove("life.bin");
}

static void on_signal(int s) { (void)s; stop = 1; }

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!f) { fprintf(stderr, "usage: %s rules.txt [first_seed] [last_seed]\n", argv[0]); return 1; }
    char line[128];
    while (fgets(line, sizeof line, f)) {
        sscanf(line, "ops = %63s", ops);
        sscanf(line, "mutation = %lf", &mutation);
        sscanf(line, "steps = %d", &steps);
        sscanf(line, "epochs = %d", &max_epochs);
        sscanf(line, "afterlife = %d", &afterlife);
        sscanf(line, "spatial = %d", &spatial);
        sscanf(line, "earth = %d", &earth);
        sscanf(line, "sense = %d", &sense);
    }
    fclose(f);
    if (mutation < 0 || mutation > 1 || steps < 1) { fprintf(stderr, "bad rules\n"); return 1; }
    for (const char *p = ops; *p; p++) {
        if (!strchr("<>{}-+.,[]x^sjkm", *p)) { fprintf(stderr, "unknown op '%c'\n", *p); return 1; }
        has[(uint8_t)*p] = 1;
    }
    for (int i = 0; i < N; i++)
        if ((earth_mask[i >> 3] >> (i & 7)) & 1) land_idx[nland++] = i;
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
            if (near) {
                int idx = y * W + x;
                bridge_mask[idx >> 3] |= (uint8_t)(1 << (idx & 7));
            }
        }
    }
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    nthreads = n < 1 ? 1 : n > MAXT ? MAXT : (int)n;
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal);
    uint64_t first = argc > 2 ? strtoull(argv[2], 0, 10) : 1;
    uint64_t last = argc > 3 ? strtoull(argv[3], 0, 10) : first;
    printf("physics: %s | spatial %d | earth %d | %d threads\n", ops, spatial, earth, nthreads);
    for (uint64_t s = first; s <= last && !stop; s++)
        if (already_done(s)) printf("universe %llu: already in results.csv\n", (unsigned long long)s);
        else universe(s);
    if (stop) puts("\npaused. Run the same command to continue.");
    return 0;
}
#endif
