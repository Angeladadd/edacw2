#!/usr/bin/env bash
###############################################################################
# run_bench_np_omp.sh  ——  Sweep NP (MPI ranks) *and* OMP threads
###############################################################################
set -Eeuo pipefail

########################################
# 0. Run parameters
########################################
FEATURE_DIR=${1:-/beegfs/almalinux/features_benchmark}
RESULT_ROOT=${2:-$HOME/bench_np_omp}
mkdir -p "$RESULT_ROOT"
BIN=./benchmark_sr                # Executable file (linked with IPM)

HOSTS=(workernode1 workernode2 workernode3 workernode4)
CPUS_PER_NODE=3                           # Physical cores per node

# Parameter matrix
K_LIST=(5 10 20)
D_LIST=(1000)
RPN_LIST=(1 2 3)      # Ranks per node (can add 2, 3…)
T_LIST=(1 2 3)        # Threads per rank (can add 4…)

########################################
# 1. Check input
########################################
[[ -d $FEATURE_DIR ]]  || { echo "FEATURE_DIR does not exist"; exit 1; }
[[ -x $BIN ]]          || { echo "$BIN not found, please make it first"; exit 1; }

timestamp=$(date +%F_%H%M)
ROOT=${RESULT_ROOT%/}/$timestamp
mkdir -p "$ROOT"

########################################
# 2. Traverse matrix
########################################
for K in "${K_LIST[@]}"; do
  for D in "${D_LIST[@]}"; do
    for RPN in "${RPN_LIST[@]}"; do
      for T in "${T_LIST[@]}"; do

        # ——— Physical core constraint: RPN * T cannot exceed physical cores per node ———
        if (( RPN * T > CPUS_PER_NODE )); then
          echo "Skip  K=${K} D=${D}  RPN=${RPN} T=${T}  (exceeds cores)"
          continue
        fi

        NP=$(( RPN * ${#HOSTS[@]} ))           # Total MPI processes
        MAP="ppr:${RPN}:node"

        RUN_DIR=$ROOT/K${K}_D${D}_R${RPN}_T${T}
        mkdir -p "$RUN_DIR/ipm_logs"

        # Environment variables
        export OMP_NUM_THREADS=$T
        export OMP_PLACES=cores
        export OMP_PROC_BIND=close

        export IPM_LOG=ON
        export IPM_HPM="PAPI_TOT_CYC,PAPI_TOT_INS,PAPI_L3_TCM,PAPI_TLB_DM"
        export IPM_LOGDIR=$RUN_DIR/ipm_logs

        echo "===  K=$K D=$D  RPN=$RPN  T=$T  NP=$NP  ===" | tee "$RUN_DIR/run.log"

        mpirun -np $NP --map-by $MAP -host $(IFS=,; echo "${HOSTS[*]}") \
               "$BIN" "$K" "$D" "$FEATURE_DIR" "$RUN_DIR" \
               2>&1 | tee -a "$RUN_DIR/run.log"

        echo "---  Completed → $RUN_DIR  ---" | tee -a "$RUN_DIR/run.log"
        echo
      done
    done
  done
done

echo "All experiments completed! Results directory: $ROOT"
