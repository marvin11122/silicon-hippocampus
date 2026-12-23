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

## Twelve pairs, emotion tags not zero

One pass, 2026-12-23T15:14:14Z, same Hermes file, 99 GPU layers, context 512, GTX 1070. Twelve cues, each with no token of length ≥ 4 in common with its target. Two extra memories are never the requested answer: "The library closes at dusk." and "Granite cliffs face the ocean." Raw file: `tests/paraphrase_n12.txt`.

When emotion is on, each burn stores its own tag (`joy,fear,surprise,disgust`), and every recall uses the probe `0.55,0.25,0.35,0.15`. That probe is not equal to any stored tag. The score adds `0.3` times the dot product. The largest stored dot with this probe is about `0.55` (hippocampus tag) and the next is about `0.54` (Paris tag), so the emotion gap is a few hundredths.

| Arm | Clifford | Emotion | Hits | Mean recall ns |
|---|---|---|---|---|
| cosine | 0 | 0 | 1/12 | 71621332 |
| emotion | 0 | 1 | 1/12 | 73810359 |
| clifford | 1 | 0 | 1/12 | 72145574 |
| both | 1 | 1 | 1/12 | 72348963 |

The single hit in every arm is the first cue, whose target is the first memory. The other eleven cues return that same sentence. Emotion and Clifford do not move the winner. The ceiling is 12, and the measured rate is 1/12.

## Cause of the 1/12 collapse

`score += expf(-age / 86400.0f)` with `age` a `uint64_t`. For `age >= 1` the unary minus wraps modulo 2^64. `expf` of that value is `+inf`. Every memory older than the current second outranks every fresher memory, and `score > best` keeps the first infinite score, which is sentence 1. A six-item trace in the same second stayed finite and ranked by cosine. On the 14-item set the trace shows `total=inf` for the early slots and a finite cosine that would have chosen other rows. Example, cue "A geometric spin…", before any access boost: cosine winner is memory 9 at 0.808109, not memory 0 at 0.644887.

## After the recency fix

Same 12 pairs, same model and GPU settings, start 2026-12-23T15:18:05Z. Raw file `tests/paraphrase_n12_recency_fix.txt`. `tests/test_recency` checks that an age of 1 second and of 1 day stays finite.

| Arm | Hits | Mean recall ns |
|---|---|---|
| cosine | 10/12 | 71565954 |
| emotion | 4/12 | 71779032 |
| clifford | 6/12 | 72797066 |
| both | 4/12 | 71051678 |

Cosine misses: the geometric-spin cue returns the violin sentence, and the French-government cue returns Mainz. Emotion and Clifford score below cosine on this pass. The bug was the infinite recency term. Removing it does not make Clifford the better ranker.

## Limits

- n = 3 pairs, one pass, feature hash rather than `llama_get_embeddings_seq`.
- A shared token is enough for a hit. This does not measure paraphrase.
- Clifford angles on this path are 0, then +0.1 rad, then +0.2 rad. They did not change the winner here.
- Emotion was armed and numerically idle.
- Do not read the means as a GPU or llama.cpp latency.
