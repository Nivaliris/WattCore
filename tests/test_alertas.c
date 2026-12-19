#include <assert.h>
#include <string.h>
#include <unistd.h>
#include "alertas.h"
int main(void)
{
    MemoriaPartilhada *m = memoria_criar(3);
    assert(m);
    m->postos[0] = (Posto){getpid(), POSTO_ATIVO};
    m->postos[1] = (Posto){getpid()+1, POSTO_ATIVO};
    m->postos[2] = (Posto){getpid()+2, POSTO_ATIVO};
    int fd[2]; assert(pipe(fd)==0);
    assert(alerta_registar(m,2,ALERTA_ENTRADA)==0);
    assert(m->postos[2].estado==POSTO_MANUTENCAO);
    assert(alerta_eleger(m,m->postos[2].pid)==getpid());
    assert(alertas_processar(m,fd[1])==0 && m->quantidade==0);
    char buf[256]={0}; assert(read(fd[0],buf,sizeof buf-1)>0);
    assert(strstr(buf,"entrou em manutenção."));
    assert(alerta_registar(m,2,ALERTA_SAIDA)==0);
    assert(alertas_processar(m,fd[1])==0 && m->quantidade==0);
    memset(buf,0,sizeof buf); assert(read(fd[0],buf,sizeof buf-1)>0);
    assert(strstr(buf,"terminou a manutenção."));
    assert(alerta_eleger(m,getpid())==getpid()+1);
    /* Sem irmão ativo, o evento aguarda. Quando um irmão regressa,
     * apenas esse processo pode enviar o alerta pendente. */
    m->postos[0].estado = POSTO_MANUTENCAO;
    m->postos[1].estado = POSTO_MANUTENCAO;
    assert(alerta_registar(m, 2, ALERTA_ENTRADA) == 0);
    assert(alerta_eleger(m, m->postos[2].pid) == -1);
    assert(alertas_processar(m, fd[1]) == 0 && m->quantidade == 1);
    m->postos[0].estado = POSTO_ATIVO;
    assert(alertas_processar(m, fd[1]) == 0 && m->quantidade == 0);

    assert(close(fd[0])==0 && close(fd[1])==0);
    assert(memoria_destruir(m)==0);
    /* N=1 nunca terá um irmão, mesmo após muitas manutenções. */
    m = memoria_criar(1);
    assert(m);
    m->postos[0] = (Posto){getpid(), POSTO_ATIVO};
    for (int i = 0; i <= MAX_EVENTOS; i++) {
        assert(alerta_registar(m, 0, ALERTA_ENTRADA) == 0);
        assert(m->postos[0].estado == POSTO_MANUTENCAO);
        assert(alerta_registar(m, 0, ALERTA_SAIDA) == 0);
        assert(m->postos[0].estado == POSTO_ATIVO && m->quantidade == 0);
    }
    assert(memoria_destruir(m) == 0);
    return 0;
}
