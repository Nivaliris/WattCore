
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
#include <time.h>

#include "common.h"
#include "gestor.h"
#include "energia.h"

#define MAX_LINHA_POTENCIA 64
#define TAM_BLOCO 1024
#define FICHEIRO_LOCK "/tmp/wattcore_gestor.lock"

static volatile sig_atomic_t terminar = 0;

typedef struct {
    double potencia;
    size_t amostras;
    struct timespec inicio;
    int iniciado;
} JanelaPotencia;

/* Trata os sinais de encerramento. */
static void tratar_sinal(int sinal)
{
    (void)sinal;
    terminar = 1;
}

/* Calcula o tempo decorrido. */
static double tempo_decorrido(struct timespec inicio,
                              struct timespec fim)
{
    return (fim.tv_sec - inicio.tv_sec) +
           (fim.tv_nsec - inicio.tv_nsec) / 1e9;
}

/* Fecha a janela de potência quando termina o intervalo. */
static void fechar_janela(JanelaPotencia *janela)
{
    struct timespec agora;

    if (!janela->iniciado ||
        clock_gettime(CLOCK_MONOTONIC, &agora) == -1)
        return;

    if (tempo_decorrido(janela->inicio, agora) >=
        INTERVALO_AMOSTRA_SEG) {

        if (janela->amostras > 0) {
            printf("[WattCore] Potencia total recebida: %.2f kW\n",
                   janela->potencia);
            fflush(stdout);
        }

        janela->potencia = 0.0;
        janela->amostras = 0;
        janela->iniciado = 0;
    }
}

/* Adiciona potência à janela atual. */
static int adicionar_potencia(JanelaPotencia *janela, double potencia)
{
    struct timespec agora;

    if (clock_gettime(CLOCK_MONOTONIC, &agora) == -1)
        return -1;

    fechar_janela(janela);

    if (!janela->iniciado) {
        janela->inicio = agora;
        janela->iniciado = 1;
    }

    if (!isfinite(janela->potencia + potencia)) {
        errno = ERANGE;
        return -1;
    }

    janela->potencia += potencia;
    janela->amostras++;

    return 0;
}

/* Verifica se o caminho existe e se é um FIFO.
   Cria o FIFO apenas quando ainda não existe. */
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

    if (errno == EEXIST &&
        lstat(caminho, &info) == 0 &&
        S_ISFIFO(info.st_mode))
        return 0;

    return -1;
}

/* Abre um FIFO sem bloquear. */
static int abrir_fifo(const char *caminho, int *leitura, int *escrita)
{
    *leitura = open(caminho, O_RDONLY | O_NONBLOCK | O_CLOEXEC);

    if (*leitura == -1)
        return -1;

    *escrita = open(caminho, O_WRONLY | O_NONBLOCK | O_CLOEXEC);

    if (*escrita == -1) {
        close(*leitura);
        *leitura = -1;
        return -1;
    }

    return 0;
}

/* Processa uma mensagem completa. */
static int processar_linha(char *linha, int alerta, double fator,
                           double *total, JanelaPotencia *janela)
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
        fprintf(stderr, "[WattCore] Potencia invalida ignorada.\n");
        return 0;
    }

    while (isspace((unsigned char)*fim))
        fim++;

    if (*fim != '\0') {
        fprintf(stderr, "[WattCore] Potencia invalida ignorada.\n");
        return 0;
    }

    double energia = energia_amostra(
        (int)potencia,
        INTERVALO_AMOSTRA_SEG,
        fator
    );

    if (energia < 0.0 || !isfinite(energia)) {
        fprintf(stderr, "[WattCore] Amostra invalida ignorada.\n");
        return 0;
    }

    double novo_total = *total + energia;

    if (!isfinite(novo_total)) {
        fprintf(stderr, "[WattCore] Energia invalida ignorada.\n");
        return 0;
    }

    if (adicionar_potencia(janela, (double)potencia) == -1)
        return -1;

    *total = novo_total;

    printf("[WattCore] Energia da amostra: %.6f kWh_sim | "
           "Total: %.6f kWh_sim\n", energia, *total);

    fflush(stdout);

    return 0;
}

