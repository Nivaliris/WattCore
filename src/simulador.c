#include <stdio.h>
#include <stdlib.h>
#include "simulador.h"

int simulador_executar(size_t n)
{
    /* TODO(I): criar memória partilhada; instalar tratamento de sinais.
     * TODO(I): fork N filhos, registar PIDs e criar barreira de arranque.
     * TODO(I): em falha parcial de fork, terminar e recolher filhos existentes.
     * TODO(I): waitpid com tratamento de EINTR; destruir memória no fim. */
    fprintf(stderr, "[WattCore] Simulador por implementar (%zu postos).\n", n);
    return EXIT_FAILURE;
}
