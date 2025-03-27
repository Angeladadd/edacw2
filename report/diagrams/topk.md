```mermaid
graph TD
    A[本地TopK] --> B[节点内归并]
    B --> C[区域归并中心]
    C --> D[全局最终归并]
    D --> E[结果校验]
    
    subgraph 容错机制
    E -->|校验失败| F[重新计算分片]
    F --> A
    end
```