/* Reconstrói mensagens completas a partir dos blocos recebidos. */
static int reconstruir_linhas(
    const char *dados,
    size_t quantidade,
    char *linha,
    size_t capacidade,
    size_t *usado,
    int *descartar,
    int alerta,
    double fator,
    double *total,
    JanelaPotencia *janela
)
{
    for (size_t i = 0; i < quantidade; i++) {

        if (dados[i] == '\n') {

            if (*descartar) {
                fprintf(stderr, "[WattCore] Linha demasiado grande ignorada.\n");
                *descartar = 0;
                *usado = 0;
                continue;
            }

            if (*usado > 0 && linha[*usado - 1] == '\r')
                (*usado)--;

            linha[*usado] = '\0';

            if (processar_linha(linha, alerta, fator,
                                total, janela) == -1)
                return -1;

            *usado = 0;
        }
        else if (*descartar) {
            continue;
        }
        else if (dados[i] == '\0' || *usado + 1 >= capacidade) {
            *descartar = 1;
            *usado = 0;
        }
        else {
            linha[*usado] = dados[i];
            (*usado)++;
        }
    }

    return 0;
}

/* Lê um bloco de um FIFO. */
static int ler_fifo(
    int *fd,
    const char *caminho,
    char *linha,
    size_t capacidade,
    size_t *usado,
    int *descartar,
    int alerta,
    double fator,
    double *total,
    JanelaPotencia *janela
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
        *descartar = 0;

        return 0;
    }

    return reconstruir_linhas(
        bloco, (size_t)n, linha, capacidade,
        usado, descartar, alerta, fator, total, janela
    );
}

/* Fecha um descritor. */
static void fechar_descritor(int *fd, const char *nome, int *resultado)
{
    if (*fd != -1) {
        if (close(*fd) == -1) {
            perror(nome);
            *resultado = EXIT_FAILURE;
        }

        *fd = -1;
    }
}

