#ifndef WATTCORE_COMMON_H
#define WATTCORE_COMMON_H

/* Contrato IPC acordado por Íris e Pedro. Não alterar unilateralmente. */
#define FIFO_CARREGAMENTO "/tmp/pipe_carregamento"
#define FIFO_ALERTAS "/tmp/pipe_alertas"
#define INTERVALO_AMOSTRA_SEG 1
#define MANUTENCAO_SEG 45
#define FATOR_TEMPO_PADRAO 1440.0
#define MAX_POSTOS 128
#define MAX_ALERTA 256

/* Protocolo: potência como inteiro decimal terminado por '\n'; alertas também
 * delimitados por '\n'. Cada mensagem deve caber numa escrita <= PIPE_BUF.
 * O leitor deve reconstruir linhas, pois read() não preserva mensagens. */
#endif
