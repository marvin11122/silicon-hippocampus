# Benchmark

One run. No second trial, no averaged noise model.

## Method

- Binary: `make` of `silicon_hc` and `silicon_hcctl` on this host.
- Embedder: `SHC_EMBED=hash`. Each token of length ≥ 4 is lowercased, FNV-1a hashed, and added as +1 or −1 into one of 64 bins, then L2-normalized. No GGUF file is loaded. llama.cpp is not called.
- Data, both modes, in this order:
  1. "The hippocampus stores associative memories." cue "hippocampus associative"
  2. "Clifford rotors turn vectors in a plane." cue "clifford rotors"
  3. "Mainz sits on the Rhine." cue "mainz rhine"
- Hit: client stdout equals `RECALL:` plus the burned sentence.
- Latency: `date +%s%N` around one `silicon_hcctl recall` process. That includes process start, Unix-socket connect, and the daemon search. It is not model inference time.
- `cosine`: `SHC_CLIFFORD=0 SHC_EMOTION=0 SHC_PFC=0 SHC_THALAMUS=1 SHC_CEREBELLUM=0`
- `clifford_emotion`: `SHC_CLIFFORD=1 SHC_EMOTION=1`, other flags the same. Amygdala tags stay at the calloc default 0, so the emotion term added to the score is 0 for every item. The flag does not change the ranking on this run.

## Environment

- Command: `./benchmark.sh`
- date: 2026-12-23T15:04:17Z
- host: Linux 6.12.122+deb13-amd64 x86_64
- Compiler flags from the environment plus `-Wall -Wextra -std=c11`: `-O3 -msse4.2 -ftree-vectorize -march=native`
- Raw stdout: `tests/benchmark_raw.txt`

## Raw results

cosine:

- hippocampus associative: hit 1, 3060793 ns
- clifford rotors: hit 1, 2928487 ns
- mainz rhine: hit 1, 2908951 ns
- hits 3/3, mean 2966077 ns

clifford_emotion:

- hippocampus associative: hit 1, 3386330 ns
- clifford rotors: hit 1, 2905172 ns
- mainz rhine: hit 1, 2876398 ns
- hits 3/3, mean 3055966 ns

## Paraphrase runs with llama.cpp

Two passes, same script `tests/paraphrase_bench.sh`, same five sentences, three cues. A cue shares no token of length ≥ 4 with its target sentence. Distractors: "Paris is the capital of France." and "Bicycles use pedals and two wheels."

Embedder: `hermes-2-pro-llama-3-8b-q4_k_m.gguf`, 4920916288 bytes. `SHC_GPU_LAYERS=99`, `SHC_N_CTX=512`, `SHC_THREADS=8`. Host Linux 6.12.122+deb13-amd64 x86_64, NVIDIA GeForce GTX 1070. The pooled sequence vector is used when llama.cpp returns one; otherwise the last token. All coordinates are folded into 64 bins. Emotion tags stayed 0, so the emotion term is 0. `SHC_CLIFFORD=1` still rotates the stored vector and adds the Clifford scalar.

Recall latency is one `silicon_hcctl` process, including the GPU embedding of the cue.

Run 1, start 2026-12-23T15:11:57Z, raw `tests/paraphrase_run1.txt`:

- cosine: 1/3, mean 68553917 ns. The two misses both returned the hippocampus sentence.
- clifford_emotion: 3/3, mean 70200555 ns.

Run 2, start 2026-12-23T15:12:15Z, raw `tests/paraphrase_run2.txt`:

- cosine: 3/3, mean 68666312 ns.
- clifford_emotion: 3/3, mean 69634019 ns.

Clifford does not win. The first pass differs; the second pass is a tie at the ceiling. One differing pass is not a stable effect.

## Limits

- n = 3 pairs, one pass, feature hash rather than `llama_get_embeddings_seq`.
- A shared token is enough for a hit. This does not measure paraphrase.
- Clifford angles on this path are 0, then +0.1 rad, then +0.2 rad. They did not change the winner here.
- Emotion was armed and numerically idle.
- Do not read the means as a GPU or llama.cpp latency.
