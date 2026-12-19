#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include "alertas.h"

/* Um sinal pode interromper a espera sem adquirir o semáforo. */
static int bloquear(sem_t *mutex)
{
    while (sem_wait(mutex) == -1) {
        if (errno != EINTR) return -1;
    }
    return 0;
}

/* A eleição é efetuada sob o semáforo, excluindo sempre a origem. */
pid_t alerta_eleger(const MemoriaPartilhada *m, pid_t origem)
{
    pid_t eleito = -1;
    for (size_t i = 0; i < m->n; i++) {
        Posto p = m->postos[i];
        if (p.estado == POSTO_ATIVO && p.pid > 0 && p.pid != origem &&
            (eleito == -1 || p.pid < eleito)) eleito = p.pid;
    }
    return eleito;
}

/* Estado e evento são alterados na mesma secção crítica. */
int alerta_registar(MemoriaPartilhada *m, size_t i, TipoAlerta tipo)
{
    if (i >= m->n) { errno = EINVAL; return -1; }
    if (bloquear(&m->mutex) == -1) return -1;
    int resultado = 0;
    /* Com um único posto nunca existirá um irmão para enviar o aviso.
     * Mantemos a transição de estado sem acumular eventos impossíveis. */
    if (m->n == 1) {
        m->postos[i].estado = tipo == ALERTA_ENTRADA ? POSTO_MANUTENCAO : POSTO_ATIVO;
    }
    else if (m->quantidade == MAX_EVENTOS) { errno = ENOSPC; resultado = -1; }
    else {
        size_t pos = (m->inicio + m->quantidade) % MAX_EVENTOS;
        m->eventos[pos] = (EventoAlerta){m->postos[i].pid, tipo};
        m->quantidade++;
        m->postos[i].estado = tipo == ALERTA_ENTRADA ? POSTO_MANUTENCAO : POSTO_ATIVO;
    }
    int erro = errno;
    if (sem_post(&m->mutex) == -1) return -1;
    errno = erro;
    return resultado;
}

/* O FIFO é não bloqueante. Uma escrita curta e atómica sob o semáforo
 * permite confirmar o envio sem duplicação nem reserva abandonada.
 * Eventos sem irmão elegível permanecem na fila; outros podem avançar. */
int alertas_processar(MemoriaPartilhada *m, int fd)
{
    if (bloquear(&m->mutex) == -1) return -1;
    int resultado = 0;
    for (size_t i = 0; i < m->quantidade; i++) {
        EventoAlerta e = m->eventos[(m->inicio+i)%MAX_EVENTOS];
        if (alerta_eleger(m, e.origem) != getpid()) continue;
        char msg[MAX_ALERTA];
        int n = snprintf(msg, sizeof msg, "Aviso: O posto %ld %s manutenção.\n",
                         (long)e.origem, e.tipo == ALERTA_ENTRADA ? "entrou em" : "terminou a");
        if (n < 0 || (size_t)n >= sizeof msg) { errno = EOVERFLOW; resultado = -1; break; }
        ssize_t escritos = write(fd, msg, (size_t)n);
        if (escritos == -1 && (errno == EAGAIN || errno == EINTR)) break;
        if (escritos != n) { if (escritos >= 0) errno = EIO; resultado = -1; break; }
        for (size_t j = i; j + 1 < m->quantidade; j++)
            m->eventos[(m->inicio+j)%MAX_EVENTOS] = m->eventos[(m->inicio+j+1)%MAX_EVENTOS];
        m->quantidade--;
        break;
    }
    int erro = errno;
    if (sem_post(&m->mutex) == -1) return -1;
    errno = erro;
    return resultado;
}
