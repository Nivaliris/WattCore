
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
#include "interface.h"

#define MAX_LINHA_POTENCIA 64
#define TAM_BLOCO 1024
#define FICHEIRO_LOCK "/tmp/wattcore_gestor.lock"

static volatile sig_atomic_t terminar = 0;

typedef struct {
    double potencia;
    size_t amostras;
    struct timespec inicio;
} JanelaPotencia;

/* Trata os sinais de encerramento. */
static void tratar_sinal(int sinal)
{
    (void)sinal;
    terminar = 1;
}

/* Calcula o tempo decorrido entre dois instantes. */
static double tempo_decorrido(struct timespec inicio,
                              struct timespec fim)
{
    return (fim.tv_sec - inicio.tv_sec) +
           (fim.tv_nsec - inicio.tv_nsec) / 1e9;
}

/* Fecha a janela de potência quando termina o intervalo. */
static int fechar_janela(JanelaPotencia *janela)
{
    struct timespec agora;

    // Obtém o instante atual utilizando um relógio monotónico.
    if (clock_gettime(CLOCK_MONOTONIC, &agora) == -1)
        return -1;

    // Verifica se já passou o intervalo definido para a amostra.
    if (tempo_decorrido(janela->inicio, agora) >=
        INTERVALO_AMOSTRA_SEG) {

        interface_potencia(janela->potencia);

        janela->potencia = 0.0;
        janela->amostras = 0;
        janela->inicio = agora;
    }
    return 0;
}

/* Adiciona potência à janela atual. */
static int adicionar_potencia(JanelaPotencia *janela, double potencia)
{
    // Atualiza a janela caso o intervalo anterior já tenha terminado.
    if (fechar_janela(janela) == -1) return -1;

    // Evita que a soma das potências ultrapasse os limites de double.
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

    // Se o caminho já existir, verifica se é um FIFO pertencente ao utilizador.
    if (lstat(caminho, &info) == 0) {
        if (S_ISFIFO(info.st_mode) && info.st_uid == geteuid()) {
            *criado = 1;
            return 0;
        }

        // Impede a utilização de ficheiros ou FIFOs que não pertençam ao utilizador.
        errno = EEXIST;
        return -1;
    }

    // Só permite criar o FIFO se o caminho ainda não existir.
    if (errno != ENOENT)
        return -1;

    if (mkfifo(caminho, 0600) == 0) {
        *criado = 1;
        return 0;
    }

    // Se outro processo tiver criado o FIFO entretanto, volta a verificar o caminho.
    if (errno == EEXIST &&
        lstat(caminho, &info) == 0 &&
        S_ISFIFO(info.st_mode) &&
        info.st_uid == geteuid()) {
        *criado = 1;
        return 0;
    }

    return -1;
}

/* Abre um FIFO sem bloquear. */
static int abrir_fifo(const char *caminho, int *leitura, int *escrita)
{
    *leitura = open(caminho, O_RDONLY | O_NONBLOCK | O_CLOEXEC);

    // Se não conseguir abrir para leitura, interrompe a operação.
    if (*leitura == -1)
        return -1;

    *escrita = open(caminho, O_WRONLY | O_NONBLOCK | O_CLOEXEC);

    // Se falhar a abertura para escrita, fecha o descritor de leitura.
    if (*escrita == -1) {
        int erro = errno;
        if (close(*leitura) == -1) perror("close leitura");
        errno = erro;
        *leitura = -1;
        return -1;
    }

    return 0;
}

