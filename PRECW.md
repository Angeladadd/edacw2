# Pre-Coursework dataset and analysis selection

Author: Chenge Sun\<chenge.sun.24@ucl.ac.uk>

## Analysis pipeline

The analysis pipeline will be a classic image pipeline that contains the following steps sequentially:

1. Image classification
2. Feature extraction
3. Similarity retrieval: topK similar images will be retrieved from distributed machines and the result will be merged using MPI

ResNet152 will be used to do image classification and feature extraction tasks, while cosine similarity will be applied for the similarity retrieval.

### Model access

ResNet152 is easy to obtain by simply running ```model = torchvision.models.resnet152(pretrained=True)``` 


## Testing datasets

Datasets for capaticity test will be [OpenImages](https://storage.googleapis.com/openimages/web/index.html). It contains 9,178,275 images which is surely enough for the 24 hours computation. The detailed estimation of execution time is as follow:

3000 images with 3 classes were tested during time estimation. All 3000 images were passed the 3 steps of the whole pipeline and it took 21 mins to finish on a single thread.
To get the pipeline running over 24 hours, the dataset should have 3,300,000 images which is less than how many OpenImages full dataset has. For disk usage, as 3000 images takes 900MB, we can infer it will take 1100GB for 3,300,000 images, which exceeds the system limitation. The pipeline will use message queue to pass the downloaded images and delete them after being consumed. In this way, the dataset size will be only constrained by the output data. For 3000 images, the output is 27M, we can infer for 3,300,000 images it will be 33GB.
 

### Data access

OpenImages dataset is easy to access by ```pip install openimages```.

## Distributed system implementation

1. Celery or cwl will be used to manage the workflow, which contains:
    - data downloading and dispatching
    - pipeline running
    - result collection
2. Slurm will be used to submit batch jobs
3. MPI will be used to rank topK similar images from different machines
4. RabbitMQ will be used to pass input and output data.

### Alternatives and Concerns

The above solution was considered to practice what we have learned from the lectures. An alternative that I think might be better in this case would be using Spark Streaming and Kafka. In this case the implementation will be:

1. Spark to download datasets and sent to Kafka
2. In the meantime, Spark Streaming consumes data from Kafka and run the pipeline. The topK similarity will be implemented by its reduce operation.

However, this solution doesn't use tech stacks that we learned from lectures. I am wondering if the reason that I want to practice those from the lectures in this coursework is strong enough when doing justification of not choosing Kafka and Spark Streaming in the report.

