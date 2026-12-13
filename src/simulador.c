#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "simulador.h"
#include "posto.h"

volatile sig_atomic_t wattcore_terminar;
static void parar(int sinal) { (void)sinal; wattcore_terminar = 1; }

/* A máscara evita a corrida entre verificar o sinal e aguardar um filho. */
int simulador_executar(size_t n)
{
    struct sigaction sa = {0};
    sa.sa_handler = parar;
    if (sigemptyset(&sa.sa_mask) == -1 || sigaction(SIGINT,&sa,NULL) == -1 ||
        sigaction(SIGTERM,&sa,NULL) == -1 || sigaction(SIGCHLD,&sa,NULL) == -1) {
        perror("sigaction"); return EXIT_FAILURE;
    }
    sigset_t bloqueados, anterior;
    if (sigemptyset(&bloqueados) == -1 || sigaddset(&bloqueados,SIGCHLD) == -1 ||
        sigaddset(&bloqueados,SIGINT) == -1 || sigaddset(&bloqueados,SIGTERM) == -1 ||
        sigprocmask(SIG_BLOCK,&bloqueados,&anterior) == -1) { perror("sigprocmask"); return EXIT_FAILURE; }
    MemoriaPartilhada *m = memoria_criar(n);
    if (!m) { perror("memoria_criar"); return EXIT_FAILURE; }
    pid_t filhos[MAX_POSTOS] = {0};
    size_t criados = 0;
    int resultado = EXIT_SUCCESS;
    /* Barreira via pipe anónimo: EOF liberta todos após registar os PIDs. */
    int barreira[2];
    if (pipe(barreira) == -1) { perror("pipe"); if(memoria_destruir(m)==-1) perror("memoria_destruir"); return EXIT_FAILURE; }
    for (; criados < n; criados++) {
        pid_t pid = fork();
        if (pid == -1) { perror("fork"); resultado = EXIT_FAILURE; break; }
        if (pid == 0) {
            if (close(barreira[1]) == -1) _exit(EXIT_FAILURE);
            char c;
            if (read(barreira[0], &c, 1) != 0 || close(barreira[0]) == -1) _exit(EXIT_FAILURE);
            if (sigprocmask(SIG_SETMASK,&anterior,NULL) == -1) _exit(EXIT_FAILURE);
            _exit(posto_executar(m, criados) == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
        }
        filhos[criados] = pid;
        m->postos[criados].pid = pid;
        m->postos[criados].estado = POSTO_PENDENTE;
    }
    if (close(barreira[0]) == -1) { perror("close"); resultado = EXIT_FAILURE; }
    if (close(barreira[1]) == -1) { perror("close"); resultado = EXIT_FAILURE; }
    /* Qualquer saída inesperada de um filho encerra toda a simulação. */
    if (resultado == EXIT_SUCCESS) {
        if (sigsuspend(&anterior) == -1 && errno != EINTR) { perror("sigsuspend"); resultado = EXIT_FAILURE; }
    }
    for (size_t i = 0; i < criados; i++)
        if (kill(filhos[i], SIGTERM) == -1 && errno != ESRCH) { perror("kill"); resultado = EXIT_FAILURE; }
    for (size_t i = 0; i < criados; i++) {
        int estado; pid_t r;
        do { r = waitpid(filhos[i], &estado, 0); } while (r == -1 && errno == EINTR);
        if (r == -1) { perror("waitpid"); resultado = EXIT_FAILURE; }
        else if (!WIFEXITED(estado) || WEXITSTATUS(estado) != 0) resultado = EXIT_FAILURE;
    }
    if (memoria_destruir(m) == -1) { perror("memoria_destruir"); resultado = EXIT_FAILURE; }
    return resultado;
}
