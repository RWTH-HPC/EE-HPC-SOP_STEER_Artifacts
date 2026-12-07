#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <mpi.h>
#include <omp.h>
#include <sched.h>
#include <stdio.h>
#include <syscall.h>
#include <unistd.h>

#define N 1000000
// #define N 10

#define N_ITERATIONS 30

int main(int argc, char **argv) {

  int K = 0;
  if (argc != 2) {
    printf("Missing workload size\n");
    exit(1);
  }
  K = atoi(argv[1]);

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

  size_t load = static_cast<size_t>(world_rank + 1);
  int *result = static_cast<int *>(
      calloc(N * static_cast<size_t>(world_size), sizeof(int)));
  double t;

  printf("Load for Rank %d: %zu\n", world_rank, load);

  for (int k = 0; k < N_ITERATIONS; ++k) {
    if (k == N_ITERATIONS / 2) {
      load = world_size - load + 1;
      printf("Load after %d iterations for Rank %d: %zu\n", k, world_rank,
             load);
    }

    t = omp_get_wtime();

#pragma omp parallel for
    for (int i = 0; i < load * N; ++i) {
      for (int j = 0; j < K; ++j) {
        result[i] += i % 1000;
      }
    }

    t = omp_get_wtime() - t;

    printf("[ITERATION %d] Rank %d parallel region (s): %lf\n", k, world_rank,
           t);

    t = omp_get_wtime();

    MPI_Barrier(MPI_COMM_WORLD);

    t = omp_get_wtime() - t;
    printf("[ITERATION %d] Rank %d Barrier took %lf s\n", k, world_rank, t);

#ifdef MAN_BALANCE
    t = omp_get_wtime();
    // balance now
    if (k == 0 || k == N_ITERATIONS / 2)
      MPI_Pcontrol(3, "balance");
    t = omp_get_wtime() - t;
    printf("[ITERATION %d] Rank %d Balance took %lf s\n", k, world_rank, t);
#endif
  }

  printf("Final result of rank %d: %d\n", world_rank, result[1]);

  free(result);
  // Finalize the MPI environment.
  MPI_Finalize();
}