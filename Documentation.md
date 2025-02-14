
Mac:

1. Install Faiss using conda
conda create -n faiss_env python=3.10
conda activate faiss_env

# Install FAISS
conda install -c pytorch faiss-cpu

$ cmake -B build \
>     -DFAISS_ENABLE_GPU=OFF \
>     -DFAISS_ENABLE_PYTHON=OFF \
>     -DBUILD_TESTING=OFF \
>     -DOpenMP_CXX_FLAGS="-Xpreprocessor -fopenmp" \
>     -DOpenMP_CXX_LIB_NAMES="omp" \
>     -DOpenMP_omp_LIBRARY=/opt/homebrew/opt/libomp/lib/libomp.dylib \
>     -DOpenMP_C_FLAGS="-Xpreprocessor -fopenmp" \
>     -DOpenMP_C_LIB_NAMES="omp" \
>     -DCMAKE_CXX_FLAGS="-I/opt/homebrew/opt/libomp/include" \
>     -DCMAKE_C_FLAGS="-I/opt/homebrew/opt/libomp/include" \
>     .

THEN We've successfully configured:

OpenMP with proper C++ flags
BLAS and LAPACK through Apple's Accelerate framework
Disabled GPU support and Python bindings as requested

ready to test out demo/tutorial code.