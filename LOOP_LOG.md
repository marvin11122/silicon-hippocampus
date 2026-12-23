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

## Runde 5 — Paraphrasen, echtes llama.cpp

- Ziel: dieselben Arme auf Paraphrasen ohne gemeinsame Inhaltswörter, Embedder ein GGUF.
- Änderung: `llama_decode` leert den KV-Cache, nimmt den Sequenzvektor oder sonst das letzte Token und faltet alle Koordinaten in 64 Bins. `SHC_GPU_LAYERS`, `SHC_N_CTX`, `SHC_THREADS`. `tests/paraphrase_bench.sh`.
- Modellversuch MiniCPM5 abgebrochen: dieses llama.cpp kennt den Pre-Tokenizer `minicpm5` nicht. Kein Zahlenlauf daraus.
- Tests: `make` warnungsfrei, `make test` grün, Hash-Protokoll danach erneut `hits=3/3`.
- Zwei GPU-Läufe mit `hermes-2-pro-llama-3-8b-q4_k_m.gguf`, 99 Layer, GTX 1070. Lauf 1 cosine 1/3 (68553917 ns), Clifford 3/3 (70200555 ns). Lauf 2 beide 3/3 (68666312 ns und 69634019 ns). Emotionsterm 0.
- Ergebnis: Messung grün, Clifford gewinnt nicht stabil. Beast auf Port 8080 wurde beendet, damit die GPU frei war.
- Commit: 47b1d8d51bb3e94f4ebec90c305577b9e5ece59e

## Runde 6 — 12 Paare, Emotion ungleich null

- Ziel: Decke über 3 heben und den Emotions-Tag wirklich schreiben.
- Änderung: `tests/paraphrase_bench.sh` brennt 12 Ziele plus 2 Distraktoren. Vier Arme: cosine, emotion, clifford, both. Pro Satz ein eigener Tag, zur Abfrage ein fester Probe-Tag `0.55,0.25,0.35,0.15`, der keinem gespeicherten Tag gleicht.
- Tests: `make test` druckt `clifford checks passed`. Messung `tests/paraphrase_n12.txt`, Start 2026-12-23T15:14:14Z, Hermes, 99 Layer, GTX 1070. cosine 1/12 (71621332 ns), emotion 1/12 (73810359 ns), clifford 1/12 (72145574 ns), both 1/12 (72348963 ns). Der einzige Treffer ist jeweils der erste Cue. Die übrigen elf Antworten sind derselbe erste Satz.
- Ergebnis: grün als Messung. Weder Emotion noch Clifford verschiebt den Gewinner.
- Commit: 9152588dd24682dbdb82b81d1be471751b43f507

## Runde 7 — Recency-Überlauf

- Ziel: warum jeder Cue auf Satz 1 zeigt.
- Befund: `uint64_t age` wird negiert. Ab einer Sekunde Alter ist `-age` ein Wrap, `expf` liefert `+inf`, und der erste unendliche Score bleibt Gewinner. Sechs Sätze in derselben Sekunde ranken nach Cosine. Im 14er-Trace steht `total=inf` auf den frühen Slots; der Cosine-Sieger der geometrischen Paraphrase ist Slot 9 mit 0.808109, nicht Slot 0 mit 0.644887.
- Änderung: `shc_recency_bonus` rechnet das Alter als nichtnegatives `double`. `tests/test_recency`.
- Tests: `make test` grün (`clifford checks passed`, `recency checks passed`).
- Neumessung 2026-12-23T15:18:05Z, gleiche 12 Paare, Hermes, 99 Layer, GTX 1070. cosine 10/12 (71565954 ns), emotion 4/12 (71779032 ns), clifford 6/12 (72797066 ns), both 4/12 (71051678 ns).
- Ergebnis: der Inf-Bug ist weg. Clifford und Emotion liegen unter Cosine.
- Commit: d848428d9130de7e43923ccf6e8b93028c8185af

## Offen

- Kein Lauf mit `llama_get_embeddings_seq`. GPU war vom Beast-Server belegt; ein zweites Modell wurde nicht geladen.
- Merge auf main nur nach Marvin.
