#include <mpi.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <queue>
#include <unordered_map>
#include <algorithm>
#include <filesystem>
#include <numeric>
#include <cstdlib>
#include <fmt/core.h>
#include "cluster_env.h"
#include "io_utils.h"
#include "logging.h"

#pragma pack(push,1)
struct SimRec { int q_idx, n_idx; float sim; };
#pragma pack(pop)

int owner_of(int idx, int N, int size) {
    int base = N / size, rem = N % size;
    if (idx < (base+1)*rem) return idx/(base+1);
    return (idx - (base+1)*rem)/base + rem;
}

int main(int argc, char* argv[]) {
    auto env = ClusterEnv::init();
    int rank = env.rank, size = env.size;
    LOG_I("Rank {}: [1] MPI initialized. World size: {}.", rank, size);

    if (argc < 3) {
        if (rank==0) LOG_E("Usage: %s <features_dir> <similarity_dir> <K>", argv[0]);
        MPI_Finalize(); return 1;
    }
    std::string featuresDir = argv[1], similarityDir = argv[2];
    int K = (argc>=4?std::stoi(argv[3]):10);
    LOG_I("Rank {}: [2] featuresDir='{}', similarityDir='{}', K={}.",
          rank, featuresDir.c_str(), similarityDir.c_str(), K);
    std::filesystem::create_directories(similarityDir);

    // Stage 3: load shards list & local subset
    auto shards = list_feature_shards(featuresDir);
    if (shards.empty()) { LOG_E("Task %d: [3] No feature shards found.", rank); MPI_Finalize(); return 1; }
    auto shard_ids = allocate_tasks((int)shards.size(), rank, size);
    std::vector<std::string> urls;
    std::vector<std::vector<float>> feats;
    for (int sid: shard_ids) {
        LOG_I("Rank {}: [3] Loading shard '{}'.", rank, shards[sid].c_str());
        load_feature_file(shards[sid], urls, feats);
    }
    int N = (int)urls.size();
    if (!N) { LOG_E("Rank {}: [3] No features loaded.", rank); MPI_Finalize(); return 1; }
    LOG_I("Rank {}: [3] Loaded {} feature vectors.", rank, N);

    // Stage 4: normalize
    LOG_I("Rank {}: [4] Normalizing.", rank);
    for (auto &v:feats) {
        float n = std::inner_product(v.begin(),v.end(),v.begin(),0.0f); n=std::sqrt(n);
        if (n>0) for(auto &x:v) x/=n;
    }
    LOG_I("Rank {}: [4] Normalization complete.", rank);

    // Stage 5: tasks q_idx partition
    auto tasks = allocate_tasks(N, rank, size);
    LOG_I("Rank {}: [5] {} queries assigned.", rank, tasks.size());

    // 6: MPI_SimRec type
    MPI_Datatype MPI_SimRec;
    {
        int blens[3] = {1,1,1};
        MPI_Aint disp[3] = {offsetof(SimRec,q_idx), offsetof(SimRec,n_idx), offsetof(SimRec,sim)};
        MPI_Datatype types[3] = {MPI_INT, MPI_INT, MPI_FLOAT};
        MPI_Type_create_struct(3, blens, disp, types, &MPI_SimRec);
        MPI_Type_commit(&MPI_SimRec);
    }
    LOG_I("Rank {}: [6] MPI_SimRec datatype created.", rank);

    // 7: Compute local top-K
    LOG_I("Rank {}: [7] Computing local top-{}.", rank, K);
    std::vector<SimRec> local;
    local.reserve(tasks.size() * K);
    for (int idx : tasks) {
        auto cmp = [](auto const &a, auto const &b) { return a.sim > b.sim; };
        std::priority_queue<SimRec, std::vector<SimRec>, decltype(cmp)> pq(cmp);
        for (int j = 0; j < N; ++j) {
            if (j == idx) continue;
            float s = std::inner_product(feats[idx].begin(), feats[idx].end(), feats[j].begin(), 0.0f);
            if ((int)pq.size() < K) pq.push({idx, j, s});
            else if (s > pq.top().sim) { pq.pop(); pq.push({idx, j, s}); }
        }
        std::vector<SimRec> tmp;
        while (!pq.empty()) { tmp.push_back(pq.top()); pq.pop(); }
        std::sort(tmp.begin(), tmp.end(), [](auto const &a, auto const &b) { return a.sim > b.sim; });
        for (auto &r : tmp) local.push_back(r);
    }
    LOG_I("Rank {}: [7] Local computed ({}).", rank, local.size());

    // 8: Exchange
    LOG_I("Rank {}: [8] Exchanging results.", rank);
    std::vector<std::vector<SimRec>> sendbuf(size);
    for (auto &r : local) sendbuf[owner_of(r.q_idx,N,size)].push_back(r);
    std::vector<int> sendcounts(size), sdispls(size);
    int scum = 0;
    for (int i = 0; i < size; ++i) { sendcounts[i] = sendbuf[i].size(); sdispls[i] = scum; scum += sendbuf[i].size(); }
    std::vector<SimRec> sendflat; sendflat.reserve(scum);
    for (auto &v : sendbuf) sendflat.insert(sendflat.end(), v.begin(), v.end());
    std::vector<int> recvcounts(size), rdispls(size);
    MPI_Alltoall(sendcounts.data(),1,MPI_INT, recvcounts.data(),1,MPI_INT, MPI_COMM_WORLD);
    int rsum=0; for (int i=0;i<size;++i){rdispls[i]=rsum; rsum+=recvcounts[i];}
    std::vector<SimRec> recvflat(rsum);
    MPI_Alltoallv(sendflat.data(),sendcounts.data(),sdispls.data(),MPI_SimRec,
                  recvflat.data(),recvcounts.data(),rdispls.data(),MPI_SimRec,
                  MPI_COMM_WORLD);
    LOG_I("Rank {}: [8] Received {}.", rank, rsum);

    // 9: Merge & write
    LOG_I("Rank {}: [9] Merging & writing.", rank);
    std::unordered_map<int,std::vector<SimRec>> agg;
    agg.reserve(rsum);
    for (auto &r : recvflat) agg[r.q_idx].push_back(r);
    std::ofstream out(fmt::format("{}/similarity_{}.tsv", similarityDir, rank));
    for (int idx : tasks) {
        auto &v = agg[idx];
        std::sort(v.begin(), v.end(), [](auto const &a, auto const &b){return a.sim>b.sim;});
        int rr=1;
        for (int i=0;i<(int)v.size()&&i<K;++i)
            out<<urls[idx]<<'\t'<<urls[v[i].n_idx]<<'\t'<<rr++<<'\t'<<v[i].sim<<'\n';
    }
    LOG_I("Rank {}: [9] Wrote output.", rank);

    MPI_Type_free(&MPI_SimRec);
    LOG_I("Rank {}: Completed.", rank);
    MPI_Finalize();
    return 0;
}