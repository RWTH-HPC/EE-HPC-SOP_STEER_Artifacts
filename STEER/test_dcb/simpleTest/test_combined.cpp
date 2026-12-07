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
#define iterations 15
#define SLIDING_OFFSET 0

int main(int argc, char **argv) {
  double exec_time = omp_get_wtime();
  int wl_size = 300;
  int MAX_IMBALANCE = 8;
  int imbalanceVar = 0;
  //=0: balanced
  //=1: static_imbalance
  //=2: dynamic_random_imbalance
  //=3: dynamic_sliding_imbalance

  int multiCollect = 0; // 0=Deactivate, 1=Activate
  int weakParEffic = 0; // 0=Deactivate, 1=Activate

  if (argc == 6) {
    wl_size = atoi(argv[1]);
    MAX_IMBALANCE = atoi(argv[2]);
    imbalanceVar = atoi(argv[3]);
    multiCollect = atoi(argv[4]);
    weakParEffic = atoi(argv[5]);
  } else if (argc > 6) {
    printf("Too many arguments\n");
    exit(1);
  } else if (argc < 6) {
    printf("Not enough arguments\n");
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

  size_t load = 1;
  if (imbalanceVar == 0) {
    load = MAX_IMBALANCE;
  } else if (imbalanceVar == 1 || imbalanceVar == 2) {
    load = (rand_r(&seed) % MAX_IMBALANCE) + 1;
  }

  int *result =
      static_cast<int *>(calloc(DATA_POINTS * MAX_IMBALANCE, sizeof(int)));
  double t;

  if (multiCollect) {
    // multi collective per iteration
    for (int k = 0; k < iterations; ++k) {

      if (imbalanceVar == 2) {
        // random changing load per iteration
        load = (rand_r(&seed) % MAX_IMBALANCE) + 1;
      }
      if (imbalanceVar == 3) {
        // sliding load per iteration
        if (world_rank == ((k + SLIDING_OFFSET) % world_size)) {
          load = MAX_IMBALANCE;
        } else {
          load = 1;
        }
      }

      t = omp_get_wtime();

      if (weakParEffic) {
// weak parallel efficiency
#pragma omp parallel for
        for (int i = 0; i < load * DATA_POINTS; ++i) {
#pragma omp critical
          {
            for (int j = 0; j < wl_size; ++j) {
              double res = std::sin(j) * std::cos(j);
              res = std::sqrt(std::abs(res));
              res = res * std::sin(2 * std::acos(0.0));
              result[i] += static_cast<int>(res);
            }
          }
        }
      } else {
// good parallel efficiency
#pragma omp parallel for
        for (int i = 0; i < load * DATA_POINTS; ++i) {
          for (int j = 0; j < wl_size; ++j) {
            double res = std::sin(j) * std::cos(j);
            res = std::sqrt(std::abs(res));
            res = res * std::sin(2 * std::acos(0.0));
            result[i] += static_cast<int>(res);
          }
        }
      }

      t = omp_get_wtime() - t;

      // printf("[ITERATION %d] Rank %d, load: %zu, parallel region (s): %lf\n",
      // k, world_rank, load, t);

      t = omp_get_wtime();

      MPI_Barrier(MPI_COMM_WORLD);

      t = omp_get_wtime() - t;

      // printf("[ITERATION %d] Rank %d Barrier took %lf s\n", k, world_rank,
      // t);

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
  } else {
    // no multi collective per iteration
    for (int k = 0; k < iterations; ++k) {

      if (imbalanceVar == 2) {
        // random changing load per iteration
        load = (rand_r(&seed) % MAX_IMBALANCE) + 1;
      }
      if (imbalanceVar == 3) {
        // sliding load per iteration
        if (world_rank == ((k + SLIDING_OFFSET) % world_size)) {
          load = MAX_IMBALANCE;
        } else {
          load = 1;
        }
      }

      t = omp_get_wtime();

      if (weakParEffic) {
// weak parallel efficiency
#pragma omp parallel for
        for (int i = 0; i < load * DATA_POINTS; ++i) {
#pragma omp critical
          {
            for (int j = 0; j < wl_size; ++j) {
              double res = std::sin(j) * std::cos(j);
              res = std::sqrt(std::abs(res));
              res = res * std::sin(2 * std::acos(0.0));
              result[i] += static_cast<int>(res);
            }
          }
        }
      } else {
// good parallel efficiency
#pragma omp parallel for
        for (int i = 0; i < load * DATA_POINTS; ++i) {
          for (int j = 0; j < wl_size; ++j) {
            double res = std::sin(j) * std::cos(j);
            res = std::sqrt(std::abs(res));
            res = res * std::sin(2 * std::acos(0.0));
            result[i] += static_cast<int>(res);
          }
        }
      }

      t = omp_get_wtime() - t;

      // printf("[ITERATION %d] Rank %d, load: %zu, parallel region (s): %lf\n",
      // k, world_rank, load, t);

      t = omp_get_wtime();

      MPI_Barrier(MPI_COMM_WORLD);

      t = omp_get_wtime() - t;
      // printf("[ITERATION %d] Rank %d Barrier took %lf s\n", k, world_rank,
      // t);
    }
  }
  exec_time = omp_get_wtime() - exec_time;
  free(result);
  // Finalize the MPI environment.
  MPI_Finalize();
  if (world_rank == 0) {
    printf("Total execution time: %.4f\n", exec_time);
  }
}
