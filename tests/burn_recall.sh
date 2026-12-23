#!/bin/sh
# Burn/recall protocol. Feature-hash embeddings, no GGUF, no root.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"
make silicon_hc silicon_hcctl >/dev/null

SOCK=$(mktemp -u /tmp/shc.XXXXXX.sock)
STATE=$(mktemp /tmp/shcstate.XXXXXX)
LOG=$(mktemp /tmp/shcdaemon.XXXXXX)
OUT=${1:-tests/burn_recall_protocol.txt}
export SHC_SOCK="$SOCK" SHC_STATE="$STATE" SHC_EMBED=hash
export SHC_CLIFFORD=0 SHC_EMOTION=0 SHC_PFC=0 SHC_THALAMUS=1 SHC_CEREBELLUM=0

./silicon_hc >"$LOG" 2>&1 &
PID=$!
cleanup() {
    kill "$PID" 2>/dev/null || true
    wait "$PID" 2>/dev/null || true
    rm -f "$SOCK" "$STATE" "$LOG"
}
trap cleanup EXIT

i=0
while [ ! -S "$SOCK" ]; do
    i=$((i + 1))
    if [ "$i" -gt 50 ]; then
        echo "daemon did not listen" >&2
        cat "$LOG" >&2
        exit 1
    fi
    sleep 0.1
done

burn() { ./silicon_hcctl burn "$1"; }
recall() { ./silicon_hcctl recall "$1"; }

{
    echo "protocol=burn_recall"
    echo "date=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "host=$(uname -srm)"
    echo "embed=hash tokens>=4 FNV-1a signed feature hash dim=64"
    echo "SHC_CLIFFORD=0 SHC_EMOTION=0 SHC_PFC=0 SHC_THALAMUS=1"
    echo "sock=$SOCK"
    echo "--- burns ---"
} >"$OUT"

S1="The hippocampus stores associative memories."
S2="Clifford rotors turn vectors in a plane."
S3="Mainz sits on the Rhine."
burn "$S1" | tee -a "$OUT"
burn "$S2" | tee -a "$OUT"
burn "$S3" | tee -a "$OUT"

hits=0
check() {
    cue=$1
    want=$2
    got=$(recall "$cue" | tr -d '\r')
    echo "CUE=$cue" >>"$OUT"
    echo "GOT=$got" >>"$OUT"
    echo "WANT=RECALL:$want" >>"$OUT"
    case $got in
        "RECALL:$want") hits=$((hits + 1)); echo "HIT" >>"$OUT" ;;
        *) echo "MISS" >>"$OUT" ;;
    esac
}

check "hippocampus associative" "$S1"
check "clifford rotors" "$S2"
check "mainz rhine" "$S3"
echo "hits=$hits/3" | tee -a "$OUT"
[ "$hits" -eq 3 ]
