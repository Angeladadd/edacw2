#!/bin/bash

NUM_SHARDS=$1
SHARD_DIR=$2
FEATURE_DIR=$3
NUM_AUGMENTATIONS=$4
TOPK=$5
D=1000
SIMILARITY_DIR=$6

ARRAY_END=$((NUM_SHARDS - 1))
# Submit the first job and capture its job ID.
job1_output=$(sbatch --array=0-$ARRAY_END%4 job1_feature_extraction.slurm $SHARD_DIR $FEATURE_DIR $NUM_AUGMENTATIONS)
job1_id=$(echo $job1_output | awk '{print $4}')
echo "Submitted Job 1 with ID: ${job1_id}"

# Submit the second job with dependency on Job 1.
job2_output=$(sbatch --dependency=afterok:${job1_id} job2_similarity_retrieval.slurm $TOPK $D $FEATURE_DIR $SIMILARITY_DIR)
job2_id=$(echo $job2_output | awk '{print $4}')
echo "Submitted Job 2 with ID: ${job2_id}, which depends on Job 1 completion."