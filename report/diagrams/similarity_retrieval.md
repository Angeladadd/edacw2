sequenceDiagram
    participant Main
    participant Rank0
    participant RankN
    participant BeeGFS
    participant OpenMP

    Main->>+Rank0: MPI_Init()
    Main->>+RankN: MPI_Init()
    
    Rank0->>BeeGFS: List feature shards
    BeeGFS-->>Rank0: Return shard list
    
    par Distributed Processing
        Rank0->>Rank0: Allocate local shards
        RankN->>RankN: Allocate local shards
        
        loop For each feature path (parallel)
            par OpenMP Threads
                OpenMP->>BeeGFS: Read shard files
                RankN->>BeeGFS: Read shard files
                BeeGFS-->>Rank0: Feature data
                BeeGFS-->>RankN: Feature data
            end
        end
        
        RankN->>Rank0: Send local features (MPI_Send)
        Rank0->>Rank0: Aggregate global features
        
        loop Global Feature Processing
            Rank0->>Rank0: Select global feature
            Rank0->>RankN: Bcast feature (MPI_Bcast)
            
            par OpenMP Threads
                Rank0->>OpenMP: Compute top-K
                RankN->>OpenMP: Compute top-K
                OpenMP-->>Rank0: Local top-K
                OpenMP-->>RankN: Local top-K
            end
            
            RankN->>Rank0: Send local top-K (MPI_Send)
            Rank0->>Rank0: Merge global top-K
        end
    end
    
    Rank0->>BeeGFS: Write final results
    Rank0->>Main: Return status
    RankN->>Main: Return status
    
    Main->>Rank0: MPI_Finalize()
    Main->>RankN: MPI_Finalize()
    Rank0->>-Main: Status sent
    RankN->>-Main: Status sent
