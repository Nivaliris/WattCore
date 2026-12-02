#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <math.h>
#include "common.h"
#include "gestor.h"

int main(int argc, char **argv)
{
    double fator = FATOR_TEMPO_PADRAO;
    if (argc > 2) {
        fprintf(stderr, "Uso: %s [fator_tempo]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        char *fim;
        errno = 0;
        fator = strtod(argv[1], &fim);
        if (errno || fim == argv[1] || *fim || !isfinite(fator) || fator <= 0) {
            fprintf(stderr, "Fator temporal inválido.\n");
            return EXIT_FAILURE;
        }
    }
    return gestor_executar(fator);
}
