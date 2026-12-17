
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <sys/file.h>
#include <limits.h>
#include <ctype.h>
#include <math.h>

#include "common.h"
#include "gestor.h"
#include "energia.h"

#define MAX_LINHA_POTENCIA 64
#define TAM_BLOCO 1024
#define FICHEIRO_LOCK "/tmp/wattcore_gestor.lock"

static volatile sig_atomic_t terminar = 0;

/* O handler apenas altera uma flag. */
static void tratar_sinal(int sinal)
{
    (void)sinal;
    terminar = 1;
}

/* Verifica se o caminho existe e se é realmente um FIFO.
   Se não existir, cria-o e regista que pertence ao gestor. */
static int garantir_fifo(const char *caminho, int *criado)
{
    struct stat info;

    *criado = 0;

    if (lstat(caminho, &info) == 0) {
        if (S_ISFIFO(info.st_mode))
            return 0;

        errno = EEXIST;
        return -1;
    }

    if (errno != ENOENT)
        return -1;

    if (mkfifo(caminho, 0600) == 0) {
        *criado = 1;
        return 0;
    }

    /* Outro processo pode ter criado o caminho entretanto. */
    if (errno == EEXIST) {
        if (lstat(caminho, &info) == 0 && S_ISFIFO(info.st_mode))
            return 0;

        errno = EEXIST;
    }

    return -1;
}

/* Interpreta uma linha completa recebida de um FIFO. */
static int processar_linha(
    char *linha,
    int alerta,
    double fator,
    double *total
)
{
    if (alerta) {
        if (*linha != '\0') {
            printf("[ALERTA] %s\n", linha);
            fflush(stdout);
        }

        return 0;
    }

    char *fim;
    errno = 0;

    long potencia = strtol(linha, &fim, 10);

    if (fim == linha || errno == ERANGE ||
        potencia <= 0 || potencia > INT_MAX) {
        errno = EPROTO;
        return -1;
    }

    while (isspace((unsigned char)*fim))
        fim++;

    if (*fim != '\0') {
        errno = EPROTO;
        return -1;
    }

    double energia = energia_amostra(
        (int)potencia,
        INTERVALO_AMOSTRA_SEG,
        fator
    );

    if (energia < 0.0 || !isfinite(energia)) {
        if (errno == 0)
            errno = ERANGE;
        return -1;
    }

    double novo_total = *total + energia;

    if (!isfinite(novo_total)) {
        errno = ERANGE;
        return -1;
    }

    *total = novo_total;

    printf(
        "[WattCore] Potencia: %ld kW | "
        "Energia: %.6f kWh_sim | "
        "Total: %.6f kWh_sim\n",
        potencia,
        energia,
        *total
    );

    fflush(stdout);

    return 0;
}

/* Reconstrói linhas completas, mesmo quando read() recebe
   apenas uma parte da mensagem ou várias mensagens juntas. */
static int reconstruir_linhas(
    const char *dados,
    size_t quantidade,
    char *linha,
    size_t capacidade,
    size_t *usado,
    int alerta,
    double fator,
    double *total
)
{
    for (size_t i = 0; i < quantidade; i++) {

        if (dados[i] == '\n') {

            if (*usado > 0 && linha[*usado - 1] == '\r')
                (*usado)--;

            linha[*usado] = '\0';

            if (processar_linha(linha, alerta, fator, total) == -1)
                return -1;

            *usado = 0;
        }
        else {

            if (*usado + 1 >= capacidade) {
                errno = EOVERFLOW;
                return -1;
            }

            linha[*usado] = dados[i];
            (*usado)++;
        }
    }

    return 0;
}

/* Lê um bloco de um FIFO e envia-o para o reconstrutor.
   Um descritor auxiliar de escrita evita EOF contínuo quando
   todos os produtores desligam temporariamente. */
static int ler_fifo(
    int *fd,
    const char *caminho,
    char *linha,
    size_t capacidade,
    size_t *usado,
    int alerta,
    double fator,
    double *total
)
{
    char bloco[TAM_BLOCO];

    ssize_t n = read(*fd, bloco, sizeof bloco);

    if (n == -1) {
        if (errno == EINTR ||
            errno == EAGAIN ||
            errno == EWOULDBLOCK)
            return 0;

        return -1;
    }

    /* EOF inesperado: reabrir o lado de leitura. */
    if (n == 0) {
        int novo_fd = open(
            caminho,
            O_RDONLY | O_NONBLOCK | O_CLOEXEC
        );

        if (novo_fd == -1)
            return -1;

        if (close(*fd) == -1) {
            close(novo_fd);
            return -1;
        }

        *fd = novo_fd;
        *usado = 0;

        return 0;
    }

    return reconstruir_linhas(
        bloco,
        (size_t)n,
        linha,
        capacidade,
        usado,
        alerta,
        fator,
        total
    );
}

