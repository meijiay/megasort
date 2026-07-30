# Megasort
A parallel external sorting program implemented in C. The program efficiently sorts large datasets by splitting the input file, sorting partitions concurrently, and merging the results using multiple processes.

## About
This project was completed as part of Operating Systems (COP 4600) course. The assignment focused on designing a parallel sorting system that utilizes Unix process management, inter-process communication, and file redirection to improve sorting performance on large datasets.

## Features
- Splits a large input file into smaller partitions
- Sorts partitions in parallel using multiple processes
- Merges sorted partitions in parallel
- Uses pipes for inter-process communication
- Redirects standard input and output with file descriptors
- Synchronizes child processes using `wait()` and `waitpid()`

## Technologies
- C
- Unix/Linux
- Process Management (`fork`, `exec`)
- Pipes
- File I/O and Redirection
- Process Synchronization (`wait`, `waitpid`)

## How It Works
1. Splits the input file into smaller files.
2. Creates child processes to sort each partition concurrently.
3. Waits for all sorting processes to complete.
4. Repeatedly merges sorted files in parallel until a single sorted output file remains.
5. Renames the final merged file to the requested output filename.
