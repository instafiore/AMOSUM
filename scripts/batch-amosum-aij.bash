#!/bin/bash

cd "$(dirname "$0")" || exit 1

SCRIPTS_HOME=/home/mazzotta/Experiments/solvers/bin_fiorentino/AMOSUM-AIJ/scripts

SOLVER_DIRS=(
    "$SCRIPTS_HOME/amosum-scripts"
)
RESULT_HOME=repository-of-results-amosum
NCPU=40
EXEC_DATE=$(date +%Y-%m-%d-%H-%M)

CHECKER="$SCRIPTS_HOME/check_aij.py"
CHECK_TIMEOUT=300s
ENABLE_CORRECTNESS=1

expName="amosum-aij"
expDescription="gc-kn-kk-ns"
EXEC_ID="$EXEC_DATE${expName:+:$expName}${expDescription:+:$expDescription}"
RESULT_DIR="$RESULT_HOME/$EXEC_ID"

mkdir -p "$RESULT_DIR"

[[ -d results ]] && mv results "results.old.$(date +%Y-%m-%d-%H-%M-%S)"
mkdir -p results
[[ -d configuration ]] && mv configuration "configuration.old.$(date +%Y-%m-%d-%H-%M-%S)"

avoid_conf=()

FAILED_CHECKS=0
FAILURES_FILE="$RESULT_DIR/correctness_failures.txt"

check_correctness() {
    local instance_path="$1" instance_dir_name="$2" s="$3"
    local res_dir="$RESULT_DIR/$instance_dir_name.$s"
    local log="$res_dir/correctness/correctness.log"
    local filePyrl file f rc run_rc encoding

    mkdir -p "$res_dir/correctness"
    exec 3>>"$log"

    encoding="$instance_path/encoding-checker-full-amo.asp"
    [[ -f $encoding ]] || encoding="$instance_path/encoding-checker-full.asp"

    if [[ ! -f "$encoding" ]]; then
        echo "Encoding $encoding not found, skipping correctness test for $s on $instance_dir_name" >&3
        echo "$s $instance_dir_name (missing encoding $encoding)" >> "$FAILURES_FILE"
        FAILED_CHECKS=$((FAILED_CHECKS + 1))
        exec 3>&-
        return
    fi

    echo "Correctness test for $s on $instance_dir_name during $EXEC_ID (encoding: $(basename "$encoding"))" >&3
    for filePyrl in "$res_dir"/*.pyrl; do
        [[ -e "$filePyrl" ]] || continue
        [[ $filePyrl == *encoding* ]] && continue

        if [[ $(grep -E "\[pyrunlim\] status:" "$filePyrl" | grep -v "complete" | wc -l) -ne 0 ]]; then
            continue
        fi

        file="${filePyrl%.pyrl}.out"
        f=$(basename "${filePyrl%.pyrl}")

        run_rc=$(grep -E "\[pyrunlim\] result:" "$filePyrl" | awk '{print $NF}' | tail -n 1)
        if [[ $run_rc == 0 ]] && grep -q '^Ignoring ' "$file"; then
            echo "Not checked: $file (not an instance)" >&3
            continue
        fi
        case "$run_rc" in
            10|20)
                ;;
            *)
                echo "Run $file completed with exit code ${run_rc:-missing}: stopping the experiment" >&3
                echo "$s $instance_dir_name $f (run exit code ${run_rc:-missing})" >> "$FAILURES_FILE"
                exec 3>&-
                echo "Run $file completed with exit code ${run_rc:-missing}: experiment stopped, see $log" >&2
                exit 1
                ;;
        esac

        timeout "$CHECK_TIMEOUT" python3 "$CHECKER" -p "$encoding" "$file" >&3 2>&1
        rc=$?
        if [[ $rc -ne 0 ]]; then
            echo "Error detected for instance $file (exit code $rc)" >&3
            echo "$s $instance_dir_name $f (exit code $rc)" >> "$FAILURES_FILE"
            FAILED_CHECKS=$((FAILED_CHECKS + 1))
        else
            echo "Check passed for $instance_path $s $f" >&3
        fi
    done

    exec 3>&-
}

run_benchmark() {
    local filter_regex="$1"
    local benchmark="$2"
    local solvers="$3"
    local dirs

    if [[ "$benchmark" == "Normal" ]]; then
        dirs=$(ls -d instances/* | grep -v -E "Lite$|Subset$" | grep -E "$filter_regex")
    else
        dirs=$(ls -d instances/* | grep -P "$benchmark$" | grep -E "$filter_regex")
    fi

    for i in $dirs; do
        INSTANCE_DIR_NAME=$(basename "$i")
        echo "solvers regex: $solvers"
        for sPath in $(find "${SOLVER_DIRS[@]}" -mindepth 1 -maxdepth 1 -type f | sort | grep -P "$solvers"); do
            chmod u=rwx "$sPath"
            s=$(basename "$sPath")

            for avoid in "${avoid_conf[@]}"; do
                regex_solved="${avoid%%-*}"
                benchmark_solved="${avoid#*-}"
                if [[ "$s" =~ $regex_solved ]] && [[ "$INSTANCE_DIR_NAME" =~ $benchmark_solved ]]; then
                    echo "Avoiding $s on $INSTANCE_DIR_NAME during $EXEC_ID"
                    continue 2
                fi
            done

            echo "Executing $s on $INSTANCE_DIR_NAME during $EXEC_ID"
            mkdir -p "results/$INSTANCE_DIR_NAME"
            ./parallelRunner.bash "$NCPU" "$INSTANCE_DIR_NAME" "$sPath"
            echo "Extracting $s on $INSTANCE_DIR_NAME during $EXEC_ID"
            ./extractorFiore.bash "results/$INSTANCE_DIR_NAME" "res.$INSTANCE_DIR_NAME.$s.txt" "$s" > "res.extractor.$INSTANCE_DIR_NAME.$s.txt"
            mv "res.$INSTANCE_DIR_NAME.$s.txt" "res.extractor.$INSTANCE_DIR_NAME.$s.txt" "$RESULT_DIR"

            mv "results/$INSTANCE_DIR_NAME" "$RESULT_DIR/$INSTANCE_DIR_NAME.$s"
            [[ -d configuration ]] && mv configuration "$RESULT_DIR/$INSTANCE_DIR_NAME.$s/configuration"

            if [[ "$ENABLE_CORRECTNESS" == "1" ]]; then
                check_correctness "$i" "$INSTANCE_DIR_NAME" "$s"
            fi

            mkdir -p "$RESULT_DIR/$INSTANCE_DIR_NAME.$s/conf"
            conf=$(grep -l '^executing' "$RESULT_DIR/$INSTANCE_DIR_NAME.$s"/*.out 2>/dev/null | head -n 1)
            [[ -n "$conf" ]] && cp "$conf" "$RESULT_DIR/$INSTANCE_DIR_NAME.$s/conf"
        done
    done
}

SOLVERS=".*/amoclingo-lg=c-r=(nomin|minfly)-l=t\.sh$"

BENCHMARKS=(GraphColouring Knapsack Kakuro NurseScheduling-Italy)

for benchmark in "${BENCHMARKS[@]}"; do
    run_benchmark ".*/$benchmark$" "Normal" "$SOLVERS"
done

if [[ $FAILED_CHECKS -eq 0 ]]; then
    echo "Check passed for all!"
else
    echo "$FAILED_CHECKS correctness check(s) failed, see $FAILURES_FILE"
    exit 1
fi
