```mermaid
sequenceDiagram
    participant User as 用户
    participant Slurm as Slurm控制节点
    participant Worker1-4 as 计算节点
    participant BeeGFS as 分布式存储
    
    User->>Slurm: 1. sbatch提交作业请求
    Note over User,Slurm: 包含参数：<br/>- 节点数<br/>- CPU/内存需求<br/>- 检查点间隔
    
    Slurm->>Slurm: 2. 队列调度与资源分配
    Note right of Slurm: 调度策略：<br/>- Fairshare<br/>- 优先级队列<br/>- 资源匹配
    
    Slurm->>Worker1-4: 3. srun分发任务
    Note over Slurm,Worker1-4: MPI_Comm_spawn启动进程<br/>设置环境变量：<br/>SLURM_JOB_NODELIST<br/>SLURM_CPUS_PER_TASK
    
    loop 4. 特征处理流水线（并行）
        Worker1-4->>BeeGFS: 4.1 读取原始图像分片
        BeeGFS-->>Worker1-4: 返回图像数据
        Worker1-4->>Worker1-4: 4.2 OpenMP并行处理
        Note over Worker1-4: 流水线阶段：<br/>- 解码<br/>- ResNet50推理<br/>- FP16量化
        Worker1-4->>BeeGFS: 4.3 存储特征向量
        Worker1-4->>Slurm: 4.4 定期心跳汇报
    end
    
    Worker1-4->>Slurm: 5. 本地完成信号
    Slurm->>Slurm: 6. 全局状态聚合
    alt 所有节点完成
        Slurm->>Worker1-4: 7. 触发全局TopK计算
        Worker1-4->>BeeGFS: 7.1 读取特征数据
        Worker1-4->>Worker1-4: 7.2 本地TopK筛选
        Worker1-4->>Slurm: 7.3 提交本地结果
        Slurm->>Slurm: 7.4 多路归并排序
        Slurm->>BeeGFS: 7.5 存储全局TopK
    else 超时/失败
        Slurm->>Worker1-4: 7. 终止任务<br/>并记录检查点
    end
    
    Slurm->>User: 8. 作业完成通知
    Note over Slurm,User: 包含：<br/>- 执行时间<br/>- 资源用量<br/>- 结果路径
    User->>BeeGFS: 9. 访问最终结果
```