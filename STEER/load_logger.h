#ifndef _LOAD_LOGGER_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int init_log_file(int me_proc_inter);
int init_rel_log_file(int me_proc_inter);
int end_logging();
int log_loads(int *list_loads, int length, int me_proc_inter);
int log_rel_loads(int *list_loads, int length, int me_proc_inter, int sum);

#endif