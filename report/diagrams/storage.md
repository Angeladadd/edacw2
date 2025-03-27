```mermaid
graph LR
    subgraph 特征存储优化
    A[Worker内存] -->|MPI_FILE_WRITE_ALL| B[BeeGFS特征池]
    B --> C[按分片存储]
    C --> D[全局可见性校验]
    end
```