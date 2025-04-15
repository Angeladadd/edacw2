#!/bin/bash
#SBATCH --job-name=similarity_retrieval
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --time=01:00:00
#SBATCH --output=similarity_retrieval_%j.out
#SBATCH --error=similarity_retrieval_%j.err

module load mpi

# Optionally add dependency here, or set it via a wrapper script:
# For example: #SBATCH --dependency=afterok:<job1_job_id>

srun ./mpi/similarity_retrieval