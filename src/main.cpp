// #include <faiss/IndexFlat.h>
// #include <iostream>
// #include <vector>
// #include <cstdlib>

// int main() {
//     int d = 128;   // Dimension of vectors
//     int nb = 1000; // Database size
//     int nq = 5;    // Number of queries

//  
//     faiss::IndexFlatL2 index(d);

//     
//     std::vector<float> xb(d * nb);
//     for (int i = 0; i < d * nb; i++) xb[i] = static_cast<float>(rand()) / RAND_MAX;

//     
//     index.add(nb, xb.data());
//     std::cout << "Added " << nb << " vectors to the index." << std::endl;

//    
//     std::vector<float> xq(d * nq);
//     for (int i = 0; i < d * nq; i++) xq[i] = static_cast<float>(rand()) / RAND_MAX;

//    
//     int k = 4; 
//     std::vector<faiss::idx_t> indices(nq * k);
//     std::vector<float> distances(nq * k);

//     index.search(nq, xq.data(), k, distances.data(), indices.data());

//     
//     std::cout << "\nResults for the first quaery:" << std::endl;
//     for (int i = 0; i < k; i++) {
//         std::cout << "Nearest neighbor " << i+1 << ": Index " << indices[i] 
//                   << ", Distance " << distances[i] << std::endl;
//     }

//     return 0;
// }

#include <faiss/IndexFlat.h>
#include <faiss/Index.h>  
#include <faiss/IndexHNSW.h>
#include <iostream>
#include <fstream>  
#include <vector>


std::vector<float> read_fvecs(const std::string& filename, int& num_vectors, int& dim) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        std::cerr << "Error opening file: " << filename << std::endl;
        exit(1);
    }

    file.read(reinterpret_cast<char*>(&dim), sizeof(int));

    file.seekg(0, std::ios::end);
    size_t file_size = file.tellg();
    num_vectors = file_size / ((1 + dim) * sizeof(float));

    std::vector<float> data(num_vectors * dim);
    file.seekg(0, std::ios::beg);
    for (int i = 0; i < num_vectors; i++) {
        int d;
        file.read(reinterpret_cast<char*>(&d), sizeof(int));  
        file.read(reinterpret_cast<char*>(&data[i * dim]), dim * sizeof(float));
    }

    file.close();
    return data;
}

int main() {
    int num_base, num_queries, dim;

    std::vector<float> base_vectors = read_fvecs("data/siftsmall_base.fvecs", num_base, dim);
    std::cout << "Loaded " << num_base << " base vectors with dimension " << dim << std::endl;

    std::vector<float> query_vectors = read_fvecs("data/siftsmall_query.fvecs", num_queries, dim);
    std::cout << "Loaded " << num_queries << " query vectors" << std::endl;

    faiss::IndexFlatL2 index(dim);
    index.add(num_base, base_vectors.data());
    std::cout << "Indexed " << index.ntotal << " vectors\n";

    int k = 5; 
    std::vector<faiss::idx_t> indices(num_queries * k);
    std::vector<float> distances(num_queries * k);

    index.search(num_queries, query_vectors.data(), k, distances.data(), indices.data());

    std::cout << "\nQuery Results:\n";
    for (int i = 0; i < num_queries; i++) {
        std::cout << "Query " << i << ": ";
        for (int j = 0; j < k; j++) {
            std::cout << "(" << indices[i * k + j] << ", " << distances[i * k + j] << ") ";
        }
        std::cout << std::endl;
    }

    return 0;
}
