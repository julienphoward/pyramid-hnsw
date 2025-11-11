#include <faiss/IndexFlat.h>
#include <faiss/IndexHNSW.h>
#include <faiss/Clustering.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

using namespace std;
using namespace std::chrono;

static inline vector<float> read_fvecs(const string& path, int& n, int& d) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { throw runtime_error("Cannot open " + path); }
    int dim;
    fread(&dim, sizeof(int), 1, f);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    long rec = dim + 1;
    long nrec = sz / (rec * sizeof(int));
    n = (int)nrec;
    d = dim;
    vector<float> x((size_t)n * d);
    for (int i = 0; i < n; i++) {
        int tam;
        fread(&tam, sizeof(int), 1, f);
        if (tam != dim) throw runtime_error("Bad fvecs dim in " + path);
        vector<float> row(dim);
        fread(row.data(), sizeof(float), dim, f);
        memcpy(x.data() + (size_t)i * d, row.data(), sizeof(float) * d);
    }
    fclose(f);
    return x;
}

static inline vector<vector<int>> read_ivecs(const string& path, int& n, int& k) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { throw runtime_error("Cannot open " + path); }
    int dim;
    fread(&dim, sizeof(int), 1, f);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    long rec = dim + 1;
    long nrec = sz / (rec * sizeof(int));
    n = (int)nrec;
    k = dim;
    vector<vector<int>> gt((size_t)n, vector<int>(k));
    for (int i = 0; i < n; i++) {
        int tam;
        fread(&tam, sizeof(int), 1, f);
        if (tam != k) throw runtime_error("Bad ivecs k in " + path);
        fread(gt[i].data(), sizeof(int), k, f);
    }
    fclose(f);
    return gt;
}

static inline float recall_at_k(const vector<faiss::idx_t>& idx,
                                const vector<vector<int>>& gt,
                                int nq, int k) {
    long correct = 0;
    for (int i = 0; i < nq; i++) {
        unordered_set<int> g(gt[i].begin(), gt[i].begin() + k);
        for (int j = 0; j < k; j++) {
            if (g.find((int)idx[(size_t)i * k + j]) != g.end()) correct++;
        }
    }
    return float(correct) / (nq * k);
}

struct Args {
    string base, query, gt;
    int D = 128;
    int K = 128;       // k-means centroids
    int W = 16;        // shards
    int M = 16;        // HNSW M
    int BRANCH_K = 1;  // how many centroids to visit per query
    int efSearch = 64;
    int topk = 10;
};

