```mermaid
graph TB
    subgraph Slurm集群
    A[Slurm控制节点] -->|管理| B[计算节点1]
    A -->|管理| C[计算节点2]
    A -->|管理| D[计算节点3]
    A -->|管理| E[计算节点4]
    end
    
    subgraph 计算节点内部
    B --> F[Slurmd]
    F --> G[MPI进程]
    G --> H[OpenMP线程]
    F --> I[BeeGFS客户端]
    end
    
    J[用户] -->|sbatch提交| A
    I -->|存储| K[BeeGFS存储集群]
    K --> L[元数据服务]
    K --> M[对象存储]
    
    style A fill:#4a4,stroke:#333
    style B fill:#8cf,stroke:#333
    style K fill:#f9d,stroke:#333
    ```
