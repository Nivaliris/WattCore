#include <errno.h>
#include "posto.h"

int posto_executar(MemoriaPartilhada *memoria, size_t indice)
{
    /* TODO(I): abrir FIFOs; semente aleatória independente por filho.
     * TODO(I): escolher potência e duração; publicar amostras regulares.
     * TODO(I): processar alertas de irmãos durante o estado ativo.
     * TODO(I): manutenção aleatória: registar entrada, sleep(45), registar saída.
     * Não enviar potência nem manter mutex adquirido durante manutenção.
     * TODO(I): tratar sinais, SIGPIPE e fechar descritores. */
    (void)memoria; (void)indice;
    errno = ENOSYS;
    return -1;
}