static inline Args parse(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; i++) {
        string s = argv[i];
        auto need = [&](const char* flag){ if (i+1>=argc) throw runtime_error(string("Missing value for ")+flag); return string(argv[++i]); };
        if (s == "--base") a.base = need("--base");
        else if (s == "--query") a.query = need("--query");
        else if (s == "--gt") a.gt = need("--gt");
        else if (s == "--K") a.K = stoi(need("--K"));
        else if (s == "--W") a.W = stoi(need("--W"));
        else if (s == "--M") a.M = stoi(need("--M"));
        else if (s == "--branchK") a.BRANCH_K = stoi(need("--branchK"));
        else if (s == "--efSearch") a.efSearch = stoi(need("--efSearch"));
        else if (s == "--topk") a.topk = stoi(need("--topk"));
    }
    if (a.base.empty() || a.query.empty() || a.gt.empty())
        throw runtime_error("Usage: --base <fvecs> --query <fvecs> --gt <ivecs> [--K 128 --W 16 --M 16 --branchK 1 --efSearch 64 --topk 10]");
    return a;
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    Args args = parse(argc, argv);

    int nb=0, d=0, nq=0, dg=0, kgt=0;
    auto xb = read_fvecs(args.base, nb, d);
    auto xq = read_fvecs(args.query, nq, d);
    auto gt = read_ivecs(args.gt, dg, kgt);
    if (dg != nq) throw runtime_error("gt queries != nq");
    const int D = d;
    const int TOPK = args.topk;

    // 1) train k-means on a sample of base
    faiss::ClusteringParameters cp;
    cp.niter = 25; cp.verbose = false;
    faiss::Clustering km(D, args.K, cp);
    faiss::IndexFlatL2 train_index(D);
    km.train(nb, xb.data(), train_index);

    // 2) assign each base vector to its nearest centroid (via flat L2)
    faiss::IndexFlatL2 centroid_index(D);
    centroid_index.add(args.K, km.centroids.data());
    vector<faiss::idx_t> assign(nb);
    vector<float> assign_dist(nb);
    centroid_index.search(nb, xb.data(), 1, assign_dist.data(), assign.data());

    // 3) W shards: round-robin (or modulo) over cluster_id
    vector<vector<float>> shard_data(args.W);     // concatenated floats per shard
    vector<vector<int>>   shard_ids(args.W);      // original ids per shard
    for (int i = 0; i < nb; i++) {
        int cluster_id = (int)assign[i];
        int shard_id = cluster_id % args.W;
        shard_ids[shard_id].push_back(i);
        shard_data[shard_id].insert(shard_data[shard_id].end(),
                                    xb.begin() + (size_t)i*D,
                                    xb.begin() + (size_t)(i+1)*D);
    }

    // 4) Build HNSW sub-indices per shard
    vector<unique_ptr<faiss::IndexHNSWFlat>> shards(args.W);
    for (int s = 0; s < args.W; s++) {
        shards[s] = make_unique<faiss::IndexHNSWFlat>(D, args.M);
        shards[s]->hnsw.efConstruction = 200;
        shards[s]->hnsw.efSearch = args.efSearch;
        if (!shard_ids[s].empty()) {
            shards[s]->add((faiss::idx_t)shard_ids[s].size(), shard_data[s].data());
        }
    }

    // 5) Meta-index over centroids (to pick BRANCH_K shards per query)
    faiss::IndexHNSWFlat meta(D, args.M);
    meta.hnsw.efConstruction = 200;
    meta.hnsw.efSearch = args.efSearch;
    meta.add(args.K, km.centroids.data());

    // 6) Query
    vector<faiss::idx_t> all_idx((size_t)nq * TOPK, -1);
    vector<float> all_dis((size_t)nq * TOPK, 1e30f);
    vector<double> q_times; q_times.reserve(nq);

    auto eval_start = high_resolution_clock::now();

    for (int qi = 0; qi < nq; qi++) {
        auto q_start = high_resolution_clock::now();

        // pick top-BRANCH_K centroids
        vector<faiss::idx_t> cids(args.BRANCH_K);
        vector<float> cd(args.BRANCH_K);
        meta.search(1, xq.data() + (size_t)qi*D, args.BRANCH_K, cd.data(), cids.data());

        // search selected shards and keep a global heap of size TOPK
        vector<pair<float,int>> heap; heap.reserve(args.BRANCH_K * TOPK * 2);
        for (int b = 0; b < args.BRANCH_K; b++) {
            int shard_id = ((int)cids[b]) % args.W;
            if (shard_ids[shard_id].empty()) continue;

            vector<faiss::idx_t> li(TOPK);
            vector<float> ld(TOPK);
            shards[shard_id]->search(1, xq.data() + (size_t)qi*D, TOPK, ld.data(), li.data());
            for (int j = 0; j < TOPK; j++) {
                int orig = shard_ids[shard_id][(size_t)li[j]];
                heap.emplace_back(ld[j], orig);
            }
        }
        // keep best TOPK
        partial_sort(heap.begin(), heap.begin()+min((int)heap.size(), TOPK), heap.end(),
                     [](const auto& a, const auto& b){ return a.first < b.first; });
        int use = min((int)heap.size(), TOPK);
        for (int j = 0; j < use; j++) {
            all_idx[(size_t)qi*TOPK + j] = heap[j].second;
            all_dis[(size_t)qi*TOPK + j] = heap[j].first;
        }

        auto q_end = high_resolution_clock::now();
        q_times.push_back(duration_cast<microseconds>(q_end - q_start).count());
    }

    auto eval_end = high_resolution_clock::now();

    // metrics
    float rec = recall_at_k(all_idx, gt, nq, TOPK);
    double avg_us = accumulate(q_times.begin(), q_times.end(), 0.0) / nq;
    vector<double> qt_sorted = q_times; sort(qt_sorted.begin(), qt_sorted.end());
    double p95_us = qt_sorted[(size_t)(0.95 * (qt_sorted.size()-1))];
    double total_s = duration_cast<duration<double>>(eval_end - eval_start).count();
    double qps = nq / total_s;

    // write/append CSV
    bool newfile = !ifstream("results.csv").good();
    ofstream csv("results.csv", ios::app);
    if (newfile) csv << "BRANCH_K,efSearch,Recall@10,AvgLatency(µs),P95Latency(µs),Throughput(QPS)\n";
    csv << args.BRANCH_K << "," << args.efSearch << ","
        << fixed << setprecision(1) << (rec * 100.0) << ","
        << setprecision(2) << avg_us << ","
        << setprecision(0) << p95_us << ","
        << (long long)qps << "\n";

    cerr << "Recall@10=" << rec*100 << "%  Avg=" << avg_us << "us  P95=" << p95_us
         << "us  QPS=" << (long long)qps << "\n";
    return 0;
}

