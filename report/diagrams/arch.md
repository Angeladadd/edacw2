```mermaid
graph TD
    subgraph 集群节点1-4
    A[BeeGFS存储服务] --> B[[元数据存储]]
    A --> C[[原始图像存储]]
    A --> D[[特征向量存储]]
    
    E[MPI Worker进程] -->|本地优先读写| A
    E --> F[OpenMP线程池]
    F --> G[ResNet50特征提取]
    F --> H[FAISS索引构建]
    end
    
    I[管理节点] -->|MPI任务调度| J[节点1]
    I -->|MPI任务调度| K[节点2]
    I -->|MPI任务调度| L[节点3]
    I -->|MPI任务调度| M[节点4]
    
    N[客户端] -->|提交查询| I
    I -->|结果返回| N
    
    style A fill:#f9d,stroke:#333
    style E fill:#8cf,stroke:#333
    style I fill:#4a4,stroke:#333```
