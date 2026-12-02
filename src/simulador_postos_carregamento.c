#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
#include "simulador.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <N>\n", argv[0]);
        return EXIT_FAILURE;
    }
    char *fim;
    errno = 0;
    long n = strtol(argv[1], &fim, 10);
    if (errno || fim == argv[1] || *fim || n < 1 || n > MAX_POSTOS) {
        fprintf(stderr, "N deve estar entre 1 e %d.\n", MAX_POSTOS);
        return EXIT_FAILURE;
    }
    return simulador_executar((size_t)n);
}
