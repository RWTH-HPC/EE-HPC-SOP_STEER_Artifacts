#include "load_logger.h"

FILE *log_file;
int counter = 1;

int init_log_file(int me_proc_inter) {
  char path[256] = "/home/user/logs/";
  char *val = getenv("PROGRAM_NAME");
  sprintf(path + strlen(path), "load_log_%s_%d.csv", val, me_proc_inter);
  log_file = fopen(path, "a");
  fprintf(log_file, "unique_id,ds,y");
  return 0;
}

int init_rel_log_file(int me_proc_inter) {
  char path[256] = "/home/user/logs/";
  char *val = getenv("PROGRAM_NAME");
  sprintf(path + strlen(path), "load_rel_log_%s_%d.csv", val, me_proc_inter);
  log_file = fopen(path, "a");
  fprintf(log_file, "unique_id,ds,y");
  return 0;
}

int end_logging() {
  fclose(log_file);
  return 0;
}

int log_loads(int *list_loads, int length, int me_proc_inter) {
  for (size_t i = 0; i < length; i++) {
    fprintf(log_file, "\n%zu,%d,%d", i, counter, list_loads[i]);
  }
  counter++;
  return 0;
}

int log_rel_loads(int *list_loads, int length, int me_proc_inter, int sum) {
  for (size_t i = 0; i < length; i++) {
    fprintf(log_file, "\n%zu,%d,%.10f", i, counter,
            (((double)list_loads[i]) / ((double)sum)));
    // printf("\n%zu,%d,%.10f",i,counter,(((double)list_loads[i])/((double)sum)));
  }
  counter++;
  return 0;
}