#!/bin/bash

# Submit the first job and capture its job ID.
job1_output=$(sbatch job1_feature_extraction.slurm)
job1_id=$(echo $job1_output | awk '{print $4}')
echo "Submitted Job 1 with ID: ${job1_id}"

# Submit the second job with dependency on Job 1.
job2_output=$(sbatch --dependency=afterok:${job1_id} job2_similarity_retrieval.slurm)
job2_id=$(echo $job2_output | awk '{print $4}')
echo "Submitted Job 2 with ID: ${job2_id}, which depends on Job 1 completion."