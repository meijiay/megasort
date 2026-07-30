CC = gcc
CFLAGS = -Wall -Wextra -O2

megasort: megasort.c
	$(CC) $(CFLAGS) -o megasort megasort.c

clean:
	rm -f megasort *.txt
