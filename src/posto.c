#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "posto.h"
#include "alertas.h"

/* A flag é local a cada processo; não há chamadas inseguras no handler. */
extern volatile sig_atomic_t wattcore_terminar;

static int enviar_potencia(int fd, int potencia)
{
    char msg[32];
    int n = snprintf(msg, sizeof msg, "%d\n", potencia);
    if (n < 0 || (size_t)n >= sizeof msg) { errno = EOVERFLOW; return -1; }
    /* Uma amostra cabe em PIPE_BUF. Se o FIFO encher, esperar sem
     * ocupar o CPU e voltar a verificar o pedido de encerramento. */
    while (!wattcore_terminar) {
        ssize_t r = write(fd, msg, (size_t)n);
        if (r == n) return 0;
        if (r >= 0) { errno = EIO; return -1; }
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) return -1;
        struct pollfd saida = {fd, POLLOUT, 0};
        if (poll(&saida, 1, 200) == -1 && errno != EINTR) return -1;
    }
    return 0;
}

/* Atualiza o estado apenas com acesso exclusivo à memória. */
static int estado(MemoriaPartilhada *m, size_t i, EstadoPosto e)
{
    while (sem_wait(&m->mutex) == -1) { if (errno != EINTR) return -1; }
    m->postos[i].estado = e;
    return sem_post(&m->mutex);
}

int posto_executar(MemoriaPartilhada *m, size_t i)
{
    int dados = -1, alertas = -1, resultado = -1;
    struct sigaction sa = {0};
    sa.sa_handler = SIG_IGN;
    if (sigemptyset(&sa.sa_mask) == -1 || sigaction(SIGPIPE,&sa,NULL) == -1) goto fim;
    if (wattcore_terminar) { resultado = 0; goto fim; }
    /* O gestor deve estar iniciado; O_NONBLOCK evita bloquear no arranque. */
    dados = open(FIFO_CARREGAMENTO, O_WRONLY | O_NONBLOCK);
    if (dados == -1) goto fim;
    alertas = open(FIFO_ALERTAS, O_WRONLY | O_NONBLOCK);
    if (alertas == -1) goto fim;
    if (estado(m,i,POSTO_ATIVO) == -1) goto fim;
    unsigned int semente = (unsigned int)time(NULL) ^ (unsigned int)getpid();
    const int potencias[] = {7, 11, 22, 50, 100, 150};
    while (!wattcore_terminar) {
        int potencia = potencias[rand_r(&semente) % (sizeof potencias / sizeof potencias[0])];
        unsigned int duracao = 5 + rand_r(&semente) % 11;
        for (unsigned int t = 0; t < duracao && !wattcore_terminar; t++) {
            if (alertas_processar(m,alertas) == -1 && errno != EINTR) goto fim;
            if (enviar_potencia(dados,potencia) == -1 && errno != EINTR) goto fim;
            if (!wattcore_terminar) sleep(INTERVALO_AMOSTRA_SEG);
        }
        if (wattcore_terminar) break;
        /* Um em cada três carregamentos, em média, precede uma manutenção. */
        if (rand_r(&semente) % 3 == 0) {
            if (alerta_registar(m,i,ALERTA_ENTRADA) == -1) goto fim;
            unsigned int restante = MANUTENCAO_SEG;
            while (restante && !wattcore_terminar) restante = sleep(restante);
            if (wattcore_terminar) break;
            if (alerta_registar(m,i,ALERTA_SAIDA) == -1) goto fim;
        }
    }
    resultado = 0;
fim:
    if (resultado == -1 && !wattcore_terminar) perror("posto");
    if (wattcore_terminar && errno == EINTR) resultado = 0;
    if (estado(m,i,POSTO_TERMINADO) == -1) { perror("estado"); resultado = -1; }
    if (dados != -1 && close(dados) == -1) { perror("close dados"); resultado = -1; }
    if (alertas != -1 && close(alertas) == -1) { perror("close alertas"); resultado = -1; }
    return resultado;
}
