#!/bin/sh
# Same three pairs, two configs. Prints raw recall latency and hits.
# Embedder is the feature hash. This does not load a GGUF.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
cd "$ROOT"
make silicon_hc silicon_hcctl >/dev/null

S1="The hippocampus stores associative memories."
S2="Clifford rotors turn vectors in a plane."
S3="Mainz sits on the Rhine."

run_mode() {
    mode=$1
    cliff=$2
    emo=$3
    SOCK=$(mktemp -u /tmp/shc.XXXXXX.sock)
    STATE=$(mktemp /tmp/shcstate.XXXXXX)
    LOG=$(mktemp /tmp/shcdaemon.XXXXXX)
    export SHC_SOCK="$SOCK" SHC_STATE="$STATE" SHC_EMBED=hash
    export SHC_CLIFFORD=$cliff SHC_EMOTION=$emo SHC_PFC=0 SHC_THALAMUS=1 SHC_CEREBELLUM=0
    ./silicon_hc >"$LOG" 2>&1 &
    PID=$!
    i=0
    while [ ! -S "$SOCK" ]; do
        i=$((i + 1))
        if [ "$i" -gt 50 ]; then
            echo "daemon failed for $mode" >&2
            cat "$LOG" >&2
            kill "$PID" 2>/dev/null || true
            exit 1
        fi
        sleep 0.1
    done
    ./silicon_hcctl burn "$S1" >/dev/null
    ./silicon_hcctl burn "$S2" >/dev/null
    ./silicon_hcctl burn "$S3" >/dev/null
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
    one "hippocampus associative" "$S1"
    one "clifford rotors" "$S2"
    one "mainz rhine" "$S3"
    echo "mode=$mode hits=$hits/$n mean_ns=$((sum_ns / n))"
    kill "$PID" 2>/dev/null || true
    wait "$PID" 2>/dev/null || true
    rm -f "$SOCK" "$STATE" "$LOG"
}

echo "date=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo "host=$(uname -srm)"
echo "embed=hash"
run_mode cosine 0 0
run_mode clifford_emotion 1 1
