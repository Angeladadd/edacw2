#include <mpi.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <queue>
#include <cmath>
#include <limits>
#include <filesystem>
#include <chrono>
#include <numeric>
#include <functional>
#include <unistd.h>

#include <prometheus/exposer.h>
#include <prometheus/registry.h>
#include <prometheus/counter.h>
#include <prometheus/gauge.h>

#include "cluster_env.h"
#include "io_utils.h"
#include "logging.h"

using namespace std;
using namespace prometheus;
using namespace std::chrono;

typedef pair<string, vector<float>> FeaturePair;
typedef priority_queue<pair<float, string>, vector<pair<float, string>>, greater<pair<float, string>>> MinHeap;
struct SimRec
{
    string q_path, n_path;
    float sim;
};

const int MAX_PATH_SIZE = 256;

/**
 * @class SimilarityRetrieval
 * @brief A class for distributed similarity retrieval using cosine similarity.
 *
 * This class provides functionality for distributed computation of cosine similarity
 * between feature vectors, leveraging MPI for communication and OpenMP for parallelism.
 * It includes methods for sending and receiving features and similarities, computing
 * top-K similar features, and writing results to disk. Additionally, it integrates
 * Prometheus metrics for performance monitoring.
 *
 * Key Features:
 * - Distributed feature collection and similarity computation.
 * - Efficient top-K similarity retrieval using a min-heap.
 * - MPI-based communication for feature and similarity exchange.
 * - Prometheus metrics for monitoring timing and counters.
 * - Parallelized operations using OpenMP for improved performance.
 *
 * Usage:
 * - Initialize the class with a Prometheus registry and MPI rank.
 * - Use the `similarity_retrieval` method to perform the distributed similarity retrieval.
 *
 * Metris:
 * - Counters:
 *  - collected_features_: Tracks the number of features collected.
 *  - computed_similarities_: Tracks the number of computed similarities.
 * - Gauges:
 *  - feat_send_time_: Time taken to send features.
 *  - feat_receive_time_: Time taken to receive features.
 *  - local_retrieval_time_: Time taken for local retrieval.
 *  - global_retrieval_time_: Time taken for global retrieval.
 *  - write_time_: Time taken to write similarities to disk.
 *  - broadcast_time_: Time taken for broadcasting.
 *  - sim_send_time_: Time taken to send similarities.
 *  - sim_receive_time_: Time taken to receive similarities.
 *  - avg_similarity_: Average similarity value.
 * 
 */
class SimilarityRetrieval
{
    // Prometheus metrics
    Counter *collected_features_;
    Counter *computed_similarities_;
    Counter *failed_similarities_;
    Gauge *feat_send_time_;
    Gauge *feat_receive_time_;
    Gauge *local_retrieval_time_;
    Gauge *global_retrieval_time_;
    Gauge *write_time_;
    Gauge *broadcast_time_;
    Gauge *sim_send_time_;
    Gauge *sim_receive_time_;
    Gauge *avg_similarity_;

public:
    SimilarityRetrieval(std::shared_ptr<Registry> registry, int rank = 0)
    {
        std::vector<std::pair<std::string, Gauge **>> gauges = {
            {"feat_send_time", &feat_send_time_},
            {"feat_receive_time", &feat_receive_time_},
            {"sim_send_time", &sim_send_time_},
            {"sim_receive_time", &sim_receive_time_},
            {"broadcast_time", &broadcast_time_},
            {"avg_similarity", &avg_similarity_},
            {"local_retrieval_time", &local_retrieval_time_},
            {"global_retrieval_time", &global_retrieval_time_},
            {"write_time", &write_time_}};
        for (const auto &[name, gauge_ptr] : gauges)
        {
            auto &fam = prometheus::BuildGauge()
                            .Name(name)
                            .Help("Timing metric: " + name)
                            .Register(*registry);
            *gauge_ptr = &fam.Add({{"rank", std::to_string(rank)}, 
                                   {"task", "similarity_retrieval"}});
        }
        std::vector<std::pair<std::string, Counter **>> counters = {
            {"failed_similarities", &failed_similarities_},
            {"collected_features", &collected_features_},
            {"computed_similarities", &computed_similarities_}};
        for (const auto &[name, counter_ptr] : counters)
        {
            auto &fam = prometheus::BuildCounter()
                            .Name(name)
                            .Help("Count metric: " + name)
                            .Register(*registry);
            *counter_ptr = &fam.Add({{"rank", std::to_string(rank)},
            {"task", "similarity_retrieval"}});
        }
    }

