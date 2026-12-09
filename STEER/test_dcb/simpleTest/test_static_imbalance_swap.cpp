#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <mpi.h>
#include <omp.h>
#include <sched.h>
#include <stdio.h>
#include <sched.h>
#include <unistd.h>
#include <syscall.h>
#include <cmath>
#include <cstdlib>
#include <ctime>

#define DATA_POINTS 2000000



int main(int argc, char** argv) {
    double exec_time=omp_get_wtime();
    int wl_size = 300;
    int iterations = 30;
    int MAX_IMBALANCE = 8;
    
    if (argc == 4){
        wl_size = atoi(argv[1]);
    	iterations = atoi(argv[2]);
    	MAX_IMBALANCE = atoi(argv[3]);
    }else if (argc > 4){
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
    unsigned int seed = static_cast<unsigned int> (world_rank+1);
    srand(seed);
    size_t load = (rand() % MAX_IMBALANCE)+1;
    int* result = static_cast<int*>(calloc(DATA_POINTS * MAX_IMBALANCE, sizeof(int)));
    double* timing_local = static_cast<double*>(malloc(iterations*sizeof(double)));
    double* timing_sum = static_cast<double*>(malloc(iterations*sizeof(double)));
    double* timing_max = static_cast<double*>(malloc(iterations*sizeof(double)));
    double t;
    printf("Load for Rank %d: %zu\n", world_rank, load);
    for(int k = 0; k < iterations; ++k) {
        if(k==iterations/2){
            load = (rand() % MAX_IMBALANCE)+1;
            printf("Load of Rank %d changed to: %zu\n", world_rank, load);
        }
        t = omp_get_wtime();

        #pragma omp parallel for
        for (int i = 0; i < load * DATA_POINTS; ++i) {        
            for (int j = 0; j < wl_size; ++j) {
                double res = std::sin(j)*std::cos(j);
                res = std::sqrt(std::abs(res));
                res = res*std::sin(2*std::acos(0.0));
                result[i] += static_cast<int> (res);
            }
        }

        timing_local[k]=omp_get_wtime() - t;
        /*t = omp_get_wtime() - t;

        printf("[ITERATION %d] Rank %d parallel region (s): %lf\n", k, world_rank, t);

        t = omp_get_wtime();*/
        
        MPI_Barrier(MPI_COMM_WORLD);
        
        //t = omp_get_wtime() - t;
        //printf("[ITERATION %d] Rank %d Barrier took %lf s\n", k, world_rank, t);
        //printf("[ITERATION %d] Rank %d iteration took %lf s\n", k, world_rank, t);

    }
    PMPI_Reduce(timing_local,timing_sum,iterations,MPI_DOUBLE,MPI_SUM,0,MPI_COMM_WORLD);
    if(world_rank==0){
        printf("Avg runtime\n");
        for (size_t i = 0; i < iterations; i++)
        {
            timing_sum[i]=timing_sum[i]/world_size;
            timing_sum[i]=(std::round(timing_sum[i]*1000.0)) / 1000.0;
            printf("Avg %zu: %.3f\n",i,timing_sum[i]);
        }
    }

    PMPI_Reduce(timing_local,timing_max,iterations,MPI_DOUBLE,MPI_MAX,0,MPI_COMM_WORLD);
    if(world_rank==0){
        printf("Max runtime\n");
        for (size_t i = 0; i < iterations; i++)
        {
            timing_max[i]=(std::round(timing_max[i]*1000.0)) / 1000.0;
            printf("Max %zu: %.3f\n",i,timing_max[i]);
        }
    }
    exec_time=omp_get_wtime()-exec_time;
    free(timing_sum);
    free(timing_max);
    free(timing_local);
    free(result);
    // Finalize the MPI environment.
    MPI_Finalize();
    if(world_rank==0){
        printf("Total execution time: %.4f\n",exec_time);
    }
}
