#!/bin/bash
set -u

expName="experiments-amosum-aij"
EXP=/home/mazzotta/Experiments
AMOSUM_HOME=$EXP/solvers/bin_fiorentino/AMOSUM-AIJ
SCRIPTS=$AMOSUM_HOME/scripts
AMOSUM_BIN=$AMOSUM_HOME/amosum/amoclingo/propagator_clingo_c/bin/amosum_cpp
ENCODINGS=$AMOSUM_HOME/experiments/server-encodings
LOG="$EXP/log.amosum-aij"

TO_COPY=(batch-amosum-aij.bash)
NEEDED=(check_aij.py amosum-scripts/amoclingo-lg=c-r=minfly-l=t.sh amosum-scripts/amoclingo-lg=c-r=nomin-l=t.sh)
NEEDED_EXP=(parallelRunner.bash extractorFiore.bash)
BENCHMARKS=(GraphColouring Knapsack Kakuro NurseScheduling-Italy)

running=$(screen -ls | grep -o "[.]experiments-[^[:space:]]*" | head -n 1)
if [[ -n $running ]]; then
    echo "screen session ${running#.} is already running (screen -r ${running#.} to attach)" >&2
    exit 1
fi

[[ -x $AMOSUM_BIN ]] || { echo "amosum not compiled: $AMOSUM_BIN" >&2; exit 1; }

for f in "${NEEDED[@]}"; do
    [[ -f $SCRIPTS/$f ]] || { echo "missing $SCRIPTS/$f" >&2; exit 1; }
done

for f in "${NEEDED_EXP[@]}"; do
    [[ -f $EXP/$f ]] || { echo "missing $EXP/$f" >&2; exit 1; }
done

for b in "${BENCHMARKS[@]}"; do
    src="$ENCODINGS/$b/encoding-amosum-amo.asp"
    dst="$EXP/instances/$b/encoding-amosum-amo.asp"
    [[ -f $src ]] || { echo "missing $src" >&2; exit 1; }
    [[ -d $EXP/instances/$b ]] || { echo "missing $EXP/instances/$b" >&2; exit 1; }
    if [[ ! -e $dst ]]; then
        cp "$src" "$dst" || { echo "cannot copy $src" >&2; exit 1; }
        echo "copied $b/encoding-amosum-amo.asp"
    elif ! cmp -s "$src" "$dst"; then
        echo "$dst differs from $src" >&2
        exit 1
    fi
done

for f in "${TO_COPY[@]}"; do
    cp "$SCRIPTS/$f" "$EXP/$f" || { echo "cannot copy $SCRIPTS/$f" >&2; exit 1; }
    chmod u+x "$EXP/$f"
    echo "copied $f ($(date -r "$SCRIPTS/$f" '+%Y-%m-%d %H:%M'))"
done

cd "$EXP" || exit 1

screen -dmS "$expName" bash -c "
    {
        source ~/miniconda3/etc/profile.d/conda.sh &&
        conda activate amosum-aij || { echo 'cannot activate conda env amosum-aij'; exit 1; }
        command -v amoclingo-aij || { echo 'amoclingo-aij not installed: run ./install.sh'; exit 1; }
        echo \"started \$(date)\"
        bash batch-amosum-aij.bash
        rc=\$?
        echo \"finished \$(date) with exit code \$rc\"
    } &> '$LOG'
"

echo "started screen session $expName; log: $LOG"
echo "follow it with: tail -f $LOG"