/* Processa uma mensagem completa. */
static int processar_linha(char *linha, int alerta, double fator,
                           double *total, JanelaPotencia *janela)
{
    // Se a mensagem for um alerta, apresenta-o sem realizar cálculos de energia.
    if (alerta) {
        if (*linha != '\0') {
            interface_alerta(linha);
        }

        return 0;
    }

    char *fim;
    errno = 0;

    // Converte a mensagem recebida numa potência inteira.
    long potencia = strtol(linha, &fim, 10);

    // Rejeita valores vazios, fora dos limites ou não positivos.
    if (fim == linha || errno == ERANGE ||
        potencia <= 0 || potencia > INT_MAX) {
        interface_aviso("Potencia invalida ignorada.");
        return 0;
    }

    // Permite espaços no final da mensagem.
    while (isspace((unsigned char)*fim))
        fim++;

    // Rejeita qualquer conteúdo adicional depois do valor da potência.
    if (*fim != '\0') {
        interface_aviso("Potencia invalida ignorada.");
        return 0;
    }

    // Calcula a energia correspondente à amostra recebida.
    double energia = energia_amostra(
        (int)potencia,
        INTERVALO_AMOSTRA_SEG,
        fator
    );

    // Ignora resultados inválidos ou que não sejam números finitos.
    if (energia < 0.0 || !isfinite(energia)) {
        interface_aviso("Amostra invalida ignorada.");
        return 0;
    }

    double novo_total = *total + energia;

    // Evita atualizar o total com um resultado inválido.
    if (!isfinite(novo_total)) {
        interface_aviso("Energia invalida ignorada.");
        return 0;
    }

    // Atualiza a potência acumulada na janela atual.
    if (adicionar_potencia(janela, (double)potencia) == -1)
        return -1;

    *total = novo_total;

    interface_energia(energia, *total);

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

        // A quebra de linha indica que foi recebida uma mensagem completa.
        if (dados[i] == '\n') {

            // Descarta a mensagem se ultrapassou o tamanho máximo permitido.
            if (*descartar) {
                interface_aviso("Linha demasiado grande ignorada.");
                *descartar = 0;
                *usado = 0;
                continue;
            }

            // Remove o carácter CR quando a mensagem termina em CRLF.
            if (*usado > 0 && linha[*usado - 1] == '\r')
                (*usado)--;

            linha[*usado] = '\0';

            // Envia a mensagem reconstruída para processamento.
            if (processar_linha(linha, alerta, fator,
                                total, janela) == -1)
                return -1;

            *usado = 0;
        }
        // Continua a ignorar caracteres até encontrar o fim de uma mensagem demasiado grande.
        else if (*descartar) {
            continue;
        }
        // Descarta mensagens que contenham um carácter nulo ou ultrapassem a capacidade do buffer.
        else if (dados[i] == '\0' || *usado + 1 >= capacidade) {
            *descartar = 1;
            *usado = 0;
        }
        else {
            // Guarda o carácter recebido para completar a mensagem.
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

    // Trata erros temporários de leitura sem terminar o gestor.
    if (n == -1) {
        if (errno == EINTR ||
            errno == EAGAIN ||
            errno == EWOULDBLOCK)
            return 0;

        return -1;
    }

    // Trata o fim da leitura e prepara novamente o descritor do FIFO.
    if (n == 0) {
        int novo_fd = open(
            caminho,
            O_RDONLY | O_NONBLOCK | O_CLOEXEC
        );

        if (novo_fd == -1)
            return -1;

        // Só substitui o descritor antigo depois de conseguir abrir o novo.
        if (close(*fd) == -1) {
            int erro = errno;
            if (close(novo_fd) == -1) perror("close novo_fd");
            errno = erro;
            return -1;
        }

        *fd = novo_fd;
        *usado = 0;
        *descartar = 0;

        return 0;
    }

    // Reconstrói e processa as mensagens presentes no bloco recebido.
    return reconstruir_linhas(
        bloco, (size_t)n, linha, capacidade,
        usado, descartar, alerta, fator, total, janela
    );
}

/* Fecha um descritor. */
static void fechar_descritor(int *fd, const char *nome, int *resultado)
{
    // Verifica se o descritor está aberto antes de tentar fechá-lo.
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

    // Valida o fator de simulação antes de iniciar o gestor.
    if (!isfinite(fator) || fator <= 0.0) {
        errno = EINVAL;
        goto falha;
    }

    /* Impede duas instâncias simultâneas. */
    lock_fd = open(FICHEIRO_LOCK,
                   O_CREAT | O_RDWR | O_CLOEXEC, 0600);

    // Termina a inicialização se não conseguir obter o bloqueio exclusivo.
    if (lock_fd == -1 || flock(lock_fd, LOCK_EX | LOCK_NB) == -1)
        goto falha;

    /* Verifica e prepara os FIFOs. */
    // Não permite iniciar o gestor se algum dos FIFOs não for válido.
    if (garantir_fifo(FIFO_CARREGAMENTO, &criado_dados) == -1 ||
        garantir_fifo(FIFO_ALERTAS, &criado_alertas) == -1)
        goto falha;

    // Abre os dois FIFOs e interrompe a inicialização se ocorrer algum erro.
    if (abrir_fifo(FIFO_CARREGAMENTO, &dados_r, &dados_w) == -1 ||
        abrir_fifo(FIFO_ALERTAS, &alertas_r, &alertas_w) == -1)
        goto falha;

    // FD_SET não pode receber descritores superiores ou iguais a FD_SETSIZE.
    if (dados_r >= FD_SETSIZE || alertas_r >= FD_SETSIZE) {
        errno = EMFILE;
        goto falha;
    }

    /* Instala os handlers dos sinais. */
    sa.sa_handler = tratar_sinal;

    // Inicializa a máscara de sinais do handler.
    if (sigemptyset(&sa.sa_mask) == -1)
        goto falha;

    sa.sa_flags = 0;

    // Guarda o tratamento anterior de SIGINT para o restaurar no final.
    if (sigaction(SIGINT, &sa, &antigo_int) == -1)
        goto falha;

    sinal_int_instalado = 1;

    // Guarda também o tratamento anterior de SIGTERM.
    if (sigaction(SIGTERM, &sa, &antigo_term) == -1)
        goto falha;

    sinal_term_instalado = 1;

    // Regista o instante inicial da janela de potência.
    if (clock_gettime(CLOCK_MONOTONIC, &janela.inicio) == -1)
        goto falha;


    interface_iniciar(fator);

    /* Ciclo principal de monitorização. */
    while (!terminar) {

        fd_set leitura;

        FD_ZERO(&leitura);
        FD_SET(dados_r, &leitura);
        FD_SET(alertas_r, &leitura);

        int max_fd = dados_r > alertas_r ? dados_r : alertas_r;

        struct timeval espera = {1, 0};

        // Aguarda até um segundo por atividade em qualquer um dos FIFOs.
        int prontos = select(max_fd + 1, &leitura, NULL, NULL, &espera);

        // Se a chamada for interrompida por um sinal, volta a verificar o ciclo.
        if (prontos == -1) {
            if (errno == EINTR)
                continue;

            goto falha;
        }

        // Atualiza a janela de potência mesmo quando não chegam mensagens.
        if (fechar_janela(&janela) == -1) goto falha;

        // Se nenhum FIFO tiver dados disponíveis, inicia uma nova iteração.
        if (prontos == 0)
            continue;

        // Verifica se o FIFO de carregamento está pronto para leitura.
        if (FD_ISSET(dados_r, &leitura)) {
            if (ler_fifo(
                &dados_r, FIFO_CARREGAMENTO,
                linha_dados, sizeof linha_dados,
                &usado_dados, &descartar_dados,
                0, fator, &total, &janela
            ) == -1)
                goto falha;
        }

        // Verifica se o FIFO de alertas está pronto para leitura.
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
    interface_encerrar();

    printf("\n[WattCore] Encerramento solicitado.\n");
    printf("[WattCore] Energia total: %.6f kWh_sim\n", total);
    printf("[WattCore] Energia total: %.9f GWh_sim\n",
           total / 1000000.0);

    goto limpeza;

falha:
    erro = errno;
    interface_encerrar();
    errno = erro;
    perror("[WattCore] Erro no gestor");

    resultado = EXIT_FAILURE;

limpeza:

    // Restaura o tratamento original de SIGTERM, caso tenha sido instalado.
    if (sinal_term_instalado &&
        sigaction(SIGTERM, &antigo_term, NULL) == -1) {
        perror("sigaction SIGTERM");
        resultado = EXIT_FAILURE;
    }

    // Restaura o tratamento original de SIGINT, caso tenha sido instalado.
    if (sinal_int_instalado &&
        sigaction(SIGINT, &antigo_int, NULL) == -1) {
        perror("sigaction SIGINT");
        resultado = EXIT_FAILURE;
    }

    // Fecha todos os descritores abertos durante a execução.
    fechar_descritor(&dados_w, "close dados_w", &resultado);
    fechar_descritor(&alertas_w, "close alertas_w", &resultado);
    fechar_descritor(&dados_r, "close dados_r", &resultado);
    fechar_descritor(&alertas_r, "close alertas_r", &resultado);

    /* Remove também FIFOs válidos deixados por execuções anteriores. */
    // Só remove os caminhos que foram identificados como FIFOs válidos.
    if (criado_dados && unlink(FIFO_CARREGAMENTO) == -1) {
        perror("unlink FIFO_CARREGAMENTO");
        resultado = EXIT_FAILURE;
    }

    if (criado_alertas && unlink(FIFO_ALERTAS) == -1) {
        perror("unlink FIFO_ALERTAS");
        resultado = EXIT_FAILURE;
    }

    // Fecha o descritor do bloqueio no final da execução.
    fechar_descritor(&lock_fd, "close lock", &resultado);

    return resultado;
}
