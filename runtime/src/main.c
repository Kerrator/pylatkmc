#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mpi.h>

#include "io/config_reader.h"
#include "mpi/replica.h"

#define LATKMC_VERSION "0.1.0-scaffold"

static void print_usage(const char *argv0) {
    fprintf(stderr,
        "latkmc %s\n"
        "usage: %s <input.ini>\n"
        "\n"
        "Run one replica per MPI rank. See README.md for input-file format.\n",
        LATKMC_VERSION, argv0);
}

int main(int argc, char **argv) {
#if defined(PYLATKMC_OBSERVE) && defined(PYLATKMC_INCREMENTAL)
    if (argc == 2 && !strcmp(argv[1], "--parting-identity")) {
        replica_print_identity();
        return 0;
    }
#endif
    MPI_Init(&argc, &argv);

    int rank = 0, nranks = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nranks);

    if (rank == 0 && argc >= 2) {
        printf("latkmc %s — %d rank%s\n",
               LATKMC_VERSION, nranks, nranks == 1 ? "" : "s");
    }

    InputConfig cfg;
    ReplicaContext rep;
    int rc = 0;
    if (argc >= 2) {
        rc = input_config_load(&cfg, argv[1]);
#ifdef PYLATKMC_OBSERVE
        cfg.binary_path = argv[0];
#endif
        if (rc != 0) {
            fprintf(stderr, "[rank %d] input_config_load failed: %d\n", rank, rc);
        } else {
            rc = replica_init(&rep, &cfg, rank, nranks);
            if (rc != 0) fprintf(stderr, "[rank %d] replica_init failed: %d\n", rank, rc);
        }
    }

    /* Agree on startup: a rank that left alone would hang the others in the
     * collectives below. If any rank failed, no replica runs, and every rank
     * exits 2 if one was given no input file, else 1. */
    int startup_status = (argc < 2) ? 2 : (rc != 0), job_status = 0;
    MPI_Allreduce(&startup_status, &job_status, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    if (job_status != 0) {
        if (job_status == 2 && rank == 0) print_usage(argv[0]);
        MPI_Finalize();
        return job_status;
    }

    rc = replica_run(&rep, &cfg);
    if (rc != 0) fprintf(stderr, "[rank %d] replica_run failed: %d\n", rank, rc);

    /* A trap (-ENODATA: no event left) exits 0; any other failure, on any rank,
     * makes every rank exit 1. The reduction is also the pre-aggregate barrier. */
    int run_failed = (rc != 0 && rc != -ENODATA), any_run_failed = 0;
    MPI_Allreduce(&run_failed, &any_run_failed, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    int agg_rc = replica_aggregate(&rep, &cfg);
    if (agg_rc != 0) fprintf(stderr, "[rank %d] replica_aggregate failed: %d\n", rank, agg_rc);

    /* mpirun kills the job at the first non-zero exit: every rank flushes its
     * output, and rank 0 finishes the aggregate, before any rank leaves. The
     * reduction is that barrier; an aggregate that was not written (rank 0) or
     * not gathered (any rank) makes every rank exit 1 as well. */
    fflush(stdout);
    int agg_failed = (agg_rc != 0), any_agg_failed = 0;
    MPI_Allreduce(&agg_failed, &any_agg_failed, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    MPI_Finalize();
    return (any_run_failed || any_agg_failed) ? 1 : 0;
}
