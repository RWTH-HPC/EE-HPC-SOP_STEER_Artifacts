/*
 * critPathAnalysis.cpp -- Critical path analysis runtime library, build for
 * hybrid OpenMp and MPI applications
 */

#include "criticalPath.h"
#include <algorithm>
#include <execinfo.h>
#include <mpi.h>
#include <stdarg.h>

#include "external/dcb/libdcb.h"
#include "mpi-critical.h"
#include <numa.h>

#include "load_logger.h"
#define LOGGING 0
#define RELATIVE_LOGGING 0
#define MAX_NUM_CALLS 10000

int myProcId_intra = -1;
int myProcId_inter = -1;
MPI_Comm intra_node = MPI_COMM_NULL;
MPI_Comm inter_node = MPI_COMM_NULL;
struct load_history_t load_history = {.newest = 0, .oldest = 0, .old_sum = 0};
BalancingType cur_state = BALANCED;
Vector<double> timeOffsets;
DCBClock dcb_clock;

int add_loads(int *loads, int n_processes);

void MpiHappensAfter(ipcData &uc, int remote) { return; }
void MpiHappensAfter(ipcData *uc, int remote) { return; }
/*void MpiHappensAfter(ipcData &uc, int remote) { MpiHappensAfter(&uc, remote);
} void MpiHappensAfter(ipcData *uc, int remote) { if (!analysis_flags->running)
    return;
  DCHECK_EQ(thread_local_clock->getState(), STATE_MPI);
  update_maximum(thread_local_clock->clocks[CLOCK_USEFUL].critical,
                 uc->uc_double[0]);
  update_maximum(thread_local_clock->clocks[CLOCK_OMPI].critical,
                 uc->uc_double[1]);
  update_maximum(thread_local_clock->clocks[CLOCK_OOMP].critical,
                 uc->uc_double[2]);
}*/

double *loadThreadTimers(ipcData &uc, int remote) {
  return loadThreadTimers(&uc, remote);
}

double *loadThreadTimers(ipcData *uc, int remote) {
  uc->uc_double[0] = thread_local_clock->clocks[CLOCK_USEFUL].critical.load();
  uc->uc_double[1] = thread_local_clock->clocks[CLOCK_OMPI].critical.load();
  uc->uc_double[2] = thread_local_clock->clocks[CLOCK_OOMP].critical.load();
  return uc->uc_double;
}

// completion callback function for wild-card recv
void completePBWC(RequestData *uc, MPI_Status *status) {
  if (uc->isCancelled())
    return;
  DCHECK(status->MPI_SOURCE >= 0);
  DCHECK(status->MPI_TAG == uc->tag || MPI_ANY_TAG == uc->tag);
  DCHECK(status->MPI_SOURCE == uc->remote || MPI_ANY_SOURCE == uc->remote);
  DCHECK(uc->comm->getDupComm() != MPI_COMM_NULL);
  if (uc->remote == MPI_ANY_SOURCE)
    uc->remote = status->MPI_SOURCE;
  PMPI_Recv(uc->uc_double, 1, ipcData::ipcMpiType, status->MPI_SOURCE,
            status->MPI_TAG, uc->comm->getDupComm(), MPI_STATUS_IGNORE);
  MpiHappensAfter(uc, uc->remote);
}

// completion callback function with clock update
void completePBHB(RequestData *uc, MPI_Status *status) {
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Wait(uc->pb_reqs, MPI_STATUS_IGNORE);
  else
    PMPI_Waitall(2, uc->pb_reqs, MPI_STATUSES_IGNORE);
  if (!uc->isCancelled())
    MpiHappensAfter(uc, uc->remote);
}

// completion callback function without clock update
void completePBnoHB(RequestData *uc, MPI_Status *status) {
  uc->isCancelled();
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Wait(uc->pb_reqs, MPI_STATUS_IGNORE);
  else
    PMPI_Waitall(2, uc->pb_reqs, MPI_STATUSES_IGNORE);
}

// cancel callback function
void cancelPB(RequestData *uc) {
  if (uc->pb_reqs[0] != MPI_REQUEST_NULL)
    PMPI_Cancel(uc->pb_reqs);
  if (uc->pb_reqs[1] != MPI_REQUEST_NULL)
    PMPI_Cancel(uc->pb_reqs + 1);
}

