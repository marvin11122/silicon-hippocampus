# Silicon Hippocampus

A C daemon that gives a local LLM an associative memory layer, modelled on
brain regions: hippocampus, amygdala, thalamus, prefrontal cortex and
cerebellum, with Clifford-algebra (geometric algebra) rotations applied to
embeddings and Vulkan compute on the GPU.

Built by Marvin (HILBERTSPACESWAG), Mainz. No Python. Plain C, systemd, Unix sockets.

## What it does

- **Burn** text into associative memory (`burn`), gated by a thalamus
  salience threshold, tagged by amygdala emotion state, aligned to a PFC
  goal vector.
- **Recall** by cue: associative lookup over stored embeddings.
- **Consolidate**: REM-style consolidation pass that replays and strengthens
  memories; can run on an interval.
- **State**: brain state (arousal, emotion, goal, chemistry levels) is kept
  in memory and persisted to a state file; a CLI talks to the daemon over a
  Unix socket.

Embeddings come from llama.cpp (`llama_get_embeddings_seq`), projected to a
64-dim input space, expanded to 640 hidden units, with 3D Clifford algebra
(8-component multivectors) rotations whose angle follows the hippocampal
theta phase (8 Hz in the default config).

## Layout

- `src/silicon_hc.c` — daemon: brain-region control, Clifford algebra,
  Vulkan compute setup, llama.cpp embedding, socket server, state save/load.
- `src/silicon_hc.h` — structures: brain regions, chemistry, multivectors.
- `src/silicon_hcctl.c` — CLI client.
- `config/silicon-hc.conf` — model path, region toggles, neurochemical
  defaults, theta/REM parameters, Vulkan device.

## CLI

```text
silicon_hcctl burn <text>        Burn memory into silicon
silicon_hcctl recall <cue>       Recall from associative memory
silicon_hcctl emotion <j,f,s,d>  Set amygdala state (joy,fear,surprise,disgust)
silicon_hcctl arousal <level>    Set reticular arousal (0.0-1.0)
silicon_hcctl goal <text>        Set PFC goal vector
silicon_hcctl consolidate        Trigger REM sleep consolidation
silicon_hcctl status             Show brain state
```

## Build

Requirements: a C compiler, Vulkan headers/loader, llama.cpp headers and
library, pthreads, libm. A GGUF model file is required at runtime (path in
`config/silicon-hc.conf`); no model is included in this repo.

```sh
make
```

## Honest status

- This is a working personal system, published as-is for review. It runs as
  a systemd service on the author's machine (Debian, GTX 1070).
- Recall quality, consolidation benefit and GPU speed have **not** been
  benchmarked against baselines yet. No accuracy or latency claims are made.
- Brain-region and neurochemistry names are an engineering model, not a
  claim of biological fidelity or consciousness.
- Known next steps: reproducible burn/recall test with held-out cues,
  measured latency, removing hard-coded paths into config, unit tests for
  the Clifford product/rotor code.

## License

MIT.
