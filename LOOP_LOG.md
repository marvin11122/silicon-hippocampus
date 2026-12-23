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

## Offen

- Burn/Recall mit festen Sätzen, benchmark.sh, BENCHMARK.md. Nicht in diesem Lauf. Der Daemon-Socket liegt fest auf /run/silicon-hc.sock und braucht Root. Kein sudo.