// completion callback function for persistent request with clock update
void completePersPBHB(RequestData *uc, MPI_Status *status) {
#if OnlyActivePB
  if (!analysis_flags->running)
    return;
#endif
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Wait(uc->pb_reqs, MPI_STATUS_IGNORE);
  else
    PMPI_Waitall(2, uc->pb_reqs, MPI_STATUSES_IGNORE);
  if (!uc->isCancelled())
    MpiHappensAfter(uc, uc->remote);
}

// completion callback function for persistent request without clock update
void completePersPBnoHB(RequestData *uc, MPI_Status *status) {
  uc->isCancelled();
#if OnlyActivePB
  if (!analysis_flags->running)
    return;
#endif
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Wait(uc->pb_reqs, MPI_STATUS_IGNORE);
  else
    PMPI_Waitall(2, uc->pb_reqs, MPI_STATUSES_IGNORE);
}

// start callback function for persistent request with clock update
void startPersPBHB(RequestData *uc) {
#if OnlyActivePB
  if (!analysis_flags->running)
    return;
#endif
  loadThreadTimers(uc);
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Start(uc->pb_reqs);
  else
    PMPI_Startall(2, uc->pb_reqs);
}

// start callback function for persistent request without clock update
void startPersPBnoHB(RequestData *uc) {
#if OnlyActivePB
  if (!analysis_flags->running)
    return;
#endif
  if (uc->pb_reqs[1] == MPI_REQUEST_NULL)
    PMPI_Start(uc->pb_reqs);
  else
    PMPI_Startall(2, uc->pb_reqs);
}

void init_timer_offsets() {
  auto cw_dup_data = cf.findData(MPI_COMM_WORLD);
  int size = cw_dup_data->getSize(), rank = cw_dup_data->getRank();
  auto cw_dup = cw_dup_data->getDupComm();

// build offset table
#define NTIMES 19
  Vector<double> localTimes, allTimes;
  double localTime, endTime, remoteTime;

  timeOffsets.Resize(size);
  localTimes.Resize(NTIMES);
  allTimes.Resize(size * NTIMES);

  for (int i = 0; i < NTIMES; i++) {
    if (rank == 0) {
      for (int j = 1; j < size; j++) {
        localTime = getTime();
        PMPI_Send(&localTime, 1, MPI_DOUBLE, j, 42, cw_dup);
        PMPI_Recv(&remoteTime, 1, MPI_DOUBLE, j, 42, cw_dup, MPI_STATUS_IGNORE);
        endTime = getTime();
        allTimes[j * NTIMES + i] = remoteTime - (localTime + endTime) / 2;
      }
    } else {
      PMPI_Recv(&remoteTime, 1, MPI_DOUBLE, 0, 42, cw_dup, MPI_STATUS_IGNORE);
      localTime = getTime();
      PMPI_Send(&localTime, 1, MPI_DOUBLE, 0, 42, cw_dup);
    }
  }
  if (rank == 0) {
    for (int i = 0; i < size; i++) {
      for (int j = 0; j < NTIMES; j++)
        allTimes[i * NTIMES + j] -= localTimes[j];
      std::sort(allTimes.begin() + i * NTIMES,
                allTimes.begin() + i * NTIMES + NTIMES);
      timeOffsets[i] = allTimes[i * NTIMES + NTIMES / 2];
    }
  }
  PMPI_Bcast(timeOffsets.begin(), size, MPI_DOUBLE, 0, cw_dup);
  localTimeOffset = localTime = timeOffsets[rank];
  if (rank == 0 && analysis_flags->verbose) {
    printf("Timer Offsets:");
    for (auto &v : timeOffsets) {
      v -= localTime;
      printf("%lf, ", v);
    }
    printf("\n");
  }
}

