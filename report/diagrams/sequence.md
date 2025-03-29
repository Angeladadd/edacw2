```mermaid
sequenceDiagram
    participant User
    participant Slurm
    participant NFS as NFS元数据存储
    participant BeeGFS as BeeGFS高性能存储
    participant Worker as 计算节点

    User->>Slurm: 提交作业
    Slurm->>Worker: 启动MPI进程
    
    Worker->>NFS: 1. 获取TSV分片锁
    activate NFS
    NFS-->>Worker: 返回分片路径(如part-000.tsv)
    deactivate NFS

    loop 混合存储流水线
        Worker->>BeeGFS: 2. 流式读取TSV(顺序读)
        BeeGFS-->>Worker: 返回URL批量数据
        Worker->>Worker: 3. 并行下载图片(HTTP/3)
        Worker->>Worker: 4. ResNet50推理流水线
        Worker->>BeeGFS: 5. 追加写入特征数据
        Worker->>NFS: 6. 更新处理进度
    end

    Worker->>Slurm: 报告分片完成
    Slurm->>BeeGFS: 触发全局TopK计算
    Worker1-4->>BeeGFS: 7.1 读取特征数据
    Worker1-4->>Worker1-4: 7.2 本地TopK筛选
    Worker1-4->>Slurm: 7.3 提交本地结果
    Slurm->>Slurm: 7.4 多路归并排序
    Slurm->>BeeGFS: 7.5 存储全局TopK
    Slurm->>Worker1-4: 7. 终止任务<br/>并记录检查点
    
    Slurm->>User: 8. 作业完成通知
    User->>BeeGFS: 9. 访问最终结果
```