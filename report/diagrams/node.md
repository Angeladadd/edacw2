```mermaid
graph LR
    A[本地HDD1] -->|元数据| B[BeeGFS存储服务]
    A -->|热数据| B
    C[本地HDD2] -->|对象存储| B
    D[CPU核心] -->|2核| E[存储服务]
    D -->|2核| F[计算任务]
```