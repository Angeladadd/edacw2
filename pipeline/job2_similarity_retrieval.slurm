#!/bin/bash
#SBATCH --job-name=similarity_retrieval
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=3
#SBATCH --time=02:00:00
#SBATCH --output=/beegfs/almalinux/slurm_shared_logs/sim_job-%j_task-%t_node-%N.out 
#SBATCH --error=/beegfs/almalinux/slurm_shared_logs/sim_job-%j_task-%t_node-%N.err

TOP_K=$1
FEATURE_DIM=$2
FEATURES_DIR=$3
SIMILARITY_DIR=$4

module load mpi

export OMP_NUM_THREADS=3
srun --mpi=pmix ./similarity_retrieval $TOP_K $FEATURE_DIM $FEATURES_DIR $SIMILARITY_DIR