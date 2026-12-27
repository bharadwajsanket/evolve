# E.V.O.L.V.E

**E**xperiments in **V**irtual **O**rganisms: **L**ife, **V**ariation, **E**mergence.

Fill a world with 131,072 random 64-byte programs and see whether anything starts copying itself, under different laws of physics. Watch it live in your browser on a 512×256 Earth map.

- **Full Technical & Research Manual**: [WHAT_IS_THIS.md](WHAT_IS_THIS.md)
- **Plain-English Story**: [docs/STORY.md](docs/STORY.md)

## Quick Start (Mac / Linux)

### 1. Digital Earth Observatory (Recommended)
Runs one world for 20,000 rounds after life emerges, on the 512×256 Earth continent map with live God Mode, Civilization Ages, Family Tree, and Parasite verification:

    sh afterlife.sh

Opens `http://127.0.0.1:8738/dashboard.html`. Press `Ctrl-C` to pause; run `sh afterlife.sh` again to resume.

### 2. Multi-Rule Birth-Rate Experiment
Tests 20 seeds across 5 rule sets (`rules/*.txt`) to measure which instruction sets ignite life most often:

    sh start.sh

Opens `http://127.0.0.1:8737/dashboard.html`. View terminal summary anytime with `sh report.sh`.

## Repository Structure

| Path | Description |
|---|---|
| `src/evolve.c` | Core C99 + pthreads simulation engine |
| `src/earth.h` | 512×256 Earth land/ocean bitmask (`27,657` land cells) |
| `src/dashboard.html` | Live browser observatory, God Mode, family tree & genome diff |
| `src/server.py` | Local-only (`127.0.0.1`) HTTP + `/cmd` control server |
| `src/view.c` | Optional terminal dish viewer |
| `rules/` | Physics configurations (`rules-full.txt`, `rules-jump.txt`, etc.) |
| `assets/world.svg` | Source world map vector |
| `docs/STORY.md` | Non-technical narrative |
| `WHAT_IS_THIS.md` | Complete mathematical, algorithmic, and pixel-level manual |
| `start.sh`, `afterlife.sh`, `report.sh` | Runner and reporting scripts |

## Honest Scope

Digital life has a long history (Barricelli, Tierra, Avida); this soup follows Agüera y Arcas et al., *"Computational Life"* (2024). "Alive" means at least 5% of 500 sampled programs have grandchildren matching 48 of 64 bytes.

## Origin

Inspired by my earlier zero-dependency experiment, [after-you-walk](https://github.com/bharadwajsanket/after-you-walk) (a 16-bit x86 assembly project where path memory creates autonomous, eerie behavior).
