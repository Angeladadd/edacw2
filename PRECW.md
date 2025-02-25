# Dataset and Analysis Selection

Author: Chenge Sun \<chenge.sun.24@ucl.ac.uk\>

### Pipeline and Dataset

The analysis pipeline will be a classic image-processing pipeline that contains the following sequential steps:
1. Image classification  
2. Feature extraction  
3. Similarity retrieval: the top K similar images will be retrieved from distributed machines

**ResNet152** will be used for image classification and feature extraction, while **cosine similarity** will be applied for similarity retrieval.
ResNet152 can be obtained by simply running:
```model = torchvision.models.resnet152(pretrained=True)``` 


The dataset for the capacity test will be [OpenImages](https://storage.googleapis.com/openimages/web/index.html). It contains 9,178,275 images, which is certainly large enough for a 24-hour computation. The approximate execution time is estimated as follows:

- **Time Estimation**:  
  - 3,000 images covering 3 classes were used for a test.  
  - All 3,000 images passed through the three steps of the pipeline, taking 21 minutes on a single thread.  
  - To run for over 24 hours, the dataset should include about 3,300,000 images, which is less than the total number of images in the full OpenImages dataset.

- **Disk Usage**:  
  - 3,000 images require 900 MB of storage.  
  - By inference, 3,300,000 images would require ~1,100 GB, which exceeds the system's limits.  
  - To address this, a message queue will handle downloaded images, deleting them after consumption. In this way, the dataset size is constrained only by the output data.  
  - For 3,000 images, the output is 27 MB, so for 3,300,000 images, it would be ~33 GB.

OpenImages can be installed with:```pip install openimages```.

### Distributed System Implementation

1. **Celery** or **CWL** will be used to manage the workflow.
2. **Slurm** will be used to submit batch jobs of the pipeline.  
3. **MPI** will be used to rank the top K similar images from different machines.  
4. **RabbitMQ** will be used to pass input and output data.

#### Alternatives and Concerns

The above solution was chosen to practice the technologies we learned in the lectures. An alternative that might be better in some cases is using **Spark Streaming** and **Kafka**. In that scenario:

1. Spark would download the dataset and send it to Kafka.  
2. Meanwhile, Spark Streaming would consume data from Kafka and run the pipeline, with the top K similarity step handled by a `reduce` operation.

However, this alternative does not use the same tech stack that we learned in the lectures. I am still considering whether my desire to practice lecture technologies for this coursework is justification enough to avoid using Kafka and Spark Streaming in the final report.

