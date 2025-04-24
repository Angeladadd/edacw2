#!/bin/bash
#SBATCH --job-name=similarity_retrieval
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=3
#SBATCH --time=02:00:00
#SBATCH --output=sim_%j.out
#SBATCH --error=sim_%j.err

module load mpi

# 只用 eth0 网卡做 OOB（控制通道）和 BTL TCP（数据通道）
export OMPI_MCA_oob_tcp_if_include=eth0
export OMPI_MCA_btl_tcp_if_include=eth0

# 限定 MPI 数据端口范围为 40000–40999
export OMPI_MCA_btl_tcp_port_min_v4=40000
export OMPI_MCA_btl_tcp_port_range_v4=1000

# （可选）打开更详细的 TCP 调试输出
export OMPI_MCA_oob_tcp_verbose=10
export OMPI_MCA_btl_base_verbose=100

srun --mpi=pmix ./similarity_retrieval 10 1000 /beegfs/almalinux/features_benchmark /beegfs/almalinux/similarity
