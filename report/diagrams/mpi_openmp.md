```mermaid
graph TB
    A[MPI进程] --> B[OpenMP主线程]
    B --> C[图像解码]
    B --> D[预处理]
    B --> E[ResNet推理]
    B --> F[特征存储]
    style A fill:#8cf
    style B fill:#f96
```