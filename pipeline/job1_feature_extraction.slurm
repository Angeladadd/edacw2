#!/bin/bash
#SBATCH --job-name=feature_extraction
#SBATCH --array=0-127%4        # run up to 4 at once
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=3
#SBATCH --time=04:00:00
#SBATCH --output=/beegfs/almalinux/slurm_shared_logs/feat_job-%j_task-%t_node-%N.out 
#SBATCH --error=/beegfs/almalinux/slurm_shared_logs/feat_job-%j_task-%t_node-%N.err

SHARD_DIR=$1
FEATURES_DIR=$2
NUM_AUGMENTATIONS=$3

IDX=$(printf "%04d" $SLURM_ARRAY_TASK_ID)
shardFile=${SHARD_DIR}/chunk_${IDX}

export OMP_NUM_THREADS=3
./feature_extraction $shardFile $FEATURES_DIR $NUM_AUGMENTATIONS