void init_processes(mpiTimer &mt) {
  PMPI_Comm_rank(MPI_COMM_WORLD, &myProcId);
  if (analysis_flags->verbose) {
    char processor_name[MPI_MAX_PROCESSOR_NAME];
    int name_len;
    PMPI_Get_processor_name(processor_name, &name_len);
    printf("Process %i at %s\n", myProcId, processor_name);
  }

  // create inter-node communicator
  PMPI_Comm_split_type(MPI_COMM_WORLD, MPI_COMM_TYPE_SHARED, myProcId,
                       MPI_INFO_NULL, &intra_node);
  PMPI_Comm_rank(intra_node, &myProcId_intra);
  if (myProcId_intra == 0) {
    PMPI_Comm_split(MPI_COMM_WORLD, 0, myProcId, &inter_node);
    PMPI_Comm_rank(inter_node, &myProcId_inter);
  } else {
    PMPI_Comm_split(MPI_COMM_WORLD, 1, myProcId, &inter_node);
    PMPI_Comm_free(&inter_node);
  }
  // initialize log files if logging is enabled
  if (myProcId_inter == 0 && LOGGING) {
    if (RELATIVE_LOGGING) {
      init_rel_log_file(myProcId_inter);
    } else {
      init_log_file(myProcId_inter);
    }
  }

  // allocate memory to store history of previous loads
  int n_processes = 1;
  PMPI_Comm_size(intra_node, &n_processes);
  if ((load_history.loads = (int **)malloc(HISTORY_DEPTH * sizeof(int *))) ==
      NULL) {
    fprintf(stderr, "DCB : Memory allocation failed\n");
  }
  for (size_t i = 0; i < HISTORY_DEPTH; i++) {
    if ((load_history.loads[i] = (int *)malloc(n_processes * sizeof(int))) ==
        NULL) {
      fprintf(stderr, "DCB : Memory allocation failed\n");
    }
  }
  for (size_t i = 0; i < n_processes; i++) {
    load_history.loads[load_history.newest][i] = 1;
  }
  load_history.old_sum = n_processes;
  load_history.num_CPUs = omp_get_max_threads();

// allocate memory for time measurement
#if defined(TIME_MEASUREMENT)
  if ((dcb_clock.total_balance_time =
           (double *)malloc(sizeof(double) * MAX_NUM_CALLS)) == NULL) {
    fprintf(stderr, "mpi-critical: balancing_time memory allocation failed\n");
    PMPI_Abort(MPI_COMM_WORLD, -1);
  }
#endif

  init_timer_offsets();
  if (!analysis_flags->running) {
    startTool(false, STATE_MPI);
  }
}

