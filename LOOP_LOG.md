# LOOP_LOG

Branch: loop/silicon. Kein Merge auf main.

## Runde 1 — Build ohne Warnungen

- Ziel: Build warnungsfrei.
- Änderung: pthread.h, Vulkan-Feld pPushConstantRanges, llama.cpp-API (vocab, llama_model_load_from_file, llama_init_from_model, embeddings), reticular.consciousness, g_shc vor der Nutzung, sys/stat.h, unbenutzte Vulkan-Helfer markiert, Beispielstrings in silicon_hcctl. Warnflags bleiben aktiv, auch wenn CFLAGS in der Umgebung steht.
- Prüfung: gemma4-beast auf http://127.0.0.1:8080/v1/chat/completions. Der pthread-Diff war inhaltlich richtig. Der Vulkan-Diff nannte das richtige Feld und falsche Variablen. Übernommen wurde nur die vom Compiler bestätigte Zeile.
- Tests: `make` (Umgebung CFLAGS=-O3 -msse4.2 -ftree-vectorize -march=native, dazu -Wall -Wextra -std=c11). Grün, keine Warnungen. `./silicon_hcctl` ohne Argumente: Exit 1, Hilfetext.
- Ergebnis: grün.
- Commit: 9abe3291d5020cd04c407bfe55cfd7da83d37cf2

## Runde 2 — Clifford-Produkt und Rotor

- Ziel: Unit-Tests ohne GPU und ohne Modell.
- Änderung: Algebra in src/clifford.c. Produkt an Cl(3) angeglichen. Positiver Winkel dreht e1 nach e2. tests/test_clifford.c prüft e1*e1, e1*e2, Ähnlichkeit und einen 90-Grad-Rotor.
- Tests: `make test` druckt `clifford checks passed`. `make` grün.
- Ergebnis: grün. Ein erster Commit derselben Änderung wurde vor dem Push zurückgenommen, weil der Rotor e1 nach -e2 drehte.
- Commit: 3515cc302bb16ff7da459b35d838545fb9b6bd6a

## Runde 3 — Burn/Recall ohne Root

- Ziel: feste Sätze und Cues, Protokoll speichern. Socket nicht unter /run.
- Änderung: `SHC_SOCK`, `SHC_STATE`, `SHC_EMBED=hash`, Regionsflags aus der Umgebung. Hash-Embedder: Tokenlänge ≥ 4, FNV-1a, 64 Bins. `tests/burn_recall.sh`.
- Tests: `make` warnungsfrei, `make test` (`clifford checks passed`), `./tests/burn_recall.sh` → `hits=3/3`. Protokoll `tests/burn_recall_protocol.txt`, date=2026-12-23T15:04:17Z, host=Linux 6.12.122+deb13-amd64 x86_64.
- Ergebnis: grün. Kein llama-Embedding, weil `SHC_EMBED=hash` kein GGUF lädt.
- Commit: 222fd1ca79ddc823884f1d5990b9d1f72e793838

## Runde 4 — benchmark.sh

- Ziel: gleiche drei Paare, Cosine ohne Clifford/Emotion gegen Clifford mit Emotion-Flag.
- Änderung: `benchmark.sh`, `tests/benchmark_raw.txt`, `BENCHMARK.md`.
- Tests: ein Lauf `./benchmark.sh` am 2026-12-23T15:04:17Z. cosine hits 3/3 mean 2966077 ns. clifford_emotion hits 3/3 mean 3055966 ns. Emotion-Tags blieben 0, der Zusatzterm ist 0. Latenz ist der `silicon_hcctl`-Roundtrip, nicht Inferenz.
- Ergebnis: grün. Keine zweite Wiederholung.
- Commit: 6a7c6fc1cf59623ef5a9266f3f634d3eb8763d8b

## Offen

- Kein Lauf mit `llama_get_embeddings_seq`. GPU war vom Beast-Server belegt; ein zweites Modell wurde nicht geladen.
- Merge auf main nur nach Marvin.
