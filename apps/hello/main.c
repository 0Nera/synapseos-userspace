// apps/hello/main.c
// Greets the object with a "Hello, {object}!".
/*
    void hello(char *name) - prints a greeting message to the console.
    int main(int argc, char **argv) - entry point of the program, calls hello() with args.
*/

#include <synlibc.h>

void hello(char *name) {
    syn_printf("Hello, %s!\n", name);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        hello("World");
    } else {
        for (int i = 1; i < argc; i++) {
            hello(argv[i]);
        }
    }

    return 0;
}