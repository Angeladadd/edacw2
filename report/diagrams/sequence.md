```mermaid
sequenceDiagram
    participant Client as 客户端
    participant Master as 管理节点
    participant Worker as 计算/存储节点
    participant BeeGFS as 分布式存储
    participant Redis as 缓存服务

    Client->>Master: 提交图像数据集
    Note over Master: 哈希分片策略生成
    
    Master->>Worker: MPI_Scatter(分片路径)
    loop 分片存储优化
        Worker->>Worker: 合并小文件为16MB块
        Worker->>Worker: 计算CRC32校验码
        Worker->>BeeGFS: RDMA写元数据(HDD1)
        Worker->>BeeGFS: 批量写对象数据(HDD2)
        BeeGFS-->>Worker: 返回存储位置映射
        Worker->>Master: MPI_Send(存储确认)
    end
    
    Master->>Worker: MPI_Bcast(启动特征计算)
    loop 流水线特征提取
        Worker->>Worker: OpenMP加载批次图像
        Worker->>Worker: SIMD加速预处理
        Worker->>Worker: ResNet50+FP16量化
        Worker->>Worker: 本地特征缓存(LRU)
        Worker->>BeeGFS: 异步批量写特征
        Worker->>Master: MPI_Send(进度报告)
    end
    
    Master->>Worker: MPI_Bcast(启动索引构建)
    loop 可靠索引构建
        Worker->>Worker: 加载本地特征
        Worker->>Worker: 构建HNSW分片索引
        Worker->>Worker: 生成索引校验和
        Worker->>Master: MPI_Allgather(路由表)
        Master-->>Worker: 返回全局路由版本
        Worker->>BeeGFS: 持久化索引分片
    end
    
    Client->>Master: 提交查询请求
    Master->>Worker: MPI_Bcast(查询向量+版本)
    loop 分层检索
        Worker->>Worker: 本地HNSW搜索Top100
        Worker->>Worker: 结果校验和验证
        Worker->>Master: MPI_Gather(结果+校验)
        Master->>Master: 多路归并排序
        Master->>Master: 全局TopK校验
    end
    
    Master->>Client: 返回最终结果
    opt 分级持久化
        Master->>BeeGFS: 写HDF5全量结果
        Master->>Redis: 异步缓存热点结果
        Redis-->>Master: 缓存确认
    end
```