# WHAT IS THIS? — Complete Technical & Research Manual for E.V.O.L.V.E

**E.V.O.L.V.E** (*Experiments in Virtual Organisms: Life, Variation, Emergence*) is a zero-dependency C99 + pthreads artificial-life simulator and live browser observatory. It initializes a universe of $N = 131{,}072$ ($2^{17}$) 64-byte programs with uniform random noise and measures whether—and how—self-replicating programs ("clans") emerge spontaneously, diversify into evolutionary lineages, advance through complexity eras, compete for territory on a 2D Earth map, and host obligate parasites.

---

## Table of Contents
1. [Scientific Context & Honest Scope](#1-scientific-context--honest-scope)
2. [Repository Layout & System Architecture](#2-repository-layout--system-architecture)
3. [The Virtual Machine & Instruction Set](#3-the-virtual-machine--instruction-set)
4. [Spatial Topology & Earth Continent Mask](#4-spatial-topology--earth-continent-mask)
5. [Core Algorithms & Mathematical Definitions](#5-core-algorithms--mathematical-definitions)
6. [Civilization Ages (Complexity Tiers)](#6-civilization-ages-complexity-tiers)
7. [Obligate Parasite ("Hijacker") Verification](#7-obligate-parasite-hijacker-verification)
8. [Pixel-by-Pixel Dashboard Specification](#8-pixel-by-pixel-dashboard-specification)
9. [God Mode Protocol & Live Controls](#9-god-mode-protocol--live-controls)
10. [Output File Formats & Reproducibility](#10-output-file-formats--reproducibility)

---

## 1. Scientific Context & Honest Scope

E.V.O.L.V.E is an experimental implementation of the **Computational Life** paradigm (Agüera y Arcas et al., 2024), following the lineage of Barricelli (1954), Tierra (Tom Ray, 1991), and Avida (Adami et al., 1998).

- **No fitness function**: Nothing in the simulation explicitly rewards copying, survival, or complexity. Programs simply execute one another's bytes.
- **No pre-written replicators**: At `epoch = 0`, every byte of every organism is drawn from a deterministic SplitMix64 PRNG seeded by `seed`.
- **What is inherited vs. extended**: The base Brainfuck-derived self-modifying tape VM follows Agüera y Arcas et al. (2024). E.V.O.L.V.E adds a 2D toroidal spatial grid, a hybrid primordial-to-spatial phase transition (`spatial = 2`), an Earth continent barrier mask (`earth = 1`), deterministic sequential clan clustering, genome-complexity Eras, dual-orientation obligate parasite verification, historical moment snapshots, and live browser God Mode interventions.

---

## 2. Repository Layout & System Architecture

```text
evolve/
├── README.md               # Quick start and overview
├── WHAT_IS_THIS.md         # This technical manual
├── start.sh                # Runs 20 seeds × 5 rule sets in ./runs/ (port 8737)
├── afterlife.sh            # Runs 20,000-round Earth observatory in ./afterlife/ (port 8738)
├── report.sh               # CLI leaderboard aggregator for results.csv
├── src/
│   ├── evolve.c            # C99 + pthreads simulation engine
│   ├── earth.h             # 512×256 Earth land/ocean bitmask (16,384 bytes)
│   ├── server.py           # Local-only (127.0.0.1) HTTP + POST /cmd server
│   ├── dashboard.html      # Single-page live observatory UI
│   └── view.c              # Optional terminal dish viewer
├── rules/
│   ├── rules-full.txt      # <>{}-+.,[]
│   ├── rules-no-math.txt   # <>{}.,[]
│   ├── rules-swap.txt      # <>{}-+.,[]x
│   ├── rules-xor.txt       # <>{}-+.,[]^
│   └── rules-jump.txt      # <>{}-+.,[]j
├── assets/
│   └── world.svg           # Source vector map rasterized into src/earth.h
└── docs/
    └── STORY.md            # Non-technical narrative
```

### Data Flow
1. **`src/evolve.c`** runs the simulation in memory (`uint8_t soup[131072][64]`), publishing `status.json`, `macro.bin`, and `snapshot.bin` atomically (write `.tmp` then `rename()`) every 5 rounds (`epoch % 5 == 0`).
2. **`src/server.py`** serves static files from the working directory on `127.0.0.1` only (never exposed to external networks) and appends browser `POST /cmd` payloads atomically to `cmd.txt`.
3. **`src/dashboard.html`** polls `status.json` and `macro.bin`/`snapshot.bin` every `500 ms`, and `life.csv`, `family.txt`, `hijackers.txt`, `events.log`, `moments.csv`, `results.csv` every `2000–4000 ms`.

---

## 3. The Virtual Machine & Instruction Set

Each organism is a fixed-length array of **$L = 64$ bytes** (`uint8_t`). When two organisms $X$ and $Y$ interact:
1. A temporary **128-byte tape** $T[0..127]$ is formed by concatenating $T[0..63] = X$ and $T[64..127] = Y$.
2. The VM initializes instruction pointer `ip = 0`, read/write head `a = 0`, and read/write head `b = 0`.
3. Execution runs for at most `steps = 8192` cycles while `0 <= ip < 128`, incrementing `ip` by 1 after each cycle.
4. Any byte not in the active `ops` string is treated as a **no-op** (`NOP`) and skipped in 1 cycle.
5. After execution terminates, $X \leftarrow T[0..63]$ and $Y \leftarrow T[64..127]$ are written back to the soup.

### Complete Opcode Table
All head indices wrap modulo $128$ via `& 127`.

| Byte | Name | Semantics |
|---|---|---|
| `<` | Dec Head A | `a = (a - 1) & 127` |
| `>` | Inc Head A | `a = (a + 1) & 127` |
| `{` | Dec Head B | `b = (b - 1) & 127` |
| `}` | Inc Head B | `b = (b + 1) & 127` |
| `-` | Dec Byte | `t[a]--` (mod 256) |
| `+` | Inc Byte | `t[a]++` (mod 256) |
| `.` | Copy A → B | `t[b] = t[a]` |
| `,` | Copy B → A | `t[a] = t[b]` |
| `x` | Swap | `swap(t[a], t[b])` |
| `^` | XOR | `t[b] ^= t[a]` |
| `s` | Trade Heads | `swap(a, b)` |
| `j` | Data Jump | `a = t[a] & 127` |
| `k` | Kin-Sense | Sets `t[a]` to the number of matching bytes between `t[0..63]` (self) and `t[64..127]` (neighbor), `0..64`. |
| `m` | Memory Swap | Swaps `t[a]` with the cell's 1-byte persistent memory `mem[cell]` that survives across rounds. |
| `[` | Loop Start | If `t[a] == 0`, jump `ip` forward to matching `]`; if unmatched, halt VM (`return`). |
| `]` | Loop End | If `t[a] != 0`, jump `ip` backward to matching `[`; if unmatched, halt VM (`return`). |

---

## 4. Spatial Topology & Earth Continent Mask

The universe has dimensions **$W = 512 \times H = 256 = 131{,}072$ cells**.

### Earth Mask (`src/earth.h`)
- Rasterized from `assets/world.svg` at 512×256 with aspect ratio preserved, containing **$27{,}657$ land cells ($21.1\%$)** and $103{,}415$ ocean cells ($78.9\%$).
- Bit-packed into `static const uint8_t earth_mask[16384]`: cell `idx = y * 512 + x` is land iff `(earth_mask[idx >> 3] >> (idx & 7)) & 1` is `1`.
- **Ocean Barrier Rule**: When `active_spatial == 1` and `earth == 1`, `pair_exec(idx1, idx2)` returns immediately if either cell is ocean. Point mutations also skip ocean cells. Thus oceans act as absolute geographical barriers, isolating continents so separate clans diverge independently.

### Spatial Modes (`spatial` parameter)
- **`spatial = 0` (Well-Mixed Soup)**: Every round, `order[0..N-1]` is Fisher-Yates shuffled and paired as `(order[2p], order[2p+1])`.
- **`spatial = 1` (Pure 2D Grid)**: Always uses 2D neighbor pairing from round 0.
- **`spatial = 2` (Hybrid — Default in `afterlife.sh`)**: Runs well-mixed (`active_spatial = 0`) until the first self-replicator ignites (`born >= 0`, typically Round 200 on seed 1), then locks onto the 2D grid (`active_spatial = 1`). This guarantees rapid ignition while allowing spatial waves, territorial wars, and continental isolation afterward.
- **`sense = 1` (Proto-Cognition)**: Unlocks `k` (Kin-Sense) and `m` (Persistent Memory) once life ignites (`born >= 0`), allowing clans to evolve kin recognition and stateful behavior without disrupting primordial ignition.

### Race-Free 2D Pairing (`worker()`)
To parallelize across all CPU cores (`pthreads`) with zero mutexes and zero data races, each round selects a random axis `step_dir` $\in \{0,1,2,3\}$, parity offset `step_off` $\in \{0,1\}$, and orientation bit `step_flip` $\in \{0,1\}$:
- `0` (Horizontal): pairs `(2k + off, y)` with `(2k + off + 1, y)` mod $W$.
- `1` (Vertical): pairs `(x, 2k + off)` with `(x, 2k + off + 1)` mod $H$.
- `2` (Diagonal +1): pairs `(x, 2y + off)` with `(x + 1, 2y + off + 1)` mod $(W, H)$.
- `3` (Anti-Diagonal -1): pairs `(x, 2y + off)` with `(x - 1, 2y + off + 1)` mod $(W, H)$.

Every cell belongs to **at most one** pair per round, guaranteeing 100% disjoint memory writes across all worker threads. The active-tape order `(X|Y)` vs `(Y|X)` is alternated per cell via `(x ^ y ^ step_flip) & 1`.

---

## 5. Core Algorithms & Mathematical Definitions

### 5.1 PRNG & Mutation
- **SplitMix64** (`rnd(uint64_t *s)`):
  $$\text{z} = (s \mathrel{+}= \text{0x9E3779B97F4A7C15}), \quad z = (z \oplus (z \gg 30)) \cdot \text{0xBF58476D1CE4E5B9}, \dots$$
- **Background Mutation**: Each round applies $\lfloor N \cdot L \cdot \text{mutation} \rfloor$ single-byte random replacements (default `mutation = 0.00024`, i.e. $\approx 2{,}013$ byte flips/round globally, skipped on ocean cells when `active_spatial && earth`).

### 5.2 Circular & Mirror Sequence Alignment (`match(p, c)`)
Two 64-byte genomes $p$ and $c$ are compared across all $L = 64$ circular rotations and both forward and reverse-complement (mirror) directions:
$$\text{match}(p, c) = \max_{r \in \{0..63\}} \max\left(\sum_{i=0}^{63} \mathbf{1}[c_i = p_{(i+r)\bmod 64}],\; \sum_{i=0}^{63} \mathbf{1}[c_i = p_{(r-i+64)\bmod 64}]\right)$$
Two organisms belong to the same clan if $\text{match}(p, c) \ge 48$ ($75\%$ identity).

### 5.3 Two-Generation Fertility Assay (`fertility(g)`)
To distinguish true self-replicators from static "paint" or sterile debris:
1. **Diversity Guard**: Count distinct byte values in $g$. If `kinds < 12`, return `0.0` immediately.
2. **20 Random-Food Trials**: For $k = 0 \dots 19$:
   - Pair $g$ with 64 random bytes $R_1$, execute `run(g | R_1)`, and extract child $C_1 = T[64..127]$.
   - Pair $C_1$ with 64 fresh random bytes $R_2$, execute `run(C_1 | R_2)`, and extract grandchild $C_2 = T[64..127]$.
   - Increment `ok` if $\text{match}(g, C_2) \ge 48$.
3. Return `ok / 20.0`.

### 5.4 Population Census & Ignition (`census()`)
- Samples $S = 500$ evenly spaced cells (restricted to `land_idx[]` when `active_spatial && earth`).
- A sampled cell is counted as **alive** if `fertility(g) > 0.25` (i.e. $\ge 6/20$ grandchildren match).
- **Ignition (`born`)**: Recorded at the first 100-round checkpoint where `alive >= 0.05` ($5\%$ of sampled cells).

### 5.5 Clan Clustering, Lineage, Overthrow & Extinction (`track()`)
Executed every 50 rounds after `born >= 0`:
1. **Clustering**: Each fertile sample (`fertility > 0.25`) is matched against existing clan prototypes. If best $\text{match} \ge 48$, it joins that clan; otherwise a new candidate slot is created with `parent` set if $24 \le \text{match} < 48$.
2. **Naming**: Once a candidate reaches `count[k] >= 10` ($2\%$ of the 500-cell sample), it is assigned a sequential Clan ID (`1, 2, 3, ...`), logged to `family.txt` and `events.log`.
3. **Extinction & Re-emergence**: If a named clan has `count == 0` for 3 consecutive checks (`gone >= 3`), it is marked `extinct = 1` and logged once. If `count > 0` later, it logs `"re-emerged"`.
4. **Conquest / Overthrow**: A clan becomes the new `ruler` when `count[top] >= 25` and `count[top] > count[ruler] * 5 / 4` ($> 25\%$ lead over the incumbent ruler).

---

## 6. Civilization Ages (Complexity Tiers)

Each named clan's **Era** (`compute_era(g)`) is computed deterministically from its 64-byte genome:
Let $D$ = number of distinct active opcodes in $g$, $A$ = total active opcode bytes in $g$, $L_c$ = count of `[` loop instructions, and $E$ = count of extended ops (`x`, `^`, `s`, `j`).

| Era | Name | Exact Genome Criteria |
|---|---|---|
| **1** | **Stone Age** | Default for any fertile replicator not yet meeting Era 2. |
| **2** | **Bronze Age** | $D \ge 5 \land A \ge 10 \land L_c \ge 1$ (discovers structured loops). |
| **3** | **Industrial Age** | $D \ge 7 \land A \ge 18$ (rich multi-instruction machinery). |
| **4** | **AI Age** | $D \ge 8 \land A \ge 26 \land (L_c \ge 2 \lor E \ge 1)$ (multi-loop / adaptive self-modifying code). |

The first clan to reach each new Era triggers a `"Breakthrough"` entry in `events.log` and saves a `moment-<epoch>.bin` snapshot.

---

## 7. Obligate Parasite ("Hijacker") Verification

Every 50 rounds, `track()` tests sterile (`fertility <= 0.25`) non-blank (`kinds >= 12`) cells that differ from the current ruler ($\text{match}(\text{ruler}, p) < 40$):
1. **Random-Junk Control**: Pair the ruler with 20 random 64-byte strings. If the ruler copies $> 1/20$ random strangers (`universal > 1`), abort (the host is a universal copier, not specifically hijacked).
2. **Strict Sterility**: Verify `fertility(p) == 0.0` ($0/20$ alone).
3. **Dual-Orientation Host Test**: Run 20 trials pairing $p$ and `ruler` in alternating orientations (`p | ruler` and `ruler | p`). If $p$ is copied ($\text{match} \ge 48$) in $\ge 10/20$ trials ($\ge 50\%$) and $\ge 5$ such candidates exist in the sample, the parasite is confirmed and written to `hijackers.txt`.

---

## 8. Pixel-by-Pixel Dashboard Specification

### 8.1 World Map Canvas (`macro.bin`, $512 \times 256$ bytes)
Every pixel $(x, y)$ corresponds 1-to-1 to cell `soup[y * 512 + x]`:
- **Byte `0` (Ocean)**: `rgb(8, 24, 38)` — uninhabitable water barrier.
- **Byte `1` (Empty / Dead Land)**: `rgb(20, 27, 22)` — fewer than 12 distinct byte values (including `0x00` craters left by God Mode **Death**).
- **Bytes `2..255` (Active Organism)**: Computed via 32-bit **FNV-1a hash** over all *active opcode bytes* (`has[b] == 1`) in the 64-byte genome, folded to 8 bits ($v \ge 2$). Rendered as `hsl((v * 137.5) mod 360, 82%, 55%)`. Identical functional code always renders in the exact same color; a functional mutation shifts the hue.

### 8.2 Micro DNA Canvas (`snapshot.bin`, $32 \times 32$ organisms $\times 64$ bytes $= 256 \times 256$ px)
Displays a $32 \times 32$ spatial patch (top-left $32 \times 32$ cells in spatial mode, or first 1,024 cells in well-mixed mode). Each organism is an $8 \times 8$ block where byte $b$ maps to `rgb((b*7)%256, (b*13)%256, (b*29)%256)`.

### 8.3 Brain & Tech Inspector
Renders each of the 64 bytes of the selected clan:
- **Cyan** (`< > { }`): Head movement
- **Amber** (`- +`): Byte arithmetic
- **Emerald** (`. ,`): Byte copy
- **Violet** (`[ ]`): Loops
- **Red** (`x ^ s j`): Extended ops
- **Dim `.`**: Non-opcode data byte
- **Cyan underline**: Mirror symmetry (`g[i] == g[63 - i]`)
- **White outline**: Mutation difference relative to parent clan (`g[i] != parent[i]`)

### 8.4 Zoom, Pan & Time-Travel Scrubber
- **Zoom**: Up to $16\times$ with `imageSmoothingEnabled = false` (nearest-neighbor sharp pixels) centered at the cursor via mouse wheel or `Zoom +` / `Zoom -` / `Reset (1x)`.
- **Pan**: Drag in `Inspect` mode when `zoom > 1`.
- **Moment Scrubber**: Clicking any `R<epoch>: <label>` button loads `moment-<epoch>.bin` onto the macro canvas; `Live` resumes real-time polling.

---

## 9. God Mode Protocol & Live Controls

The browser sends plain-text commands via `POST /cmd` to `src/server.py`, which writes `cmd.txt` atomically. `evolve.c` polls and deletes `cmd.txt` every round (or every `100 ms` while paused):

| Control | Command Sent | Engine Effect |
|---|---|---|
| **Death** | `KILL x y r` | Zeros (`0x00`) all land cells within Euclidean radius $r$ (`3..12` scaled by zoom), clamping `y` to `[0, 255]` and wrapping `x` mod `512`. |
| **Spawn** | `SPAWN x y sp_id` | Copies clan `sp_id` (or current ruler) onto land cells within $r^2 \le 12$ around `(x, y)`. |
| **Pause / Resume** | `PAUSE` / `RESUME` | Halts/resumes `step()` loop while keeping command polling active. |
| **Speed** | `SPEED ms` | Sets per-round sleep (`Slow=100`, `Normal=25`, `Fast=5`, `Max=0` ms) when `active_spatial == 1`. |
| **Mutation** | `MUT rate` | Updates `mutation` live (`Low=0.00005`, `Default=0.00024`, `High=0.001`). |
| **Land Bridges** | `BRIDGE 1` / `BRIDGE 0` | Dilates `earth_mask` by radius $\sqrt{10} \approx 3$ cells, opening Ice-Age straits (Beringia, Gibraltar, Sunda) so isolated continental clans can cross and collide. |
| **Dissect Vital Bytes** | *(In-browser JS)* | Runs 64 single-byte knockout assays in the browser VM, boxing fatal bytes in red (`0%` fertility) and weakened bytes in amber (`< 70%` baseline). |
| **Record** | *(In-browser JS)* | Captures `canvas.captureStream(12)` via `MediaRecorder` and downloads `evolve-timelapse.webm`. |

---

## 10. Output File Formats & Reproducibility

All runs are deterministic given `(ops, mutation, steps, spatial, earth, seed)` when no God Mode commands are injected.

| File | Format / Purpose |
|---|---|
| `status.json` | Live telemetry (`ops`, `seed`, `epoch`, `max`, `alive`, `spatial`, `earth`, `paused`, `delay`, `era`, `mutation`, `ruler`, `time`). |
| `results.csv` | `"ops",mutation,steps,seed,born_epoch,final_alive` per completed universe. |
| `life.csv` | `seed,epoch,clan_id,sample_count` every 50 rounds after birth. |
| `family.txt` | `world <seed> species <id> parent <pid> round <epoch> era <1..4> genome <64 hex bytes>`. |
| `hijackers.txt` | Verified obligate parasites with control scores (`alone 0/20`, `host_copy X/20`, `junk Y/20`) and 64-byte hex genome. |
| `events.log` | Timestamped log of emergences, conquests, extinctions, re-emergences, era breakthroughs, and God Mode actions. |
| `moments.csv` | Index of saved `moment-<epoch>.bin` historical macro snapshots. |
| `species-<seed>-<born>.txt` | Champion genome and ASCII opcode tape saved immediately upon ignition. |
| `checkpoint.bin` / `life.bin` | Binary state snapshots enabling seamless `Ctrl-C` pause and resume. |
