#!/bin/sh
# 12 paraphrase pairs plus 2 distractors. No cue shares a token of length >= 4
# with its target. Emotion, when enabled, is a fixed per-item tag at burn and
# one probe tag at every recall. The probe is not the matching item's tag.
# Exit 0 after a finished measurement. A dead daemon is exit 1.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"
MODEL=${1:-${SHC_MODEL:-}}
if [ -z "$MODEL" ] || [ ! -f "$MODEL" ]; then
    echo "usage: SHC_MODEL=/path/to/model.gguf $0" >&2
    exit 2
fi
make silicon_hc silicon_hcctl >/dev/null

# item emotion joy,fear,surprise,disgust. Recall probe is separate.
PROBE="0.55,0.25,0.35,0.15"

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

    burn_item() {
        text=$1
        tag=$2
        if [ "$emo" = 1 ]; then
            est=$(./silicon_hcctl emotion "$tag" | tr -d '\r')
            echo "mode=$mode emotion=$est tag=$tag"
            case $est in
                EMOTION_SET) ;;
                *) echo "emotion failed" >&2; cat "$LOG" >&2; kill "$PID" 2>/dev/null || true; exit 1 ;;
            esac
        fi
        got=$(./silicon_hcctl burn "$text" | tr -d '\r')
        echo "mode=$mode burn=$got text=$text"
        case $got in
            BURNED) ;;
            *) echo "burn failed" >&2; cat "$LOG" >&2; kill "$PID" 2>/dev/null || true; exit 1 ;;
        esac
    }

    burn_item "The hippocampus stores associative memories." "0.90,0.05,0.10,0.02"
    burn_item "Clifford rotors turn vectors in a plane." "0.10,0.15,0.85,0.05"
    burn_item "Mainz sits on the Rhine." "0.20,0.10,0.15,0.05"
    burn_item "Paris is the capital of France." "0.70,0.05,0.40,0.02"
    burn_item "Bicycles use pedals and two wheels." "0.15,0.20,0.10,0.05"
    burn_item "Oxygen and glucose feed cortical neurons." "0.05,0.40,0.20,0.10"
    burn_item "Vulkan queues submit compute shaders." "0.10,0.05,0.20,0.70"
    burn_item "Bread dough rises because yeast exhales gas." "0.40,0.05,0.15,0.05"
    burn_item "Saturn wears a bright ring of ice." "0.25,0.05,0.60,0.02"
    burn_item "A violin bow drags horsehair across strings." "0.55,0.05,0.30,0.02"
    burn_item "Monsoon rain floods the rice terrace." "0.05,0.70,0.15,0.20"
    burn_item "Copper wire carries current to the lamp." "0.10,0.10,0.10,0.55"
    burn_item "The library closes at dusk." "0.05,0.25,0.05,0.10"
    burn_item "Granite cliffs face the ocean." "0.05,0.15,0.25,0.05"

    if [ "$emo" = 1 ]; then
        est=$(./silicon_hcctl emotion "$PROBE" | tr -d '\r')
        echo "mode=$mode recall_probe=$est tag=$PROBE"
        case $est in
            EMOTION_SET) ;;
            *) echo "probe failed" >&2; kill "$PID" 2>/dev/null || true; exit 1 ;;
        esac
    fi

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
    one "Which brain region links one experience to another?" "The hippocampus stores associative memories."
    one "A geometric spin changes direction without stretching." "Clifford rotors turn vectors in a plane."
    one "That German city lies beside a major European river." "Mainz sits on the Rhine."
    one "The French seat of government sits inland." "Paris is the capital of France."
    one "A two-wheeled vehicle is powered by the rider." "Bicycles use pedals and two wheels."
    one "Brain cells need sugar and air to fire." "Oxygen and glucose feed cortical neurons."
    one "The graphics driver runs a parallel kernel." "Vulkan queues submit compute shaders."
    one "Fermentation inflates the loaf before baking." "Bread dough rises because yeast exhales gas."
    one "The sixth planet shows a frozen halo." "Saturn wears a bright ring of ice."
    one "That instrument speaks when hair scrapes the cord." "A violin bow drags horsehair across strings."
    one "Seasonal storms drown the paddy." "Monsoon rain floods the rice terrace."
    one "Electrons travel along the metal toward the bulb." "Copper wire carries current to the lamp."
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
echo "pairs=12 distractors=2 probe=$PROBE"
echo "embed=llama.cpp folded into 64 bins; seq embedding or last token"
run_mode cosine 0 0
run_mode emotion 0 1
run_mode clifford 1 0
run_mode both 1 1
