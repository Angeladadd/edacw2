#!/bin/bash
#SBATCH --job-name=similarity_retrieval
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --time=02:00:00
#SBATCH --output=similarity_retrieval_%j.out
#SBATCH --error=similarity_retrieval_%j.err

module load mpi

srun --mpi=pmix ./mpi/similarity_retrieval /beegfs/almalinux/features /beegfs/almalinux/similarity 10
