CC = mpicc
CFLAGS = -std=c99 -O2 -Wall

bcast: bcast.c
	$(CC) $(CFLAGS) -o $@ $<

runlocal: bcast
	mpirun -n 4 ./bcast

clean:
	rm -f bcast