void balanceCores(CommData *commData) {
  if (!analysis_flags->enable_balance) {
    return;
  }

  bool isCommWorld = commData->isBasicallyCommWorld();
  short int balancing = 1;

  if (!isCommWorld) {
    // only balance if collective call on MPI_COMM_WORLD
    return;
  }

  double t = omp_get_wtime();

  if (omp_in_parallel() || cur_state == RANDOM) {
    balancing += 2;
  }

  if (dcb_clock.omp_parallel_time < 0.010) {
    balancing++;
  }

  short int balancing_global = true;
  PMPI_Allreduce(&balancing, &balancing_global, 1, MPI_SHORT, MPI_MAX,
                 MPI_COMM_WORLD);
  if (balancing_global > 2) {
#if defined(TIME_MEASUREMENT)
    t = omp_get_wtime() - t;
    dcb_clock.total_balance_time[dcb_clock.num_calls] = t;
    if (t < dcb_clock.min_time) {
      dcb_clock.min_time = t;
    }
    if (dcb_clock.max_time < t) {
      dcb_clock.max_time = t;
    }
    dcb_clock.num_calls++;
#endif
    return;
  }

  int load = 0;
  double diff_time = 0;

  // determine useful computation
  if (strcmp(analysis_flags->balance_metric, "agg_uc") == 0 ||
      analysis_flags->auto_power_balancing) {
    double agg_omp_uc = 0;
    for (auto tc = thread_clocks->begin(); tc != thread_clocks->end(); ++tc) {
      double inside_omp = 0;
      if ((*tc)->uc_outside_omp_parallel < 0) { // initial thread
        inside_omp = -(*tc)->uc_outside_omp_parallel;
      } else {
        inside_omp = (*tc)->clocks[CLOCK_USEFUL].thread;
      }

      agg_omp_uc += inside_omp;
    }
    double diff_time = agg_omp_uc - dcb_clock.last_agg_uc;
    dcb_clock.last_agg_uc = agg_omp_uc;
  }

  // determine load
  int num_threads_local = omp_get_max_threads();
  if (strcmp(analysis_flags->balance_metric, "agg_uc") == 0) {
    load = static_cast<int>((diff_time) * 1000);
  } else if (strcmp(analysis_flags->balance_metric, "total_parallel_time") ==
             0) {
    load = static_cast<int>((dcb_clock.omp_parallel_time) * 1000 *
                            num_threads_local);
  }

  int num_procs_intra = 1;
  int *list_loads;
  PMPI_Comm_size(intra_node, &num_procs_intra);
  if ((list_loads = (int *)malloc(sizeof(int) * num_procs_intra)) == NULL) {
    printf("DCB : Memory allocation failed\n");
    PMPI_Abort(MPI_COMM_WORLD, -1);
  }
  PMPI_Allgather(&load, 1, MPI_INT, list_loads, 1, MPI_INT, intra_node);
  int sum = 0;
  for (size_t i = 0; i < num_procs_intra; i++) {
    sum += list_loads[i];
  }
  if (balancing_global == 1) {
    // The loads are logged in a file by Rank 0 on each node
    if (myProcId_intra == 0 && LOGGING) {
      if (RELATIVE_LOGGING) {
        log_rel_loads(list_loads, num_procs_intra, myProcId_inter,
                      sum); // Only needed for logging
      } else {
        log_loads(list_loads, num_procs_intra,
                  myProcId_inter); // Only needed for logging
      }
    }
  } else {
    // There is no balancing if there is a rank with a load of zero,
    // but the loads are still logged
    if (myProcId_intra == 0 && LOGGING) {
      if (RELATIVE_LOGGING) {
        if (sum == 0) {
          log_rel_loads(load_history.loads[load_history.newest],
                        num_procs_intra, myProcId_inter, load_history.old_sum);
        } else {
          log_rel_loads(list_loads, num_procs_intra, myProcId_inter, sum);
        }
      } else {
        if (sum == 0) {
          log_loads(load_history.loads[load_history.newest], num_procs_intra,
                    myProcId_inter);
        } else {
          log_loads(list_loads, num_procs_intra, myProcId_inter);
        }
      }
    }
    free(list_loads);
#if defined(TIME_MEASUREMENT)
    t = omp_get_wtime() - t;
    dcb_clock.total_balance_time[dcb_clock.num_calls] = t;
    if (t < dcb_clock.min_time) {
      dcb_clock.min_time = t;
    }
    if (dcb_clock.max_time < t) {
      dcb_clock.max_time = t;
    }
    dcb_clock.num_calls++;
#endif
    return;
  }

  dcb_clock.cur_weight++;

  if (analysis_flags->auto_power_balancing) {
    double parallel_efficiency_local;
    parallel_efficiency_local = (diff_time) / (dcb_clock.omp_parallel_time *
                                               ((double)num_threads_local));

    double parallel_efficiency_min = 0;
    PMPI_Allreduce(&parallel_efficiency_local, &parallel_efficiency_min, 1,
                   MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);

    int num_procs_global = 1;
    PMPI_Comm_size(MPI_COMM_WORLD, &num_procs_global);

    dcb_clock.avg_parallel_efficiency =
        ((dcb_clock.avg_parallel_efficiency * ((double)dcb_clock.sum_weights)) +
         (parallel_efficiency_min * ((double)(dcb_clock.cur_weight)))) /
        ((double)(dcb_clock.sum_weights + dcb_clock.cur_weight));

    if (dcb_clock.avg_parallel_efficiency < 0.5) {
      set_mode_priority(1); // Use Power Aware policy
      dcb_clock.num_PA_balancing++;

    } else {
      set_mode_priority(0); // Use Reduce Computational-time policy
      dcb_clock.num_RC_balancing++;
    }
  }

  dcb_clock.weighted_load = static_cast<int>(
      ((dcb_clock.weighted_load * ((double)dcb_clock.sum_weights)) +
       (load * ((double)(dcb_clock.cur_weight)))) /
      ((double)(dcb_clock.sum_weights + dcb_clock.cur_weight)));
  dcb_clock.sum_weights += dcb_clock.cur_weight;

  // Determine the next state
  short int next = cur_state;
  switch (cur_state) {
  case BALANCED: {
    double old_rel_load = 1.0 / (double)num_procs_intra;
    double new_rel_load = ((double)load / (double)sum);
    if (!(-old_rel_load * 0.1 < old_rel_load - new_rel_load &&
          old_rel_load - new_rel_load < old_rel_load * 0.1)) {
      next = STATIC;
    }
    break;
  }
  case STATIC:
    break;
  case SLIDING:
    break;
  case RANDOM:
    break;
  }

  short int next_global = cur_state;
  PMPI_Allreduce(&next, &next_global, 1, MPI_SHORT, MPI_MAX, MPI_COMM_WORLD);
  switch (next_global) {
  case 0:
    cur_state = BALANCED;
    break;
  case 1:
    cur_state = STATIC;
    break;
  case 2:
    cur_state = SLIDING;
    break;
  case 3:
    cur_state = RANDOM;
    break;
  }

  add_loads(list_loads, num_procs_intra);
  load_history.old_sum = sum;

  if (analysis_flags->verbose) {
    // printf("OTF-DCB: Balancing...Rank %d has load %d\n", myProcId, load);
  }
  int old_socket = get_current_socket();

  dcb_balance(dcb_clock.weighted_load);

  if (analysis_flags->verbose) {
    // printf("Balancing took: %f\n", t);
  }
  int new_socket = get_current_socket();

  // Migrate memory if the rank spans multiple sockets
  if (analysis_flags->migrate_memory) {
    if (old_socket != new_socket) {
      printf("migrating memory from socket %d to socket %d\n", old_socket,
             new_socket);
      struct bitmask *oldmask = get_socket_mask(old_socket);
      struct bitmask *newmask = get_socket_mask(new_socket);
      numa_migrate_pages(0, oldmask, newmask);
    }
  }

  free(list_loads);
#if defined(TIME_MEASUREMENT)
  t = omp_get_wtime() - t;
  dcb_clock.total_balance_time[dcb_clock.num_calls] = t;
  if (t < dcb_clock.min_time) {
    dcb_clock.min_time = t;
  }
  if (dcb_clock.max_time < t) {
    dcb_clock.max_time = t;
  }
  dcb_clock.num_calls++;
#endif
  dcb_clock.omp_parallel_time = 0;
}

