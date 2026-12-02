#ifndef WATTCORE_ALERTAS_H
#define WATTCORE_ALERTAS_H
#include "memoria_partilhada.h"
/** I: chamar com mutex adquirido; excluir origem e postos não ativos. */
pid_t alerta_eleger(const MemoriaPartilhada *memoria, pid_t origem);
/** I: registar evento e alterar estado na mesma secção crítica. */
int alerta_registar(MemoriaPartilhada *memoria, size_t indice, TipoAlerta tipo);
/** I: enviar apenas se o processo atual for o irmão eleito. */
int alertas_processar(MemoriaPartilhada *memoria, int fd_alertas);
#endif
