#include <errno.h>
#include <sys/mman.h>
#include "memoria_partilhada.h"

/* O mapeamento é herdado pelos filhos; o semáforo é interprocessos. */
MemoriaPartilhada *memoria_criar(size_t n)
{
    if (!n || n > MAX_POSTOS) { errno = EINVAL; return NULL; }
    MemoriaPartilhada *m = mmap(NULL, sizeof *m, PROT_READ | PROT_WRITE,
                               MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) return NULL;
    m->n = n;
    if (sem_init(&m->mutex, 1, 1) == -1) {
        int erro = errno;
        if (munmap(m, sizeof *m) == -1) return NULL;
        errno = erro;
        return NULL;
    }
    return m;
}

/* Só o pai liberta os recursos, depois de recolher todos os filhos. */
int memoria_destruir(MemoriaPartilhada *m)
{
    if (sem_destroy(&m->mutex) == -1) return -1;
    return munmap(m, sizeof *m);
}
