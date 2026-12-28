#!/bin/bash

trap ":" 24 15

FILENAME="$1"
if [[ -z "$FILENAME" ]]; then
  echo "usage: $0 INSTANCE_FILE" >&2
  exit 2
fi

AMOSUM_HOME=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
export PYTHONPATH="$AMOSUM_HOME"

INSTANCE_FOLD=$(dirname "$FILENAME")
instance_basename=$(basename "$FILENAME")

ENCODING="$INSTANCE_FOLD/encoding-amosum-amo.asp"

if [[ $instance_basename == encoding* ]]; then
  echo "Ignoring $FILENAME"
  exit 0
fi

mkdir -p configuration

OPTS=()
add(){ [[ -n "$2" ]] && OPTS+=("--$1=$2"); }

add reason minfly
add lazy true
add lang cpp
add static-mpc true

AMOCLINGO=(python -P -O -m amosum.amoclingo)
CMD=("${AMOCLINGO[@]}" "${OPTS[@]}" "--encoding=$ENCODING" "--instance=$FILENAME")

options_file=configuration/options
help_file=configuration/help

[[ ! -s $options_file ]] && printf '%q\n' "${CMD[@]}" > $options_file
[[ ! -s $help_file ]]    && "${AMOCLINGO[@]}" -h > $help_file

printf 'executing'
printf ' %q' "${CMD[@]}"
printf '\n'

"${CMD[@]}"
