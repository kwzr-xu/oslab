#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/wait.h>
#include <string.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>

typedef struct{
    char name[64];
    double time;
}SYS_call;

SYS_call calls[2048];
int callCnt = 0;
double totTime = 0;
clock_t start, pre;

// static void out(int color, const char* format, ...){
//     printf("\033[3%dm", color);
//     va_list args;
//     va_start(args, format);
//     vprintf(format, args);
//     va_end(args);
//     printf("\033[0m");
// }

int compare(const void *aa, const void *bb){
    const SYS_call *a = (const SYS_call*) aa;
    const SYS_call *b = (const SYS_call*) bb;
    return a->time < b->time;
}

void printf_info(){
    qsort(calls, callCnt, sizeof(SYS_call), compare);
    printf("==================\nTime: %fs\n", (double)(clock() - start) / CLOCKS_PER_SEC);
    for(int i = 0; i < callCnt && i < 5; i++){
        printf("%s (%d%%)\n", calls[i].name, (int)(100 * calls[i].time / totTime));
    }
    for (int i = 0; i < 80; i++) printf("%c", '\0');
    fflush(stdout);
}

int main(int argc, char *argv[], char *envp[]) {
    /* 创建管道 */
    int pipepid[2];
    if(pipe(pipepid) == -1){
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    /* 创建子进程 */
    pid_t pid = fork();
    if(pid == -1){
        perror("fork");
        exit(EXIT_FAILURE);
    } else if(pid == 0){
        /* 子进程: */
        close(pipepid[0]);
        char *exec_argv[64] = {"/usr/bin/strace", "-T"};

        for(int i = 1; i < argc; i++){
            exec_argv[i+1] = argv[i];
        }
        exec_argv[argc+1] = NULL;

        int fd_null = open("/dev/null", 1);
        dup2(fd_null, STDOUT_FILENO);
        dup2(pipepid[1], STDERR_FILENO);

        execve("strace", exec_argv, envp);
        execve("/bin/strace", exec_argv, envp);
        execve("/usr/bin/strace", exec_argv, envp);
        exit(EXIT_FAILURE);
    }

    close(pipepid[1]);
    char buffer[4096];
    char syscall[64];

    FILE* file = fdopen(pipepid[0], "r");
    double interval = 0.04;

    start = pre = clock();

    while(fgets(buffer, sizeof(buffer), file)){
        if(strrchr(buffer, '(') == NULL || strrchr(buffer, ')') == NULL || \
            strrchr(buffer, '<') == NULL || strrchr(buffer, '>') == NULL) continue;
        /* Phrase syscall name */
        char* ptr = buffer;
        while(*ptr != '(') ptr++;
        int len = ptr - buffer;
        strncpy(syscall, buffer, len);
        syscall[len] = '\0';
        if(strcmp(syscall, "exit_group") == 0)
            break;
        
        /* Phrase syscall time */
        double sys_time;
        char* time_str = buffer;
        while(*time_str != '<') time_str++;
        time_str++;
        ptr = time_str;
        while(*ptr != '>') ptr++;
        *ptr = '\0';
        sys_time = atof(time_str);
        totTime += sys_time;

        /* Find syscall in table */
        int found = 0;
        for(int i = 0; i < callCnt; i++){
            if(strcmp(calls[i].name, syscall) == 0){
                found = 1;
                calls[i].time += sys_time;
                break;
            }
        }
        if(!found){
            strncpy(calls[callCnt].name, syscall, len);
            calls[callCnt].name[len] = '\0';
            calls[callCnt].time = sys_time;
            callCnt++;
        }

        /* Print trace info */
        if((double)(clock() - pre) / CLOCKS_PER_SEC > interval){
            printf_info();
            pre = clock();
        }
    }
    
    printf_info();

    fclose(file);
    waitpid(pid, NULL, 0);
    // out(3, "Main terminated\n");

    return 0;
}
/*
exit_group ????

*/