#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <mpi.h>
#include <omp.h>
#include <sched.h>
#include <stdio.h>
#include <syscall.h>
#include <unistd.h>

#define DATA_POINTS 2000000

int main(int argc, char **argv) {
  double exec_time = omp_get_wtime();
  int wl_size = 300;
  int iterations = 30;
  int MAX_IMBALANCE = 8;

  if (argc == 4) {
    wl_size = atoi(argv[1]);
    iterations = atoi(argv[2]);
    MAX_IMBALANCE = atoi(argv[3]);
  } else if (argc > 4) {
    printf("Too many arguments\n");
    exit(1);
  }

  // Initialize the MPI environment
  int provided;
  int required = MPI_THREAD_FUNNELED;
  MPI_Init_thread(&argc, &argv, required, &provided);
  if (provided < required) {
    exit(1);
  }
  int world_size;
  int world_rank;
  MPI_Comm_size(MPI_COMM_WORLD, &world_size);
  MPI_Comm_rank(MPI_COMM_WORLD, &world_rank);
  unsigned int seed = static_cast<unsigned int>(world_rank);

  size_t load = (rand_r(&seed) % MAX_IMBALANCE) + 1;
  int *result =
      static_cast<int *>(calloc(DATA_POINTS * MAX_IMBALANCE, sizeof(int)));
  double t;

  for (int k = 0; k < iterations; ++k) {

    t = omp_get_wtime();

#pragma omp parallel for
    for (int i = 0; i < load * DATA_POINTS; ++i) {
      for (int j = 0; j < wl_size; ++j) {
        double res = std::sin(j) * std::cos(j);
        res = std::sqrt(std::abs(res));
        res = res * std::sin(2 * std::acos(0.0));
        result[i] += static_cast<int>(res);
      }
    }

    t = omp_get_wtime() - t;

    // printf("[ITERATION %d] Rank %d, load: %zu, parallel region (s): %lf\n",
    // k, world_rank, load, t);

    t = omp_get_wtime();

    MPI_Barrier(MPI_COMM_WORLD);

    t = omp_get_wtime() - t;

    // printf("[ITERATION %d] Rank %d Barrier took %lf s\n", k, world_rank, t);

    t = omp_get_wtime();

#pragma omp parallel for
    for (int j = 0; j < wl_size * DATA_POINTS; ++j) {
      double res = std::sin(j) * std::cos(j);
      res = std::sqrt(std::abs(res));
      res = res * std::sin(2 * std::acos(0.0));
    }

    t = omp_get_wtime() - t;

    // printf("[ITERATION %d] Rank %d 2. parallel region took %lf s\n", k,
    // world_rank, t);

    MPI_Barrier(MPI_COMM_WORLD);

    t = omp_get_wtime();

    for (int j = 0; j < wl_size * DATA_POINTS; ++j) {
      double res = std::sin(j) * std::cos(j);
      res = std::sqrt(std::abs(res));
      res = res * std::sin(2 * std::acos(0.0));
    }

    t = omp_get_wtime() - t;

    MPI_Barrier(MPI_COMM_WORLD);

    // printf("[ITERATION %d] Rank %d 3. region took %lf s\n", k, world_rank,
    // t);
  }
  exec_time = omp_get_wtime() - exec_time;
  free(result);
  // Finalize the MPI environment.
  MPI_Finalize();
  if (world_rank == 0) {
    printf("Total execution time: %.4f\n", exec_time);
  }
}
