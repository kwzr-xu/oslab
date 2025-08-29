#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <dlfcn.h>
#include <sys/types.h>
#include <ctype.h>
#include <sys/wait.h>

#define LIB_PATH "tmp/shared/shared.so"
#define SRC_PATH "tmp/src/shared_src.c"
#define TEST_PATH "tmp/src/shared_test.c"
#define EVAL_FAILURE __LONG_LONG_MAX__

/* 位置无关？？？ */
/* ./crepl-64: symbol lookup error: tmp/shared/shared.so: undefined symbol: b */

int eval_id = 0;
char* DEP_FLAG = (sizeof(void*) == 4) ? "-m32" : "-m64";

/* For backup or recover */
void fcopy(char* src, char* dst){
    FILE* f_src = fopen(src, "r");
    FILE* f_dst = fopen(dst, "w");
    int ch;
    while((ch = fgetc(f_src)) != EOF)
        fputc(ch, f_dst);
    fclose(f_dst);
    fclose(f_src);
}

static void out(int color, const char* format, ...){
    printf("\033[3%dm", color);

    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    printf("\033[0m");
}

long long eval(const char* name, int exec){
    void* handle;
    int (*func)(void);

    handle = dlopen(LIB_PATH, RTLD_LAZY);
    if(!handle){
        out(1, "Can not open shared lib\n");
        return EVAL_FAILURE;
    }
    dlerror();

    *(int **)(&func) = dlsym(handle, name);

    const char *dlsym_error = dlerror();
    if(dlsym_error){
        out(1, "%s: No such function\n", name);
        return EVAL_FAILURE;
    }

    int ret = exec ? func() : 0;
    dlclose(handle);
    return ret;
}

void get_func_name(char* input, char* name){
    int cnt = 0;
    char* ptr = input;
    while(*ptr != '(')
        name[cnt++] = *(ptr++);
    name[cnt] = '\0';
}

int compile(char* path){
    remove(LIB_PATH);
    pid_t pid = fork();
    if(pid < 0){
        fprintf(stderr, "Fork fail\n");
        return -1;
    }
    else if(pid == 0){
        char* argv[] = {
            "gcc",
            "-shared",
            "-Wno-implicit-function-declaration",
            "-Werror",
            DEP_FLAG,
            "-fPIC",
            path,
            "-o", LIB_PATH,
            NULL
        };
        if(execvp("gcc", argv) != 0){
            exit(EXIT_FAILURE);
        }
        exit(EXIT_SUCCESS);
    } else {
        wait(NULL);
    }

    return 0;
}

void add_func(char* input){
    FILE* file = fopen(SRC_PATH, "a");
    fprintf(file, "%s\n", input);
    fclose(file);
}

void wrap_and_add(char* input, char* name){
    sprintf(name, "eval_%d", eval_id++);
    FILE* file = fopen(SRC_PATH, "a");
    fprintf(file, "int %s() {return (%s);}\n", name, input);
    fclose(file);
}

int process(char* input){
    if(strncmp(input, "int", 3) == 0){
        /* Check () */
        int pare_l = 0, pare_r = 0;
        for(int i = 0; i < strlen(input) && input[i] != '{'; i++){
            if(input[i] == '(') pare_l++;
            if(input[i] == ')') pare_r++;
        }
        if(pare_l != 1 || pare_r != 1)
            return false;
        fcopy(SRC_PATH, TEST_PATH);

        /* Add func to src */
        add_func(input);
        char name[128];
        get_func_name(input + 4, name);

        /* Check syntax */
        if(compile(SRC_PATH) == -1 || eval(name, 0) == EVAL_FAILURE){
            fcopy(TEST_PATH, SRC_PATH);
            return false;
        }
        out(2, "Added function: %s\n", name);
    } else {
        fcopy(SRC_PATH, TEST_PATH);
        char name[128];
        wrap_and_add(input, name);

        long long ret;
        if(compile(SRC_PATH) == -1 || (ret = eval(name, 1)) == EVAL_FAILURE){
            fcopy(TEST_PATH, SRC_PATH);
            return false;
        }

        out(2, "= %lld\n", ret);
    }
    return true;
}

int main(int argc, char *argv[]) {
    static char line[4096];

    mkdir("tmp", 0777);
    mkdir("tmp/src", 0777);
    mkdir("tmp/shared", 0777);
    
    /* Empty them */
    FILE* file = fopen(SRC_PATH, "w");
    fclose(file);
    file = fopen(TEST_PATH, "w");
    fclose(file);

    while(1){
        out(6, "crepl--> ");
        fflush(stdout);

        if(!fgets(line, sizeof(line), stdin))
            break;

        if(!process(line))
            out(1, "Invalid input\n");
    }
}
/*

int b(int cur){return cur==1 ? 999 : b(cur-1);}

*/