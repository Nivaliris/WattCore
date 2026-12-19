
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <time.h>

#include "energia.h"
#include "gestor.h"

/* Caminhos dos FIFOs utilizados pelo projeto. */
#define FIFO_CARREGAMENTO "/tmp/pipe_carregamento"
#define FIFO_ALERTAS "/tmp/pipe_alertas"

/* Testa o cálculo de energia. */
static void testar_energia(void)
{
    double resultado;

    /* Cálculo correto */
    resultado = energia_amostra(100, 60.0, 1440.0);
    assert(fabs(resultado - 2400.0) < 0.000001);

    /* Potência inválida */
    errno = 0;
    resultado = energia_amostra(0, 60.0, 1440.0);
    assert(resultado == -1.0);
    assert(errno == EINVAL);

    /* Tempo negativo */
    errno = 0;
    resultado = energia_amostra(100, -1.0, 1440.0);
    assert(resultado == -1.0);
    assert(errno == EINVAL);

    /* Fator negativo */
    errno = 0;
    resultado = energia_amostra(100, 60.0, -1.0);
    assert(resultado == -1.0);
    assert(errno == EINVAL);

    printf("[TESTE] Energia: OK\n");
}

/* Aguarda que o gestor crie os FIFOs. */
static int esperar_fifo(const char *caminho)
{
    struct stat info;
    struct timespec espera = {0, 100000000};

    for (int i = 0; i < 50; i++) {
        if (lstat(caminho, &info) == 0 && S_ISFIFO(info.st_mode))
            return 0;

        nanosleep(&espera, NULL);
    }

    return -1;
}

/* Abre um FIFO para escrita. */
static int abrir_fifo(const char *caminho)
{
    struct timespec espera = {0, 100000000};

    for (int i = 0; i < 50; i++) {
        int fd = open(caminho, O_WRONLY | O_NONBLOCK);

        if (fd >= 0)
            return fd;

        if (errno != ENXIO && errno != EINTR)
            return -1;

        nanosleep(&espera, NULL);
    }

    return -1;
}

/* Envia uma mensagem pelo FIFO. */
static int enviar_mensagem(int fd, const char *mensagem)
{
    size_t tamanho = 0;

    while (mensagem[tamanho] != '\0')
        tamanho++;

    return write(fd, mensagem, tamanho) == (ssize_t)tamanho ? 0 : -1;
}

/* Testa o funcionamento do gestor através dos FIFOs. */
static void testar_gestor(void)
{
    pid_t pid;
    int fd_carga = -1;
    int fd_alertas = -1;
    int estado;
    int terminou = 0;

    struct timespec espera = {0, 100000000};

    fflush(stdout);
    pid = fork();

    assert(pid >= 0);

    if (pid == 0) {
        int resultado = gestor_executar(1440.0);
        _exit(resultado == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
    }

    /* Aguarda a criação dos FIFOs. */
    if (esperar_fifo(FIFO_CARREGAMENTO) != 0 ||
        esperar_fifo(FIFO_ALERTAS) != 0) {
        goto erro;
    }

    /* Abre os FIFOs para escrita. */
    fd_carga = abrir_fifo(FIFO_CARREGAMENTO);
    fd_alertas = abrir_fifo(FIFO_ALERTAS);

    if (fd_carga < 0 || fd_alertas < 0)
        goto erro;

    /* Envia uma mensagem inválida. */
    if (enviar_mensagem(fd_carga, "abc\n") != 0)
        goto erro;

    /* Envia uma mensagem válida. */
    if (enviar_mensagem(fd_carga, "100\n") != 0)
        goto erro;

    /* Envia um alerta. */
    if (enviar_mensagem(fd_alertas, "Teste de alerta\n") != 0)
        goto erro;

    nanosleep(&espera, NULL);

    /* Verifica se o gestor continua em execução. */
    if (waitpid(pid, &estado, WNOHANG) != 0)
        goto erro;

    printf("[TESTE] Gestor continua ativo após mensagem inválida: OK\n");

    /* Pede ao gestor para terminar. */
    kill(pid, SIGTERM);

    for (int i = 0; i < 50; i++) {
        if (waitpid(pid, &estado, WNOHANG) == pid) {
            terminou = 1;
            break;
        }

        nanosleep(&espera, NULL);
    }

    assert(terminou);
    assert(WIFEXITED(estado));
    assert(WEXITSTATUS(estado) == EXIT_SUCCESS);

    printf("[TESTE] Terminação do gestor: OK\n");

    close(fd_carga);
    close(fd_alertas);

    return;

erro:
    if (fd_carga >= 0)
        close(fd_carga);

    if (fd_alertas >= 0)
        close(fd_alertas);

    kill(pid, SIGTERM);

    if (waitpid(pid, &estado, 0) < 0)
        perror("waitpid");

    printf("[TESTE] Gestor: FALHOU\n");
    exit(EXIT_FAILURE);
}

int main(void)
{
    /* Evita que um FIFO sem leitores termine o programa com SIGPIPE. */
    signal(SIGPIPE, SIG_IGN);

    testar_energia();
    testar_gestor();

    struct stat info;
    assert(lstat(FIFO_CARREGAMENTO, &info) == -1 && errno == ENOENT);
    assert(lstat(FIFO_ALERTAS, &info) == -1 && errno == ENOENT);
    puts("[TESTE] Limpeza dos FIFOs: OK");

    return EXIT_SUCCESS;
}
