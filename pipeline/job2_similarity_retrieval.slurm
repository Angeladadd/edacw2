#!/bin/bash
#SBATCH --job-name=similarity_retrieval
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=3
#SBATCH --time=02:00:00
#SBATCH --output=sim_%j.out
#SBATCH --error=sim_%j.err

module load mpi

export OMP_NUM_THREADS=3
srun --mpi=pmix ./similarity_retrieval 10 1000 /beegfs/almalinux/features /beegfs/almalinux/similarity
