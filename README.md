# Silicon Hippocampus

[![C](https://img.shields.io/badge/C-11-blue.svg)](https://en.cppreference.com/)
[![Vulkan](https://img.shields.io/badge/Vulkan-1.2+-red.svg)](https://www.vulkan.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)

A C daemon that gives a local LLM an **associative memory layer**, modelled on hippocampal and related brain-region architecture: salience gating (thalamus), emotional tagging (amygdala), goal alignment (prefrontal cortex), and REM-style consolidation (cerebellum/hippocampus loop). Embeddings are projected through 3D Clifford algebra (geometric algebra) rotations whose angle tracks a hippocampal theta rhythm.

Built by Marvin (HILBERTSPACESWAG). Plain C, systemd, Unix sockets. No Python in the runtime path.

## What it does

- **Burn** — ingest text into associative memory, gated by a thalamus salience threshold, tagged by amygdala emotion state, aligned to a PFC goal vector.
- **Recall** — associative lookup over stored embeddings by cue.
- **Consolidate** — REM-style replay pass that strengthens memories; runnable on an interval.
- **State** — brain state (arousal, emotion, goal, neurochemistry levels) persisted to disk; a CLI client talks to the daemon over a Unix socket.

Embeddings come from llama.cpp (`llama_get_embeddings_seq`), projected to 64-dim input space, expanded to 640 hidden units, with 3D Clifford algebra (8-component multivectors) rotations driven by an 8 Hz theta phase (configurable).

## Repository Layout

| Path | Description |
|------|-------------|
| `src/silicon_hc.c` | Daemon: brain-region control, Clifford algebra, Vulkan compute, llama.cpp embedding bridge, socket server, state persistence |
| `src/silicon_hc.h` | Structures: brain regions, chemistry model, multivectors |
| `src/silicon_hcctl.c` | CLI client |
| `config/silicon-hc.conf` | Model path, region toggles, neurochemical defaults, theta/REM parameters, Vulkan device |
| `Makefile` | Build with Vulkan + llama.cpp linkage |

## CLI

```text
silicon_hcctl burn <text>        Burn text into memory
silicon_hcctl recall <cue>       Associative recall by cue
silicon_hcctl emotion <j,f,s,d>  Set amygdala state (joy/fear/surprise/disgust)
silicon_hcctl arousal <0.0-1.0>  Set reticular arousal level
silicon_hcctl goal <text>        Set PFC goal vector
silicon_hcctl consolidate        Trigger REM consolidation pass
silicon_hcctl status             Show current brain state
```

## Build

Requirements: C11 compiler, Vulkan 1.2+ headers and loader, llama.cpp headers and library, pthreads, libm. A GGUF model file is required at runtime (path set in `config/silicon-hc.conf`); no model is bundled.

```sh
make
```

## Architecture

```
┌─────────────┐     ┌──────────────┐     ┌─────────────────┐
│ llama.cpp   │────▶│ 64-dim proj  │────▶│ Clifford rotor  │
│ embeddings  │     │ (input)      │     │ (8-comp, θ-ph)  │
└─────────────┘     └──────────────┘     └────────┬────────┘
                                                  │
                    ┌─────────────────────────────┼──────────────┐
                    ▼                             ▼              ▼
             ┌────────────┐             ┌────────────┐  ┌────────────┐
             │ Thalamus   │             │ Amygdala   │  │ PFC goal   │
             │ salience   │             │ emotion    │  │ alignment  │
             │ gate       │             │ tag        │  │ vector     │
             └─────┬──────┘             └─────┬──────┘  └─────┬──────┘
                   └───────────┬──────────────┴───────────────┘
                               ▼
                    ┌──────────────────┐      ┌──────────────────┐
                    │ Associative      │─────▶│ REM consolidate  │
                    │ store (640 hid)  │      │ (replay+streng.) │
                    └──────────────────┘      └──────────────────┘
```

## Honest status

- Working personal system, published as-is. Runs as a systemd service on the author's machine (Debian, GTX 1070).
- Recall quality, consolidation benefit, and GPU speed are **not yet benchmarked** against baselines. No accuracy or latency claims are made.
- Brain-region and neurochemistry names are an engineering model — not a claim of biological fidelity or consciousness.
- Known next steps: reproducible burn/recall test with held-out cues, measured latency, config-driven paths (no hard-coded values), unit tests for the Clifford product and rotor code.

## License

MIT — see `LICENSE`.