/************************
 *
 *  MPI WRAPPER FUNCTIONS
 *
 ************************/

extern "C" {

int MPI_Finalize(void) {
  mpiTimer mt{false, __func__};
  if (analysis_flags->running)
    DCHECK_EQ(thread_local_clock->getState(), STATE_MPI);
  else
    DCHECK_EQ(thread_local_clock->getState(), STATE_INIT);
  ipcData max_uc;
  loadThreadTimers(max_uc, REF_RANK);
  max_uc.Allreduce(cf.findData(MPI_COMM_WORLD));
  MpiHappensAfter(max_uc, 0);

  finishMeasurement();

  // free memory allocated by load balancing tool
  if (myProcId_intra == 0) {
    if (LOGGING) {
      end_logging();
    }
    PMPI_Comm_free(&inter_node);
    PMPI_Comm_free(&intra_node);
  }
  for (size_t i = 0; i < HISTORY_DEPTH; i++) {
    free(load_history.loads[i]);
  }
  free(load_history.loads);

  analysis_flags->running = false;
  ipcData::finiIpcData();
  dcb_free();
  return PMPI_Finalize();
}

/************************
 * Pcontrol
 ************************/

int MPI_Pcontrol(const int level, ...) {
  if (useMpi == false) {
    printf("MPI_Pcontrol called before MPI_Init or something is wrong with "
           "Fortran setup\n");
    MPI_Abort(MPI_COMM_SELF, -1);
  }
  if (level == 1) {
    if (analysis_flags->barrier)
      MPI_Barrier(MPI_COMM_WORLD);
    startTool();
  } else if (level == 0) {
    if (analysis_flags->barrier)
      MPI_Barrier(MPI_COMM_WORLD);
    stopTool();
  } else if (level > 2) {
    // custom balancing
    va_list args;
    va_start(args, level);
    const char *command = va_arg(args, const char *);
    if (strcmp(command, "balance") == 0) {
      CommData *cd = cf.findData(MPI_COMM_WORLD);
      balanceCores(cd);
    }
    va_end(args);
  }
  return MPI_SUCCESS;
}

/* =============== Fortran Wrappers for MPI_Pcontrol =============== */
static void MPI_Pcontrol_fortran_wrapper(MPI_Fint *level) {
  MPI_Pcontrol(*level);
}

void MPI_PCONTROL(MPI_Fint *level) { MPI_Pcontrol_fortran_wrapper(level); }

void mpi_pcontrol(MPI_Fint *level) { MPI_Pcontrol_fortran_wrapper(level); }

void mpi_pcontrol_(MPI_Fint *level) { MPI_Pcontrol_fortran_wrapper(level); }

void mpi_pcontrol__(MPI_Fint *level) { MPI_Pcontrol_fortran_wrapper(level); }

/* ================= End Wrappers for MPI_Pcontrol ================= */

} // extern "C"

// #include "fortran-wrapper.h"

// stores the current load of all processes in the history
int add_loads(int *loads, int n_processes) {
  load_history.newest = (load_history.newest + 1) % HISTORY_DEPTH;
  for (size_t i = 0; i < n_processes; i++) {
    load_history.loads[load_history.newest][i] = loads[i];
  }
  if (load_history.newest == load_history.oldest) {
    load_history.oldest = (load_history.oldest + 1) % HISTORY_DEPTH;
  }
  return 0;
}