int gestor_executar(double fator)
{
    int lock_fd = -1;

    int dados_r = -1;
    int dados_w = -1;

    int alertas_r = -1;
    int alertas_w = -1;

    int criado_dados = 0;
    int criado_alertas = 0;

    int resultado = EXIT_FAILURE;
    int erro = 0;

    int sinal_int_instalado = 0;
    int sinal_term_instalado = 0;

    struct sigaction sa = {0};
    struct sigaction antigo_int;
    struct sigaction antigo_term;

    double total = 0.0;

    char linha_dados[MAX_LINHA_POTENCIA] = {0};
    char linha_alertas[MAX_ALERTA] = {0};

    size_t usado_dados = 0;
    size_t usado_alertas = 0;

    terminar = 0;

    /* Validar o fator. */
    if (!isfinite(fator) || fator <= 0.0) {
        errno = EINVAL;
        goto falha;
    }

    /* Impedir duas instâncias simultâneas do gestor. */
    lock_fd = open(
        FICHEIRO_LOCK,
        O_CREAT | O_RDWR | O_CLOEXEC,
        0600
    );

    if (lock_fd == -1)
        goto falha;

    if (flock(lock_fd, LOCK_EX | LOCK_NB) == -1)
        goto falha;

    /* Criar ou validar os FIFOs. */
    if (garantir_fifo(FIFO_CARREGAMENTO, &criado_dados) == -1)
        goto falha;

    if (garantir_fifo(FIFO_ALERTAS, &criado_alertas) == -1)
        goto falha;

    /* Abrir primeiro a leitura, sem bloquear. */
    dados_r = open(
        FIFO_CARREGAMENTO,
        O_RDONLY | O_NONBLOCK | O_CLOEXEC
    );

    if (dados_r == -1)
        goto falha;

    /* Descritor auxiliar para evitar EOF quando não há produtores. */
    dados_w = open(
        FIFO_CARREGAMENTO,
        O_WRONLY | O_NONBLOCK | O_CLOEXEC
    );

    if (dados_w == -1)
        goto falha;

    alertas_r = open(
        FIFO_ALERTAS,
        O_RDONLY | O_NONBLOCK | O_CLOEXEC
    );

    if (alertas_r == -1)
        goto falha;

    alertas_w = open(
        FIFO_ALERTAS,
        O_WRONLY | O_NONBLOCK | O_CLOEXEC
    );

    if (alertas_w == -1)
        goto falha;

    if (dados_r >= FD_SETSIZE || alertas_r >= FD_SETSIZE) {
        errno = EMFILE;
        goto falha;
    }

    /* Instalar tratamento de SIGINT e SIGTERM. */
    sa.sa_handler = tratar_sinal;

    if (sigemptyset(&sa.sa_mask) == -1)
        goto falha;

    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, &antigo_int) == -1)
        goto falha;

    sinal_int_instalado = 1;

    if (sigaction(SIGTERM, &sa, &antigo_term) == -1)
        goto falha;

    sinal_term_instalado = 1;

    printf(
        "[WattCore] Gestor iniciado. Fator temporal: %.2f\n",
        fator
    );

    /* Ciclo principal de monitorização. */
    while (!terminar) {

        fd_set leitura;

        /* select() altera o conjunto: reconstruir sempre. */
        FD_ZERO(&leitura);

        FD_SET(dados_r, &leitura);
        FD_SET(alertas_r, &leitura);

        int max_fd = dados_r > alertas_r ? dados_r : alertas_r;

        /* Timeout para verificar periodicamente a flag de sinal. */
        struct timeval espera = {1, 0};

        int prontos = select(
            max_fd + 1,
            &leitura,
            NULL,
            NULL,
            &espera
        );

        if (prontos == -1) {
            if (errno == EINTR)
                continue;

            goto falha;
        }

        if (prontos == 0)
            continue;

        /* FIFO de carregamento. */
        if (FD_ISSET(dados_r, &leitura)) {

            if (ler_fifo(
                &dados_r,
                FIFO_CARREGAMENTO,
                linha_dados,
                sizeof linha_dados,
                &usado_dados,
                0,
                fator,
                &total
            ) == -1)
                goto falha;
        }

        /* FIFO de alertas. */
        if (FD_ISSET(alertas_r, &leitura)) {

            if (ler_fifo(
                &alertas_r,
                FIFO_ALERTAS,
                linha_alertas,
                sizeof linha_alertas,
                &usado_alertas,
                1,
                fator,
                &total
            ) == -1)
                goto falha;
        }
    }

    resultado = EXIT_SUCCESS;

    printf("\n[WattCore] Encerramento solicitado.\n");
    printf("[WattCore] Energia total: %.6f kWh_sim\n", total);
    printf("[WattCore] Energia total: %.9f GWh_sim\n", total / 1000000.0);

    goto limpeza;

falha:
    erro = errno;

    errno = erro;
    perror("[WattCore] Erro no gestor");

    resultado = EXIT_FAILURE;

limpeza:

    /* Restaurar os handlers anteriores. */
    if (sinal_term_instalado &&
        sigaction(SIGTERM, &antigo_term, NULL) == -1) {
        perror("sigaction SIGTERM");
        resultado = EXIT_FAILURE;
    }

    if (sinal_int_instalado &&
        sigaction(SIGINT, &antigo_int, NULL) == -1) {
        perror("sigaction SIGINT");
        resultado = EXIT_FAILURE;
    }

    /* Fechar todos os descritores adquiridos. */
    if (dados_w != -1 && close(dados_w) == -1) {
        perror("close dados_w");
        resultado = EXIT_FAILURE;
    }

    if (alertas_w != -1 && close(alertas_w) == -1) {
        perror("close alertas_w");
        resultado = EXIT_FAILURE;
    }

    if (dados_r != -1 && close(dados_r) == -1) {
        perror("close dados_r");
        resultado = EXIT_FAILURE;
    }

    if (alertas_r != -1 && close(alertas_r) == -1) {
        perror("close alertas_r");
        resultado = EXIT_FAILURE;
    }

    /* Remover exclusivamente os FIFOs criados por esta instância. */
    if (criado_dados && unlink(FIFO_CARREGAMENTO) == -1) {
        perror("unlink FIFO_CARREGAMENTO");
        resultado = EXIT_FAILURE;
    }

    if (criado_alertas && unlink(FIFO_ALERTAS) == -1) {
        perror("unlink FIFO_ALERTAS");
        resultado = EXIT_FAILURE;
    }

    /* Libertar o bloqueio por último. */
    if (lock_fd != -1 && close(lock_fd) == -1) {
        perror("close lock");
        resultado = EXIT_FAILURE;
    }

    return resultado;
}
