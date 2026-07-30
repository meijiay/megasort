/*
 * Megasort
 *
 * Parallel external sorting program implemented in C.
 * Uses multiple processes, pipes, and file redirection
 * to efficiently sort large datasets.
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <string.h>

//max num of files expect to handle
#define MAX_FILES 10000
#define NAME_LEN 256

//print error message and exit
void die(const char *msg) {
    perror(msg);
    exit(1);
}

int main(int argc, char *argv[]) {

    //check for correct num of command line arguments
    if (argc != 7) {
        fprintf(stderr,
            "Usage: %s split_prog sort_prog merge_prog input_file max_lines output_file\n",
            argv[0]);
        exit(1);
    }

    //read command line arguments
    char *split_prog  = argv[1];
    char *sort_prog   = argv[2];
    char *merge_prog  = argv[3];
    char *input_file  = argv[4];
    char *max_lines   = argv[5];
    char *output_file = argv[6];

    /*
    STEP 1: SPLIT
    - run split program to divide large input file into smaller files
    - split program prints num of parts to stout, so we capture that 
    using a pipe
    */
    int pipefd[2];
    if (pipe(pipefd) < 0) die("pipe");

    pid_t pid = fork();
    if (pid < 0) die("fork");

    if (pid == 0) {
        //child process: run split prog
        close(pipefd[0]);   //close read end
        dup2(pipefd[1], STDOUT_FILENO); //redirect stdout to pipe
        close(pipefd[1]);

        execl(split_prog, split_prog, input_file, max_lines, NULL);
        die("exec split");
    }

    //parent process
    close(pipefd[1]);   //close write end

    char buf[64];
    int n = read(pipefd[0], buf, sizeof(buf) - 1);
    if (n <= 0) die("read split output");
    buf[n] = '\0';

    int parts = atoi(buf);  //num of part files created
    close(pipefd[0]);
    waitpid(pid, NULL, 0);  //wait for split to finish

    /* 
    STEP 2: SORT - PARALLEL
    for each part file:
    - fork a child
    - redirect stdin from partX.txt
    - redirect stdout to sorted_partX.txt
    - exec sort prog
    all sort processes run in parallel to maximize cpu usage
    */
    char sorted_files[MAX_FILES][NAME_LEN];

    for (int i = 0; i < parts; i++) {
        pid = fork();
        if (pid < 0) die("fork");

        if (pid == 0) {
            char part_name[NAME_LEN];
            char sorted_name[NAME_LEN];

            snprintf(part_name, NAME_LEN, "part%d.txt", i);
            snprintf(sorted_name, NAME_LEN, "sorted_part%d.txt", i);

            int in = open(part_name, O_RDONLY);
            int out = open(sorted_name,
                           O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (in < 0 || out < 0) die("open");

            dup2(in, STDIN_FILENO);     //stdin - part file
            dup2(out, STDOUT_FILENO);   //stdout - sorted file
            close(in);
            close(out);

            execl(sort_prog, sort_prog, NULL);
            die("exec sort");
        }

        //parent keeps track of sorted file names
        snprintf(sorted_files[i], NAME_LEN, "sorted_part%d.txt", i);
    }

    //wait for all sorting processes to finish
    for (int i = 0; i < parts; i++) {
        wait(NULL);
    }

    /* 
    STEP 3: MERGE SORTED FILES - PARALLEL MERGE ROUNDS
    repeatly merge pairs of sorted files:
    - round 0 - merge sorted_part0 + 1, etc
    - round 1 - merge results of round 0
    - continue until only 1 file remains
    each round launches all merge processes in parallel, then waits for 
    all of them to finish
    */
    int current = parts;    //num of files in cur round
    int round = 0;

    while (current > 1) {
        int idx = 0;
        pid_t merge_pids[MAX_FILES];
        int merge_count = 0;

        for (int i = 0; i < current; i += 2) {

            //if there is odd file out, carry it to next round
            if (i + 1 == current) {
                strcpy(sorted_files[idx++], sorted_files[i]);
                continue;
            }

            pid = fork();
            if (pid < 0) die("fork");

            if (pid == 0) {
                char merged_name[NAME_LEN];
                snprintf(merged_name, NAME_LEN,
                         "merge_r%d_%d.txt", round, idx);

                int out = open(merged_name,
                               O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (out < 0) die("open");

                dup2(out, STDOUT_FILENO);       //stdout - merge file
                close(out);

                execl(merge_prog, merge_prog,
                      sorted_files[i],
                      sorted_files[i + 1],
                      NULL);
                die("exec merge");
            }

            //parent records merged file name and child pid
            char merged_name[NAME_LEN];
            snprintf(merged_name, NAME_LEN,
                     "merge_r%d_%d.txt", round, idx);
            strcpy(sorted_files[idx++], merged_name);

            merge_pids[merge_count++] = pid;
        }

        //wait for all merges in this round
        for (int i = 0; i < merge_count; i++) {
            waitpid(merge_pids[i], NULL, 0);
        }

        current = idx;      //num of files for next round
        round++;
    }

    /* FINAL OUTPUT - RENAME FINAL FILE TO OUTPUT FILE */
    rename(sorted_files[0], output_file);
    return 0;
}
