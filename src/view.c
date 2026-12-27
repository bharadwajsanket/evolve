/* view - drop a species into fresh noise and watch. Ctrl-C to leave.
 * build: cc -O2 -std=c99 view.c -o view     run: ./view species-1-200.txt */
#define _DEFAULT_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define N 1024
#define L 64

static uint8_t soup[N][L], g[L], has[256];
static int steps = 8192;
static volatile sig_atomic_t stop;

static void run(uint8_t *t) {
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
        case 'x': { uint8_t v = t[a]; t[a] = t[b]; t[b] = v; } break;
        case '^': t[b] ^= t[a]; break;
        case 's': { int v = a; a = b; b = v; } break;
        case 'j': a = t[a] & 127; break;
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

static int kin(const uint8_t *c) {
    for (int r = 0; r < L; r++) {
        int f = 0, v = 0;
        for (int i = 0; i < L; i++) { f += c[i] == g[(i + r) % L]; v += c[i] == g[(r - i + L) % L]; }
        if (f >= 40 || v >= 40) return 1;
    }
    return 0;
}

static void on_signal(int s) { (void)s; stop = 1; }

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!f) { fprintf(stderr, "usage: %s species-file\n", argv[0]); return 1; }
    char line[512], ops[64] = "";
    double mutation;
    int got = 0;
    while (fgets(line, sizeof line, f)) {
        sscanf(line, "physics: %63s mutation %lf steps %d", ops, &mutation, &steps);
        if (!strncmp(line, "genome:", 7)) {
            char *p = line + 7, *e;
            while (got < L) {
                long v = strtol(p, &e, 16);
                if (e == p) break;
                g[got++] = (uint8_t)v; p = e;
            }
        }
    }
    fclose(f);
    if (got != L || !ops[0]) { fprintf(stderr, "not a species file\n"); return 1; }
    for (const char *p = ops; *p; p++) has[(uint8_t)*p] = 1;
    srand((unsigned)time(NULL));
    for (int i = 0; i < N; i++) for (int j = 0; j < L; j++) soup[i][j] = (uint8_t)(rand() >> 7);
    for (int i = 0; i < 8; i++) memcpy(soup[rand() % N], g, L);
    signal(SIGINT, on_signal);
    printf("\033[2J");
    for (unsigned epoch = 0; !stop; epoch++) {
        int n = 0;
        printf("\033[H %s   epoch %u\033[K\n\n", argv[1], epoch);
        for (int i = 0; i < N; i++) {
            int k = kin(soup[i]);
            n += k;
            fputs(k ? "\033[31m@\033[0m" : "\033[2m.\033[0m", stdout);
            if (i % 64 == 63) fputs("\033[K\n", stdout);
        }
        printf("\n relatives: %d of %d    Ctrl-C to leave\033[K\n\033[J", n, N);
        fflush(stdout);
        usleep(120000);
        for (int i = N - 1; i; i--) { /* shuffle the programs themselves */
            int j = rand() % (i + 1);
            uint8_t t[L];
            memcpy(t, soup[i], L); memcpy(soup[i], soup[j], L); memcpy(soup[j], t, L);
        }
        for (int p = 0; p < N; p += 2) run(soup[p]); /* neighbours are one 128-byte tape */
        for (int m = 0; m < 16; m++) soup[rand() % N][rand() % L] = (uint8_t)(rand() >> 7);
    }
    putchar('\n');
    return 0;
}
