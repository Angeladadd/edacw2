sequenceDiagram
    participant Main
    participant FeatureExtractor
    participant ViTOrtSession
    participant OpenMP
    participant BeeGFS
    participant OpenCV

    Main->>FeatureExtractor: new FeatureExtractor()
    Main->>FeatureExtractor: perform_feature_extraction(shardFile, taskId, ...)
    
    FeatureExtractor->>BeeGFS: Open shard TSV (read)
    BeeGFS-->>FeatureExtractor: Return image paths
    
    FeatureExtractor->>ViTOrtSession: create_ort_session(model_path)
    ViTOrtSession-->>FeatureExtractor: Vit model session
    
    loop For each image path (parallel)
        par OpenMP Threads
            OpenMP->>FeatureExtractor: Process image path
            FeatureExtractor->>BeeGFS: Check file exists (stat)
            BeeGFS-->>FeatureExtractor: File status
            
            alt File exists
                FeatureExtractor->>OpenCV: imread(path)
                OpenCV-->>FeatureExtractor: Loaded image
                FeatureExtractor->>FeatureExtractor: preprocess_image_with_aug()
                FeatureExtractor->>FeatureExtractor: convert_to_tensor()
                FeatureExtractor->>ViTOrtSession: run_batch_inference()
                ViTOrtSession-->>FeatureExtractor: Features tensor
                FeatureExtractor->>FeatureExtractor: compute_mean_features()
                
                critical Write to TSV
                    FeatureExtractor->>BeeGFS: Write feature line (path + features)
                end
            else File missing
                FeatureExtractor->>FeatureExtractor: Skip processing
            end
        end
    end
    
    FeatureExtractor->>BeeGFS: Close feature file
    FeatureExtractor-->>Main: Return completion status