#include <stdio.h>
#include <stdlib.h>
#include "gestor.h"

int gestor_executar(double fator)
{
    /* TODO(Pedro): criar os FIFOs com mkfifo; validar caminhos existentes.
     * TODO(Pedro): abrir descritores sem bloquear; lidar com EOF/reconexão.
     * TODO(Pedro): instalar sigaction; reconstruir fd_set a cada select.
     * TODO(Pedro): reconstruir linhas e calcular energia por amostra.
     * TODO(Pedro): fechar descritores e unlink apenas dos FIFOs próprios.
     * Em falha parcial, libertar todos os recursos já adquiridos. */
    fprintf(stderr, "[WattCore] Gestor por implementar (fator %.2f).\n", fator);
    return EXIT_FAILURE;
}