    // Calculate cosine similarity between two vectors
    float cosine_sim(const std::vector<float> &a,
                     const std::vector<float> &b)
    {
        if (a.size() != b.size()) {
            LOG_E("Vectors must be of the same size for cosine similarity.");
            failed_similarities_->Increment();
            return 0.0;
        }
            

        float dot = 0.0, norm_a2 = 0.0, norm_b2 = 0.0;
#pragma omp parallel for reduction(+ : dot, norm_a2, norm_b2)
        for (size_t i = 0; i < a.size(); ++i)
        {
            dot += (a[i]) * b[i];
            norm_a2 += (a[i]) * a[i];
            norm_b2 += (b[i]) * b[i];
        }

        if (norm_a2 == 0.0 || norm_b2 == 0.0)
            return 0.0; // Handle zero vectors

        return dot / (std::sqrt(norm_a2) * std::sqrt(norm_b2));
    }

    // Compute top-K features based on cosine similarity
    vector<pair<string, float>> compute_top_k(const vector<FeaturePair> &features,
                                              const vector<float> &g_feat,
                                              int K)
    {
        LOG_I("Computing top-K features");
        auto start = high_resolution_clock::now();
        MinHeap pq;

#pragma omp parallel
        {
            MinHeap local_pq;

#pragma omp for nowait
            for (const auto &[path, feat] : features)
            {
                // Compute cosine similarity between the global feature and the current feature
                float sim = cosine_sim(feat, g_feat);

                // Add the similarity and path to the local priority queue
                local_pq.push({sim, path});

                // Maintain only the top-K elements in the local priority queue
                if (local_pq.size() > K)
                    local_pq.pop();
            }

#pragma omp critical
            {
                // Merge local priority queues into the global priority queue
                while (!local_pq.empty())
                {
                    pq.push(local_pq.top());
                    local_pq.pop();
                }
            }
        }

        // Extract the top-K elements from the global priority queue
        vector<pair<string, float>> top_k;
        while (!pq.empty())
        {
            std::pair<std::string, float> converted_pair(pq.top().second, pq.top().first);
            top_k.push_back(converted_pair);
            pq.pop();
        }

        // Reverse the order to have the highest similarity first
        reverse(top_k.begin(), top_k.end());

        // Record the time taken for local retrieval
        local_retrieval_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Computed top-K features");
        return top_k;
    }

    // Send features to a rank
    void send_features(int rank, const vector<FeaturePair> &features)
    {
        LOG_I("Sending features to rank {}", rank);
        auto start = high_resolution_clock::now();
        int num_feat = features.size();
        MPI_Send(&num_feat, 1, MPI_INT, rank, 0, MPI_COMM_WORLD);
        for (const auto &[path, feat] : features)
        {
            MPI_Send(path.c_str(), path.size() + 1, MPI_CHAR, rank, 0, MPI_COMM_WORLD);
            MPI_Send(feat.data(), feat.size(), MPI_FLOAT, rank, 0, MPI_COMM_WORLD);
        }
        feat_send_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Sent {} features to rank {}", num_feat, rank);
    }

