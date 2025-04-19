#!/bin/bash
#SBATCH --job-name=feature_extraction
#SBATCH --array=0-15%4        # run up to 4 at once
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=3
#SBATCH --time=01:00:00
#SBATCH --output=feat_%j.out
#SBATCH --error=feat_%j.err

export SHARD_DIR=/beegfs/almalinux/shards
IDX=$(printf "%02d" $SLURM_ARRAY_TASK_ID)
shardFile=${SHARD_DIR}/chunk_${IDX}

export OPMP_NUM_THREADS=3
./mpi/feature_extraction $shardFile