/*
 * simulate.c
 *
 * Implement your (parallel) simulation here!
 *
 * TODO: header comment
 */

#include <stdio.h>
#include <stdlib.h>

#include "simulate.h"

#include <mpi.h>

// splits i_max points over size processes
// the first (i_max % size) ranks get one extra point
// writes this rank's start index into offset and its number of points into localsize
static void compute_chunk(int i_max, int size, int rank, int *offset, int *localsize) {
    int base = i_max / size;
    int rem  = i_max % size;
    *localsize = base + (rank < rem ? 1 : 0); 
    *offset = rank * base + (rank < rem ? rank : rem);
}

/*
 * Executes the entire simulation.
 *
 * i_max: how many data points are on a single wave
 * t_max: how many iterations the simulation should run
 * old_array: array of size i_max filled with data for t-1
 * current_array: array of size i_max filled with data for t
 * next_array: array of size i_max. You should fill this with t+1
 */

 // next_array is unused, every rank uses its own local buffers instead
double *simulate(const int i_max, const int t_max, double *old_array,
        double *current_array, double *next_array)
{
    (void)next_array;

    int rank, size;

    MPI_Init(NULL, NULL);

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int offset, localsize;
    compute_chunk(i_max, size, rank, &offset, &localsize);

    // every rank needs at least one point
    if (i_max < size) {
        if (rank == 0) {
            fprintf(stderr, "need at least as many points as processes\n");
        }
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    double *old  = calloc(localsize + 2, sizeof(double));
    double *cur  = calloc(localsize + 2, sizeof(double));
    double *next = calloc(localsize + 2, sizeof(double));

    // abort if allocation failed
    if (old == NULL || cur == NULL || next == NULL) {
        perror("calloc");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // copy chunk of global arrays into local arrays
    for (int i = 1; i <= localsize; i++) {
        cur[i]  = current_array[offset + i - 1];
        old[i]  = old_array[offset + i - 1];
        next[i] = current_array[offset + i - 1];
    }

    // rank 0 skips its first point and the last rank skips its last point
    // so the two ends of the whole wave stay fixed
    int first = (rank == 0) ? 2 : 1;
    int last  = (rank == size - 1) ? localsize - 1 : localsize;

    // find neighbour ranks
    // MPI_PROC_NULL at the ends turns send/recv into a no-op
    int left  = (rank > 0)        ? rank - 1 : MPI_PROC_NULL;
    int right = (rank < size - 1) ? rank + 1 : MPI_PROC_NULL;

    const double c = 0.15;

    // time-stepping loop
    for (int t = 0; t < t_max; t++) {
        // send first point left, receive right halo
        MPI_Sendrecv(&cur[1], 1, MPI_DOUBLE, left, 0,
                     &cur[localsize + 1], 1, MPI_DOUBLE, right, 0,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        // send last point right, receive left halo
        MPI_Sendrecv(&cur[localsize], 1, MPI_DOUBLE, right, 1,
                     &cur[0], 1, MPI_DOUBLE, left, 1,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        // compute next time step for own points
        for (int i = first; i <= last; i++) {
            next[i] = 2.0 * cur[i] - old[i]
                    + c * (cur[i - 1] - (2.0 * cur[i] - cur[i + 1]));
        }

        // rotate buffers
        double *tmp = old;
        old = cur;
        cur = next;
        next = tmp;
    }

    // master gathers workers results
    if (rank == 0) {
        // master's chunk
        for (int i = 1; i <= localsize; i++) {
            current_array[offset + i - 1] = cur[i];
        }
        // receive every other rank's chunk and put it at that rank's offset
        for (int p = 1; p < size; p++) {
            int p_offset, p_localsize;
            compute_chunk(i_max, size, p, &p_offset, &p_localsize);
            MPI_Recv(&current_array[p_offset], p_localsize, MPI_DOUBLE, p, 2,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
    } else {
        // workers send their points to the master (excluding halo cells)
        MPI_Send(&cur[1], localsize, MPI_DOUBLE, 0, 2, MPI_COMM_WORLD);
    }

    free(old);
    free(cur);
    free(next);

    MPI_Finalize();

    // only the master returns the result
    // workers return NULL so main doesn't print timing or write result.txt for them
    if (rank == 0) {
        return current_array;
    }
    return NULL;
}
