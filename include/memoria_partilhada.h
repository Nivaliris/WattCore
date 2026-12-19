#ifndef WATTCORE_MEMORIA_PARTILHADA_H
#define WATTCORE_MEMORIA_PARTILHADA_H
#include <sys/types.h>
#include <semaphore.h>
#include <stddef.h>
#include "common.h"

typedef enum { POSTO_PENDENTE, POSTO_ATIVO, POSTO_MANUTENCAO, POSTO_TERMINADO } EstadoPosto;
typedef struct { pid_t pid; EstadoPosto estado; } Posto;
typedef enum { ALERTA_ENTRADA, ALERTA_SAIDA } TipoAlerta;
typedef struct { pid_t origem; TipoAlerta tipo; } EventoAlerta;
#define MAX_EVENTOS (MAX_POSTOS * 4)
typedef struct {
    sem_t mutex;
    size_t n;
    Posto postos[MAX_POSTOS];
    EventoAlerta eventos[MAX_EVENTOS];
    size_t inicio, quantidade;
} MemoriaPartilhada;

/** Íris: criar mmap MAP_SHARED antes de fork e sem_init com pshared=1. */
MemoriaPartilhada *memoria_criar(size_t n);
/** Íris: destruir apenas no pai depois de recolher todos os filhos. */
int memoria_destruir(MemoriaPartilhada *memoria);
#endif
