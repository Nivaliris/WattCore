#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <math.h>
#include <string.h>
#include "common.h"
#include "gestor.h"

int main(int argc, char **argv)
{
    double fator = FATOR_TEMPO_PADRAO;
    int indice = 1;

    /* --log mantém a saída tradicional, útil durante os testes. */
    if (argc > 1 && strcmp(argv[1], "--log") == 0) {
        if (setenv("WATTCORE_LOG", "1", 1) == -1) {
            perror("setenv");
            return EXIT_FAILURE;
        }
        indice++;
    }

    if (argc - indice > 1) {
        fprintf(stderr, "Uso: %s [--log] [fator_tempo]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc > indice) {
        char *fim;
        errno = 0;
        fator = strtod(argv[indice], &fim);
        if (errno || fim == argv[indice] || *fim ||
            !isfinite(fator) || fator <= 0) {
            fprintf(stderr, "Fator temporal inválido.\n");
            return EXIT_FAILURE;
        }
    }

    return gestor_executar(fator);
}

