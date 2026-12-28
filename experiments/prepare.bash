#!/bin/bash

cd "$(dirname "$0")" || exit 1

SERVER=clown
SERVER_RESULT_HOME=/home/mazzotta/Experiments/repository-of-results-amosum
if [[ $# -gt 0 && $1 != -* ]]; then
    RESULT_DIR="$1"
    shift
else
    RESULT_DIR=$(ssh "$SERVER" "cd '$SERVER_RESULT_HOME' && ls -1d 202*:amosum-aij*/" | sort | tail -n 1)
    RESULT_DIR=${RESULT_DIR%/}
    if [[ -z $RESULT_DIR ]]; then
        echo "No amosum-aij experiment found in $SERVER:$SERVER_RESULT_HOME" >&2
        exit 1
    fi
    echo "Latest experiment: $RESULT_DIR"
fi

LOCAL_RESULT_RES=results_res
RESULT_TSV=results_tsv

OUT="$LOCAL_RESULT_RES/$RESULT_DIR"
OUTPUT="$RESULT_TSV/$RESULT_DIR.tsv"
mkdir -p "$OUT" "$RESULT_TSV"

FILTER=(--exclude='res.extractor.*' --include='/res.*' --exclude='*')
rsync -av "${FILTER[@]}" "$@" "$SERVER:$SERVER_RESULT_HOME/$RESULT_DIR/" "$OUT/" || exit 1

for opt in "$@"; do
    if [[ $opt == -n || $opt == --dry-run ]]; then
        echo "Dry run: $OUTPUT not written"
        exit 0
    fi
done

shopt -s nullglob
files=("$OUT"/res.*)
if [[ ${#files[@]} -eq 0 ]]; then
    echo "No res.* files in $OUT" >&2
    exit 1
fi

if [[ -f $OUTPUT ]]; then
    cp "$OUTPUT" "$OUTPUT.bak"
    echo "Old TSV saved as $OUTPUT.bak"
fi

echo "Writing into -> $OUTPUT"
for f in "${files[@]}"; do
    name=$(basename "$f")
    name=${name#res.}
    bench=${name%%.*}
    solver=${name#"$bench".}
    solver=${solver%.txt}
    solver=${solver%.*}

    awk -F'\t' -v OFS='\t' -v expid="$RESULT_DIR" -v bench="$bench" -v solver="$solver" '
        {
            inst = $1
            sub(/^[ \t]+/, "", inst)
            sub(/.*\//, "", inst)
            sub(/\.out$/, "", inst)
            if (inst ~ /encoding|checker/ || inst ~ /^(model\.(py|mzn)|cpsat_cli\.py)$/)
                next
            line = expid OFS bench OFS inst OFS solver OFS
            for (i = 1; i <= NF; i++)
                if ($i != "unk")
                    line = line $i OFS
            print line
        }' "$f"
done > "$OUTPUT"

echo "$(wc -l < "$OUTPUT" | tr -d ' ') runs from ${#files[@]} files"

ncols=$(awk -F'\t' '{print NF}' "$OUTPUT" | sort -u)
if [[ $(wc -l <<< "$ncols") -gt 1 ]]; then
    echo "WARNING: lines with a different number of columns:" >&2
    awk -F'\t' '{print NF}' "$OUTPUT" | sort | uniq -c >&2
fi
