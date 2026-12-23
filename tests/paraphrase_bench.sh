#!/bin/sh
# Paraphrase recall with a real GGUF. CPU by default so another server can keep the GPU.
# Exit 0 when the run finishes, including when a mode misses. A dead daemon is exit 1.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"
MODEL=${1:-${SHC_MODEL:-}}
if [ -z "$MODEL" ] || [ ! -f "$MODEL" ]; then
    echo "usage: SHC_MODEL=/path/to/model.gguf $0" >&2
    exit 2
fi
make silicon_hc silicon_hcctl >/dev/null

S1="The hippocampus stores associative memories."
C1="Which brain region links one experience to another?"
S2="Clifford rotors turn vectors in a plane."
C2="A geometric spin changes direction without stretching."
S3="Mainz sits on the Rhine."
C3="That German city lies beside a major European river."
D1="Paris is the capital of France."
D2="Bicycles use pedals and two wheels."

run_mode() {
    mode=$1
    cliff=$2
    emo=$3
    SOCK=$(mktemp -u /tmp/shc.XXXXXX.sock)
    STATE=$(mktemp /tmp/shcstate.XXXXXX)
    LOG=$(mktemp /tmp/shcdaemon.XXXXXX)
    export SHC_SOCK="$SOCK" SHC_STATE="$STATE"
    export SHC_EMBED=llama SHC_GPU_LAYERS=${SHC_GPU_LAYERS:-0}
    export SHC_N_CTX=${SHC_N_CTX:-512} SHC_THREADS=${SHC_THREADS:-8}
    export SHC_CLIFFORD=$cliff SHC_EMOTION=$emo SHC_PFC=0 SHC_THALAMUS=1 SHC_CEREBELLUM=0
    ./silicon_hc "$MODEL" >"$LOG" 2>&1 &
    PID=$!
    i=0
    while [ ! -S "$SOCK" ]; do
        if ! kill -0 "$PID" 2>/dev/null; then
            echo "daemon exited before listen ($mode)" >&2
            cat "$LOG" >&2
            exit 1
        fi
        i=$((i + 1))
        if [ "$i" -gt 600 ]; then
            echo "daemon timeout ($mode)" >&2
            cat "$LOG" >&2
            kill "$PID" 2>/dev/null || true
            exit 1
        fi
        sleep 0.5
    done
    for text in "$S1" "$S2" "$S3" "$D1" "$D2"; do
        got=$(./silicon_hcctl burn "$text" | tr -d '\r')
        echo "mode=$mode burn=$got text=$text"
        case $got in
            BURNED) ;;
            *) echo "burn failed" >&2; cat "$LOG" >&2; kill "$PID" 2>/dev/null || true; exit 1 ;;
        esac
    done
    hits=0
    sum_ns=0
    n=0
    one() {
        cue=$1
        want=$2
        start=$(date +%s%N)
        got=$(./silicon_hcctl recall "$cue" | tr -d '\r')
        end=$(date +%s%N)
        dt=$((end - start))
        sum_ns=$((sum_ns + dt))
        n=$((n + 1))
        ok=0
        if [ "$got" = "RECALL:$want" ]; then ok=1; hits=$((hits + 1)); fi
        echo "mode=$mode cue=$cue hit=$ok ns=$dt got=$got"
    }
    one "$C1" "$S1"
    one "$C2" "$S2"
    one "$C3" "$S3"
    echo "mode=$mode hits=$hits/$n mean_ns=$((sum_ns / n))"
    kill "$PID" 2>/dev/null || true
    wait "$PID" 2>/dev/null || true
    rm -f "$SOCK" "$STATE" "$LOG"
}

echo "date=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo "host=$(uname -srm)"
echo "model=$(basename "$MODEL")"
echo "model_bytes=$(wc -c < "$MODEL" | tr -d ' ')"
echo "gpu_layers=${SHC_GPU_LAYERS:-0} n_ctx=${SHC_N_CTX:-512} threads=${SHC_THREADS:-8}"
echo "embed=llama.cpp folded into 64 bins; seq embedding or last token"
run_mode cosine 0 0
run_mode clifford_emotion 1 1
