#!/bin/bash
#SBATCH --job-name=feature_extraction
#SBATCH --nodes=4               # Adjust node count as needed.
#SBATCH --ntasks-per-node=1     # One MPI task per node.
#SBATCH --time=01:00:00         # Set appropriate walltime.
#SBATCH --output=feature_extraction_%j.out
#SBATCH --error=feature_extraction_%j.err

module load mpi          # Load MPI module.

# Launch the MPI executable.
srun ./mpi/feature_extraction