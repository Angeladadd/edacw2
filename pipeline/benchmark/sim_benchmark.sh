#!/usr/bin/env bash
###############################################################################
# run_bench_np_omp.sh  ——  Sweep NP (MPI ranks) *and* OMP threads
###############################################################################
set -Eeuo pipefail

########################################
# 0. 运行参数
########################################
FEATURE_DIR=${1:-/beegfs/almalinux/features_benchmark}
RESULT_ROOT=${2:-$HOME/bench_np_omp}
mkdir -p "$RESULT_ROOT"
BIN=./benchmark_sr                # 可执行文件（已链接 IPM）

HOSTS=(workernode1 workernode2 workernode3 workernode4)
CPUS_PER_NODE=3                           # 每节点物理核

# 参数矩阵
K_LIST=(5 10 20)
D_LIST=(1000)
RPN_LIST=(1 2 3)      # 每节点 Rank 数（可加 2、3…）
T_LIST=(1 2 3)      # 每 Rank 线程数（可加 4…）

########################################
# 1. 检查输入
########################################
[[ -d $FEATURE_DIR ]]  || { echo "FEATURE_DIR 不存在"; exit 1; }
[[ -x $BIN ]]          || { echo "未找到 $BIN，请先 make"; exit 1; }

timestamp=$(date +%F_%H%M)
ROOT=${RESULT_ROOT%/}/$timestamp
mkdir -p "$ROOT"

########################################
# 2. 遍历矩阵
########################################
for K in "${K_LIST[@]}"; do
  for D in "${D_LIST[@]}"; do
    for RPN in "${RPN_LIST[@]}"; do
      for T in "${T_LIST[@]}"; do

        # ——— 物理核约束：RPN * T 不能超过每节点物理核 ———
        if (( RPN * T > CPUS_PER_NODE )); then
          echo "Skip  K=${K} D=${D}  RPN=${RPN} T=${T}  (超核)"
          continue
        fi

        NP=$(( RPN * ${#HOSTS[@]} ))           # 总 MPI 进程数
        MAP="ppr:${RPN}:node"

        RUN_DIR=$ROOT/K${K}_D${D}_R${RPN}_T${T}
        mkdir -p "$RUN_DIR/ipm_logs"

        # 环境变量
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

        echo "---  完成 → $RUN_DIR  ---" | tee -a "$RUN_DIR/run.log"
        echo
      done
    done
  done
done

echo "全部实验完成！结果目录： $ROOT"
