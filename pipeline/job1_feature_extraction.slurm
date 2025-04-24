#!/bin/bash
#SBATCH --job-name=feature_extraction
#SBATCH --array=0-511%4        # run up to 4 at once
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=3
#SBATCH --time=04:00:00
#SBATCH --output=feat_%j.out
#SBATCH --error=feat_%j.err

export SHARD_DIR=/beegfs/almalinux/shards
IDX=$(printf "%02d" $SLURM_ARRAY_TASK_ID)
shardFile=${SHARD_DIR}/chunk_${IDX}

export OMP_NUM_THREADS=3
./feature_extraction $shardFile /beegfs/almalinux/features 0