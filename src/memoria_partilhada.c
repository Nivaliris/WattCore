#include <errno.h>
#include "memoria_partilhada.h"

MemoriaPartilhada *memoria_criar(size_t n)
{
    /* TODO(I): mmap anónimo partilhado, inicialização e sem_init(pshared=1).
     * Verificar MAP_FAILED; desfazer mmap se sem_init falhar. */
    (void)n;
    errno = ENOSYS;
    return NULL;
}

int memoria_destruir(MemoriaPartilhada *memoria)
{
    /* TODO(I): sem_destroy e munmap após waitpid de todos os filhos. */
    (void)memoria;
    errno = ENOSYS;
    return -1;
}
