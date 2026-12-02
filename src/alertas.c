#include <errno.h>
#include "alertas.h"

pid_t alerta_eleger(const MemoriaPartilhada *memoria, pid_t origem)
{
    /* TODO(I): percorrer postos e escolher menor PID ativo diferente da origem.
     * A eleição deve decorrer sob proteção do mutex. */
    (void)memoria; (void)origem;
    errno = ENOSYS;
    return -1;
}

int alerta_registar(MemoriaPartilhada *memoria, size_t indice, TipoAlerta tipo)
{
    /* TODO(I): atualizar estado e enfileirar evento atomicamente.
     * Não sobrescrever eventos quando a fila estiver cheia. */
    (void)memoria; (void)indice; (void)tipo;
    errno = ENOSYS;
    return -1;
}

int alertas_processar(MemoriaPartilhada *memoria, int fd_alertas)
{
    /* TODO(I): eleger, reservar e enviar evento pelo irmão ativo.
     * Evitar duplicados e bloqueio no mutex durante I/O; tratar EAGAIN/EPIPE.
     * Se não houver irmão elegível, conservar o evento pendente. */
    (void)memoria; (void)fd_alertas;
    errno = ENOSYS;
    return -1;
}
