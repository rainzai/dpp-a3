// TODO: header comment

#include <stdio.h>
#include <mpi.h>

int MYMPI_Bcast(void *buffer, int count, MPI_Datatype datatype,
                int root, MPI_Comm communicator)
{
    int rank, size;
    MPI_Comm_rank(communicator, &rank);
    MPI_Comm_size(communicator, &size);

    // nothing to send
    if (size == 1) {
        return MPI_SUCCESS;
    }

    // neighbours on the ring (wraps around)
    int right = (rank + 1) % size;
    int left  = (rank - 1 + size) % size;

    // position relative to the root, so root is always 0
    int rel = (rank - root + size) % size;

    // clockwise side gets rel 1 until the half point,
    // counter-clockwise side gets the rest
    int half = size / 2;

    if (rel == 0) {
        // root starts both chains
        MPI_Send(buffer, count, datatype, right, 0, communicator);
        // with only 2 processes left and right are the same, so send only once
        if (size > 2) {
            MPI_Send(buffer, count, datatype, left, 0, communicator);
        }
    } else if (rel <= half) {
        // clockwise
        MPI_Recv(buffer, count, datatype, left, 0, communicator, MPI_STATUS_IGNORE);
        // pass on unless end of chain
        if (rel < half) {
            MPI_Send(buffer, count, datatype, right, 0, communicator);
        }
    } else {
        // counter-clockwise
        MPI_Recv(buffer, count, datatype, right, 0, communicator, MPI_STATUS_IGNORE);
        // pass on unless end of chain
        if (rel > half + 1) {
            MPI_Send(buffer, count, datatype, left, 0, communicator);
        }
    }

    return MPI_SUCCESS;
}

// tests MYMPI_Bcast
int main(void)
{
    int rank, size, errors = 0;

    MPI_Init(NULL, NULL);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // every rank gets tested as root
    for (int root = 0; root < size; root++) {
        int data[100];
        // only the root has the real data, so the rest starts with -1
        for (int i = 0; i < 100; i++) {
            data[i] = (rank == root) ? root * 100 + i : -1;
        }

        MYMPI_Bcast(data, 100, MPI_INT, root, MPI_COMM_WORLD);

        // check if everyone has root's data
        for (int i = 0; i < 100; i++) {
            if (data[i] != root * 100 + i) {
                errors++;
            }
        }
    }

    printf("rank %d: %d errors\n", rank, errors);

    MPI_Finalize();
    return 0;
}