/* Função principal do gestor. */
int gestor_executar(double fator)
{
    int lock_fd = -1;

    int dados_r = -1, dados_w = -1;
    int alertas_r = -1, alertas_w = -1;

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

    JanelaPotencia janela = {0};

    char linha_dados[MAX_LINHA_POTENCIA] = {0};
    char linha_alertas[MAX_ALERTA] = {0};

    size_t usado_dados = 0;
    size_t usado_alertas = 0;

    int descartar_dados = 0;
    int descartar_alertas = 0;

    terminar = 0;

    if (!isfinite(fator) || fator <= 0.0) {
        errno = EINVAL;
        goto falha;
    }

    /* Impede duas instâncias simultâneas. */
    lock_fd = open(FICHEIRO_LOCK,
                   O_CREAT | O_RDWR | O_CLOEXEC, 0600);

    if (lock_fd == -1 || flock(lock_fd, LOCK_EX | LOCK_NB) == -1)
        goto falha;

    /* Verifica e prepara os FIFOs. */
    if (garantir_fifo(FIFO_CARREGAMENTO, &criado_dados) == -1 ||
        garantir_fifo(FIFO_ALERTAS, &criado_alertas) == -1)
        goto falha;

    if (abrir_fifo(FIFO_CARREGAMENTO, &dados_r, &dados_w) == -1 ||
        abrir_fifo(FIFO_ALERTAS, &alertas_r, &alertas_w) == -1)
        goto falha;

    if (dados_r >= FD_SETSIZE || alertas_r >= FD_SETSIZE) {
        errno = EMFILE;
        goto falha;
    }

    /* Instala os handlers dos sinais. */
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

    printf("[WattCore] Gestor iniciado. Fator temporal: %.2f\n", fator);

    /* Ciclo principal de monitorização. */
    while (!terminar) {

        fd_set leitura;

        FD_ZERO(&leitura);
        FD_SET(dados_r, &leitura);
        FD_SET(alertas_r, &leitura);

        int max_fd = dados_r > alertas_r ? dados_r : alertas_r;

        struct timeval espera = {1, 0};

        int prontos = select(max_fd + 1, &leitura, NULL, NULL, &espera);

        if (prontos == -1) {
            if (errno == EINTR)
                continue;

            goto falha;
        }

        fechar_janela(&janela);

        if (prontos == 0)
            continue;

        if (FD_ISSET(dados_r, &leitura)) {
            if (ler_fifo(
                &dados_r, FIFO_CARREGAMENTO,
                linha_dados, sizeof linha_dados,
                &usado_dados, &descartar_dados,
                0, fator, &total, &janela
            ) == -1)
                goto falha;
        }

        if (FD_ISSET(alertas_r, &leitura)) {
            if (ler_fifo(
                &alertas_r, FIFO_ALERTAS,
                linha_alertas, sizeof linha_alertas,
                &usado_alertas, &descartar_alertas,
                1, fator, &total, &janela
            ) == -1)
                goto falha;
        }
    }

    resultado = EXIT_SUCCESS;

    printf("\n[WattCore] Encerramento solicitado.\n");
    printf("[WattCore] Energia total: %.6f kWh_sim\n", total);
    printf("[WattCore] Energia total: %.9f GWh_sim\n",
           total / 1000000.0);

    goto limpeza;

falha:
    erro = errno;
    errno = erro;
    perror("[WattCore] Erro no gestor");

    resultado = EXIT_FAILURE;

limpeza:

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

    fechar_descritor(&dados_w, "close dados_w", &resultado);
    fechar_descritor(&alertas_w, "close alertas_w", &resultado);
    fechar_descritor(&dados_r, "close dados_r", &resultado);
    fechar_descritor(&alertas_r, "close alertas_r", &resultado);

    /* Remove apenas os FIFOs criados nesta execução. */
    if (criado_dados && unlink(FIFO_CARREGAMENTO) == -1) {
        perror("unlink FIFO_CARREGAMENTO");
        resultado = EXIT_FAILURE;
    }

    if (criado_alertas && unlink(FIFO_ALERTAS) == -1) {
        perror("unlink FIFO_ALERTAS");
        resultado = EXIT_FAILURE;
    }

    fechar_descritor(&lock_fd, "close lock", &resultado);

    return resultado;
}

/*#ifdef TEST_GESTOR

#include <assert.h>

/* Testa o cálculo de energia. #1#
static void testar_energia(void)
{
    errno = 0;

    double energia = energia_amostra(100, 60.0, 1440.0);

    assert(fabs(energia - 2400.0) < 0.000001);

    errno = 0;

    energia = energia_amostra(0, 60.0, 1440.0);

    assert(energia == -1.0);
    assert(errno == EINVAL);

    printf("[TESTE] Calculo de energia: OK\n");
}

/* Testa o processamento de mensagens do gestor. #1#
static void testar_gestor(void)
{
    double total = 0.0;
    JanelaPotencia janela = {0};

    char primeira[] = "100";
    char segunda[] = "200";
    char invalida[] = "abc";

    assert(processar_linha(
        primeira, 0, 1440.0, &total, &janela
    ) == 0);

    assert(processar_linha(
        segunda, 0, 1440.0, &total, &janela
    ) == 0);

    assert(fabs(janela.potencia - 300.0) < 0.000001);

    double total_anterior = total;

    assert(processar_linha(
        invalida, 0, 1440.0, &total, &janela
    ) == 0);

    assert(total == total_anterior);

    printf("[TESTE] Gestor: OK\n");
}

int main(void)
{
    testar_energia();
    testar_gestor();

    printf("\nTodos os testes passaram.\n");

    return EXIT_SUCCESS;
}

#endif*/
