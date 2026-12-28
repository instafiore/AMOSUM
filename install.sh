#!/bin/bash
(
    cd "$(dirname "${BASH_SOURCE[0]:-$0}")" || exit 1

    if [ -z "$CONDA_PREFIX" ]; then
        echo "No conda environment is active: run 'conda activate amosum-aij'" >&2
        exit 1
    fi
    export PATH="$CONDA_PREFIX/bin:$PATH"

    if python -m pip show amosum > /dev/null 2>&1; then
        echo "The package amosum is already installed in $CONDA_PREFIX and would clash with this version: activate the environment amosum-aij, or run 'python -m pip uninstall amosum' if it is not needed there" >&2
        exit 1
    fi

    wasp=""
    if [ -n "$1" ]; then
        if [ ! -f "$1" ] || [ ! -x "$1" ]; then
            echo "wasp not found or not executable: $1" >&2
            exit 1
        fi
        wasp="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
    fi

    make -C amosum/amoclingo/propagator_clingo_c clean || exit 1
    make -C amosum/amoclingo/propagator_clingo_c release -j || exit 1
    python -m pip install -e . || exit 1

    amowasp="${CONDA_PREFIX:?}/bin/amowasp-aij"
    if [ -n "$wasp" ]; then
        {
            echo '#!/bin/bash'
            printf 'export WASP_EXE=%q\n' "$wasp"
            printf 'exec %q -O -m amosum.amowasp "$@"\n' "$CONDA_PREFIX/bin/python"
        } > "$amowasp" && chmod +x "$amowasp" || exit 1
        echo "Installed amoclingo-aij and amowasp-aij (wasp: $wasp)"
    else
        rm -f "$amowasp"
        echo "Installed amoclingo-aij (no wasp path given: amowasp-aij not installed)"
    fi
)
