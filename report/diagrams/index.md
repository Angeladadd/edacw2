```mermaid
graph TD
    A[加载本地特征] --> B[构建本地HNSW]
    B --> C[路由表注册]
    C --> D[全局一致性检查]
    D --> E[索引持久化]
    
    subgraph 关键改进
    C -->|MPI_Allgather| F[全局路由表]
    D -->|校验签名| G[特征数据校验码]
    end
```