#include <atomic>
#include <cstdlib>
#include <cstring>
#include <inttypes.h>
#include <sys/resource.h>
#include <unistd.h>

#include "containers.h"
#include "debug.h"
#include "parse_flags.h"

#include <stdio.h>
#include <stdlib.h>

#include <omp.h>

#define N_PROCESSES 4
#define HISTORY_DEPTH 4

struct load_history_t {
  float **loads;
  int newest;
  int oldest;
};

struct load_history_t load_history = {.newest = 0, .oldest = 0};

int init() {
  if ((load_history.loads =
           (float **)malloc(HISTORY_DEPTH * sizeof(float *))) == NULL) {
    fprintf(stderr, "DCB : Memory allocation failed\n");
  }
  for (size_t i = 0; i < HISTORY_DEPTH; i++) {
    if ((load_history.loads[i] =
             (float *)malloc(N_PROCESSES * sizeof(float))) == NULL) {
      fprintf(stderr, "DCB : Memory allocation failed\n");
    }
  }
  float rel_load = 1.0 / (float)N_PROCESSES;
  for (size_t i = 0; i < N_PROCESSES; i++) {
    load_history.loads[load_history.newest][i] = rel_load;
  }
  return 0;
}

int add_loads(float *loads) {
  load_history.newest = (load_history.newest + 1) % HISTORY_DEPTH;
  for (size_t i = 0; i < N_PROCESSES; i++) {
    load_history.loads[load_history.newest][i] = loads[i];
  }
  if (load_history.newest == load_history.oldest) {
    load_history.oldest = (load_history.oldest + 1) % HISTORY_DEPTH;
  }
  return 0;
}

int main(int argc, char const *argv[]) {
  init();
  printf("Size of int:%zu, Size of long:%zu", sizeof(int), sizeof(long));
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load0:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  float load1[N_PROCESSES] = {0, 1, 2, 3};
  float load2[N_PROCESSES] = {4, 5, 6, 7};
  float load3[N_PROCESSES] = {8, 9, 10, 11};
  float load4[N_PROCESSES] = {12, 13, 14, 15};
  float load5[N_PROCESSES] = {16, 17, 18, 19};
  printf("Load1 outside%f", load1);
  add_loads(load1);
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load1:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  add_loads(load2);
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load2:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  add_loads(load3);
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load3:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  add_loads(load4);
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load4:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  add_loads(load5);
  for (size_t i = 0; i < N_PROCESSES; i++) {
    printf("Load5:%f", load_history.loads[load_history.newest][i]);
  }
  printf("\n");
  return 0;

  for (size_t i = 0; i < HISTORY_DEPTH; i++) {
    free(load_history.loads[i]);
  }
  free(load_history.loads);
  return 0;
}