#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "common.h"
#include "interface.h"

#define MAX_EVENTOS_VISIVEIS 5

#define ROXO "\033[95m"
#define VERDE "\033[92m"
#define CINZA "\033[90m"
#define RESET "\033[0m"

/* Guarda exclusivamente o estado visual do painel. */
typedef struct {
    int visual;
    double fator;
    double potencia;
    double energia;
    char eventos[MAX_EVENTOS_VISIVEIS][MAX_ALERTA + 16];
    size_t quantidade;
    size_t proximo;
} Interface;

/* O gestor é um único processo: os dados visuais são locais. */
static Interface painel;

/* Atualiza o painel sem criar novas linhas continuamente. */
static void desenhar(void)
{
    printf("\033[H");

    printf(ROXO "WattCore | Gestor de energia"
           RESET "\033[K\n");

    printf("---------------------------------------------\033[K\n");

    printf("Potência atual:     " VERDE "%.2f kW"
           RESET "\033[K\n", painel.potencia);

    printf("Energia acumulada:  %.6f kWh_sim\033[K\n",
           painel.energia);

    printf("Energia em GWh:     %.9f GWh_sim\033[K\n",
           painel.energia / 1000000.0);

    printf("Fator temporal:     x%.2f\033[K\n",
           painel.fator);

    printf("---------------------------------------------\033[K\n");

    printf(ROXO "Últimos eventos" RESET "\033[K\n");

    if (painel.quantidade == 0)
        printf(CINZA "Ainda não existem eventos."
               RESET "\033[K\n");

    /* Lê a fila circular do evento mais antigo
       para o mais recente. */
    size_t inicio =
        (painel.proximo + MAX_EVENTOS_VISIVEIS -
         painel.quantidade) % MAX_EVENTOS_VISIVEIS;

    for (size_t i = 0; i < painel.quantidade; i++) {
        size_t pos =
            (inicio + i) % MAX_EVENTOS_VISIVEIS;

        printf("  %s\033[K\n", painel.eventos[pos]);
    }

    printf("\033[K\n" CINZA "Ctrl+C para encerrar"
           RESET "\033[K\n");

    /* Apaga as linhas que sobraram do desenho anterior. */
    printf("\033[J");

    fflush(stdout);
}

/* Regista eventos numa fila circular de tamanho limitado. */
static void registar_evento(const char *tipo,
                            const char *mensagem)
{
    char *destino = painel.eventos[painel.proximo];
    size_t capacidade = sizeof painel.eventos[0];

    snprintf(destino, capacidade, "[%s] %s",
             tipo, mensagem);

    /* Não interpretar caracteres de controlo
       recebidos pelo FIFO. */
    for (size_t i = 0; destino[i] != '\0'; i++) {
        unsigned char c = (unsigned char)destino[i];

        if (c < 32 || c == 127)
            destino[i] = ' ';
    }

    painel.proximo =
        (painel.proximo + 1) % MAX_EVENTOS_VISIVEIS;

    if (painel.quantidade < MAX_EVENTOS_VISIVEIS)
        painel.quantidade++;
}

/* Deteta se a saída suporta uma interface de terminal. */
void interface_iniciar(double fator)
{
    painel = (Interface){0};
    painel.fator = fator;

    const char *term = getenv("TERM");

    painel.visual =
        isatty(STDOUT_FILENO) &&
        term != NULL &&
        strcmp(term, "dumb") != 0 &&
        getenv("WATTCORE_LOG") == NULL;

    if (painel.visual) {
        printf("\033[2J\033[H\033[?25l");
        desenhar();
    } else {
        printf("[WattCore] Gestor iniciado. "
               "Fator temporal: %.2f\n", fator);

        fflush(stdout);
    }
}

/* Atualiza a potência agregada e redesenha o painel. */
void interface_potencia(double potencia)
{
    painel.potencia = potencia;

    if (painel.visual) {
        desenhar();
    } else {
        printf("[WattCore] Potencia total recebida: "
               "%.2f kW\n", potencia);

        fflush(stdout);
    }
}

/* Atualiza a energia sem imprimir todas as amostras
   quando o modo visual está ativo. */
void interface_energia(double amostra, double total)
{
    painel.energia = total;

    if (!painel.visual) {
        printf("[WattCore] Energia da amostra: "
               "%.6f kWh_sim | Total: %.6f kWh_sim\n",
               amostra, total);

        fflush(stdout);
    }
}

/* Regista um alerta de manutenção. */
void interface_alerta(const char *mensagem)
{
    if (painel.visual) {
        registar_evento("ALERTA", mensagem);
        /* Mostrar cada alerta antes que outro o substitua no histórico. */
        desenhar();
    } else {
        printf("[ALERTA] %s\n", mensagem);
        fflush(stdout);
    }
}

/* Regista avisos sem interferir com a interface. */
void interface_aviso(const char *mensagem)
{
    if (painel.visual) {
        registar_evento("AVISO", mensagem);
        desenhar();
    } else {
        fprintf(stderr, "[WattCore] %s\n", mensagem);
    }
}

/* Restaura as configurações visuais do terminal. */
void interface_encerrar(void)
{
    if (painel.visual) {
        desenhar();

        printf(RESET "\033[?25h");
        fflush(stdout);

        painel.visual = 0;
    }
}
