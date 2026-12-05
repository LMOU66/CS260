#!/bin/bash --login
# Full experiment run for the Prim vs. Kruskal report (Section 7) on one ROCS CPU-only node.
# All experiments run sequentially in ONE job, constrained to one CPU model, so every timing
# comes from the same hardware (report 7.5). The benchmark is single-threaded; the extra
# reserved cores only keep other jobs off this job's cores (less timing noise).
# Each job writes results/runs/<jobid>/; submit several (both nodes, different times) and
# analyze.py pools them. Two serial chains, one per node:
#   for n in 42 44; do for i in 1 2; do
#     sbatch -J mst-$n --nodelist=mcnode$n --dependency=singleton cluster/rocs_mst.sbatch; done; done
#SBATCH --job-name=mst-bench
#SBATCH --output=results/runs/%x-%j.out
#SBATCH --partition=mc
#SBATCH --constraint=cpu_amd_epyc_9754
#SBATCH --time=03:00:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --mem=16G

set -euo pipefail
cd "${SLURM_SUBMIT_DIR}"
PY=/home/bennasm/miniforge3/bin/python3

echo "== node: $(hostname)  job: ${SLURM_JOB_ID}  start: $(date -Is)"
lscpu | grep -E 'Model name|^CPU\(s\)|Thread|MHz|L3' || true
g++ --version | head -1
${PY} --version

# Build on the compute node: same compiler and flags as CMakeLists.txt (-O2) for both algorithms.
BUILD=build/${SLURM_JOB_ID}   # per-job build dir: jobs may overlap on the shared home
rm -rf "${BUILD}" && mkdir -p "${BUILD}"
CXXFLAGS="-std=c++17 -O2 -Wall -Wextra"
g++ ${CXXFLAGS} -DMST_FLAGS='"-O2"' src/bench.cpp -o ${BUILD}/bench_time
g++ ${CXXFLAGS} -DMST_FLAGS='"-O2"' -DMST_COUNT src/bench.cpp -o ${BUILD}/bench_count
g++ ${CXXFLAGS} src/tests.cpp -o ${BUILD}/tests

# Correctness gate (report Section 8): no measurements unless every check passes.
./${BUILD}/tests

# Pin to a single allocated core for stable single-thread timings.
CORE=$(taskset -cp $$ | awk -F': ' '{print $2}' | cut -d, -f1 | cut -d- -f1)
echo "== pinning benchmark to core ${CORE}"

OUT=results/runs/${SLURM_JOB_ID}
taskset -c "${CORE}" ${PY} scripts/run_experiments.py --build "${BUILD}" --out "${OUT}"
lscpu > "${OUT}/lscpu.txt"
echo "== done: $(date -Is)"