    // Receive features from a rank
    vector<FeaturePair> receive_features(int rank, int feature_dim)
    {
        LOG_I("Receiving features from rank {}", rank);
        auto start = high_resolution_clock::now();
        int num_feat;
        MPI_Recv(&num_feat, 1, MPI_INT, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        vector<FeaturePair> features(num_feat);
        for (int i = 0; i < num_feat; ++i)
        {
            char url[MAX_PATH_SIZE];
            MPI_Recv(url, MAX_PATH_SIZE, MPI_CHAR, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            vector<float> feat(feature_dim);
            MPI_Recv(feat.data(), feat.size(), MPI_FLOAT, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            features[i] = {string(url), feat};
        }
        feat_receive_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Received {} features from rank {}", num_feat, rank);
        return features;
    }

    // Send similarities to a rank
    void send_similarity(int rank, const vector<pair<string, float>> &similarities)
    {
        LOG_I("Sending similarities to rank {}", rank);
        auto start = high_resolution_clock::now();
        int num_sim = similarities.size();
        MPI_Send(&num_sim, 1, MPI_INT, rank, 0, MPI_COMM_WORLD);
        for (const auto &[path, sim] : similarities)
        {
            MPI_Send(path.c_str(), path.size() + 1, MPI_CHAR, rank, 0, MPI_COMM_WORLD);
            MPI_Send(&sim, 1, MPI_FLOAT, rank, 0, MPI_COMM_WORLD);
        }
        sim_send_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Sent {} similarities to rank {}", num_sim, rank);
    }

    // Receive similarities from a rank
    vector<pair<string, float>> receive_similarity(int rank)
    {
        LOG_I("Receiving similarities from rank {}", rank);
        auto start = high_resolution_clock::now();
        int num_sim;
        MPI_Recv(&num_sim, 1, MPI_INT, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        vector<pair<string, float>> similarities(num_sim);
        for (int i = 0; i < num_sim; ++i)
        {
            char url[MAX_PATH_SIZE];
            MPI_Recv(url, MAX_PATH_SIZE, MPI_CHAR, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            float sim;
            MPI_Recv(&sim, 1, MPI_FLOAT, rank, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            similarities[i] = {string(url), sim};
        }
        sim_receive_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Received {} similarities from rank {}", num_sim, rank);
        return similarities;
    }

    // Write similarities to disk
    void write_similarity(const vector<SimRec> &similarities, int rank,
                          const string &similarityDir)
    {
        LOG_I("Writing similarities to disk");
        auto start = high_resolution_clock::now();
        std::ofstream out(fmt::format("{}/similarity_{}.tsv", similarityDir, rank));
        for (const auto &[path, rank, sim] : similarities)
        {
            out << path << '\t' << rank << '\t' << sim << '\n';
        }
        out.close();
        write_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
        LOG_I("Wrote {} similarities to disk {}", similarities.size(), similarityDir);
    }


    /**
     * @brief Performs distributed similarity retrieval using MPI and OpenMP.
     *
     * This function is designed to compute the top-K most similar features
     * for a set of global features distributed across multiple processes.
     * It uses MPI for inter-process communication and OpenMP for parallel
     * processing within each process.
     *
     * @param K The number of top similar features to retrieve for each global feature.
     * @param D The dimensionality of the feature vectors.
     * @param featuresDir The directory containing the feature shards.
     * @param similarityDir The directory where the similarity results will be written.
     * @param rank The rank of the current MPI process.
     * @param size The total number of MPI processes.
     *
     * @details
     * The function performs the following steps:
     * 1. Validates and distributes feature shards among MPI processes.
     * 2. Loads local features from the assigned shards and calculates norms.
     * 3. Collects all local features into a global feature set on rank 0.
     * 4. Distributes the global features to all ranks for similarity computation.
     * 5. Computes the top-K most similar features for each global feature.
     * 6. Aggregates the results on rank 0 and writes them to disk.
     *
     * The function uses MPI for distributing tasks and collecting results,
     * and OpenMP for parallelizing the loading and processing of feature shards.
     * It ensures synchronization using MPI barriers and critical sections
     * for thread-safe operations.
     *
     * @note
     * - The function assumes that the feature files are stored in a specific format
     *   and can be loaded using the `load_feature_file` function.
     * - The computation of top-K similarities is performed using the `compute_top_k` function.
     * - The results are written to disk using the `write_similarity` function.
     *
     * @warning
     * - The function will terminate the MPI program using `MPI_Abort` if any error occurs,
     *   such as missing feature shards or invalid shard indices.
     * - Ensure that the directory paths provided are valid and accessible.
     */
    void similarity_retrieval(int K, int D, const string &featuresDir,
                              const string &similarityDir, int rank, int size)
    {
        // Validate shards
        auto shards = list_feature_shards(featuresDir);
        if (shards.empty())
        {
            LOG_E("No feature shards found in the specified directory.");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        LOG_I("Rank {}: Found {} feature shards.", rank, shards.size());

        // Distribute shards to all processes
        auto local_shards = allocate_tasks(shards.size(), rank, size);
        if (local_shards.empty())
        {
            LOG_E("Rank {}: No shards allocated", rank);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        // 1. Load local features
        vector<FeaturePair> local_features;
#pragma omp parallel for
        for (auto &shard : local_shards)
        {
            if (shard < 0 || shard >= shards.size())
            {
                LOG_E("Rank {}: Invalid shard index {}", rank, shard);
                MPI_Abort(MPI_COMM_WORLD, 1);
            }
            auto features = load_feature_file(shards[shard], D);
#pragma omp critical
            {
                local_features.insert(local_features.end(), features.begin(), features.end());
                collected_features_->Increment(features.size());
            }
            LOG_I("Rank {}: Loaded {} features from shard {}", rank, features.size(), shards[shard]);
        }

        // 2. Collect global features to distribute
        vector<FeaturePair> global_features;
        if (rank == 0)
        {
            global_features.insert(global_features.end(), local_features.begin(), local_features.end());
            for (int src = 1; src < size; ++src)
            {
                auto features = receive_features(src, D);
                global_features.insert(global_features.end(), features.begin(), features.end());
            }
            LOG_I("Rank {}: Collected {} global features", rank, global_features.size());
        }
        else
        {
            send_features(0, local_features);
            LOG_I("Rank {}: Sent {} local features to rank 0", rank, local_features.size());
        }
        MPI_Barrier(MPI_COMM_WORLD);

        // 3. Distribute global features to all ranks to compute similarity
        LOG_I("Rank {}: Distributing global features", rank);
        int total_g = (int)global_features.size();
        MPI_Bcast(&total_g, 1, MPI_INT, 0, MPI_COMM_WORLD);
        vector<SimRec> agg;
        for (int gidx = 0; gidx < total_g; ++gidx)
        {
            vector<float> g_feat(D);
            string g_path;
            if (rank == 0)
            {
                g_path = global_features[gidx].first;
                std::copy(global_features[gidx].second.begin(),
                          global_features[gidx].second.end(),
                          g_feat.begin());
            }
            auto start = high_resolution_clock::now();
            // Broadcast global feature to all ranks
            MPI_Bcast(g_feat.data(), D, MPI_FLOAT, 0, MPI_COMM_WORLD);
            broadcast_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());

            // Compute local top-K features
            start = high_resolution_clock::now();
            auto top_k = compute_top_k(local_features, g_feat, K);
            if (rank == 0)
            {
                for (int i = 1; i < size; ++i)
                {
                    auto local_top_k = receive_similarity(i);
                    top_k.insert(top_k.end(), local_top_k.begin(), local_top_k.end());
                }
                // Sort top-K features by similarity in descending order
                sort(top_k.begin(), top_k.end(), [](const auto &a, const auto &b)
                     { return a.second > b.second; });
                if (top_k.size() > K)
                {
                    top_k.resize(K);
                }
                computed_similarities_->Increment(top_k.size());
                global_retrieval_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
                float sum = 0;
                // Aggregate similarities
                for (const auto &[path, sim] : top_k)
                {
                    agg.push_back(SimRec{g_path, path, sim});
                    sum += sim * 100; // Convert to percentage
                }
                avg_similarity_->Set(sum / top_k.size());
                LOG_I("Rank {}: Computed {} similarities for global feature {}", rank, top_k.size(), g_path);
            }
            else
            {
                send_similarity(0, top_k);
                LOG_I("Rank {}: Sent {} local top-K features to rank 0", rank, top_k.size());
            }
            LOG_I("Rank {}: Computed {} similarities", rank, agg.size());
        }

        MPI_Barrier(MPI_COMM_WORLD);

        // 4. Write the aggregated similarities to disk
        if (rank == 0)
        {
            write_similarity(agg, rank, similarityDir);
            LOG_I("Rank {}: Wrote {} similarities to disk", rank, agg.size());
        }
    }
};

int main(int argc, char **argv)
{
    auto env = ClusterEnv::init();
    int rank = env.rank, size = env.size;

    // Process command-line arguments
    int K, D;
    string similarityDir;
    vector<std::filesystem::path> shards;

    LOG_I("Rank {}: Starting similarity retrieval job.", rank);
    if (argc < 5)
    {
        LOG_E("Usage: {} <K> <D> <featuresDir> <similarityDir>", argv[0]);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    K = atoi(argv[1]);
    D = atoi(argv[2]);
    string featuresDir = argv[3];
    similarityDir = argv[4];

    std::filesystem::create_directories(similarityDir);

    // Validate K and D
    if (K <= 0 || D <= 0)
    {
        LOG_E("Invalid K or D value. K and D must be positive integers.");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // Validate featuresDir and similarityDir
    if (featuresDir.empty() || similarityDir.empty())
    {
        LOG_E("Invalid directory paths. Please provide valid paths for features and similarity directories.");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // Prometheus setup
    auto registry = std::make_shared<Registry>();
    std::unique_ptr<Exposer> exposer;
    try
    {
        exposer = std::make_unique<Exposer>("0.0.0.0:1984");
        exposer->RegisterCollectable(registry);
    }
    catch (const std::runtime_error &e)
    {
        // Handle the case where the port is already in use: multiple ranks on a single node
        LOG_W("Port 1984 is already in use. Metrics will not be exposed.");
    }

    SimilarityRetrieval service(registry, rank);

    service.similarity_retrieval(K, D, featuresDir, similarityDir, rank, size);

    MPI_Finalize();

    LOG_I("Rank {}: Finished similarity retrieval job.", rank);

    // AD HOC FIX: Wait for a while to allow metrics to be exposed
    sleep(15);
    return 0;
}