# WattCore

Electric vehicle charging station simulation and monitoring system, developed in C using inter-process communication and synchronization mechanisms.

**Sistemas Operativos · Engenharia Informática · 2026/2027**  
Autores: **I e Pedro**

> Estado: esqueleto inicial. Compila e valida argumentos, mas os mecanismos IPC e a simulação ainda não estão implementados. Os executáveis devolvem erro explícito ao chegar aos módulos pendentes.

## Objetivo

Simular N postos de carregamento elétrico, cada um num processo filho, e monitorizar potência, energia simulada e alertas de manutenção num processo gestor independente.

## Arquitetura

```mermaid
flowchart BT
    P[Simulador: processo pai] --> S[Memória partilhada + semáforo]
    S --- A[Posto 1 ativo]
    S --- B[Posto 2 ativo]
    S --- C[Posto 3 manutenção]
    A --> D[FIFO carregamento]
    B --> D
    A -. alerta sobre posto 3 .-> E[FIFO alertas]
    D --> G[Gestor de energia]
    E --> G
```

O gestor é iniciado primeiro. O simulador cria N filhos com `fork()` e aguarda com `waitpid()`. Os filhos partilham estados e eventos; apenas o irmão ativo elegível com menor PID reporta cada mudança de manutenção. A manutenção dura 45 segundos reais, conforme o enunciado.

## Requisitos

- Linux (Ubuntu ou Debian); GCC, GNU Make e Git.
- C11 e APIs POSIX. Não é necessário servidor ou base de dados.

```bash
sudo apt update
sudo apt install build-essential git
make
make test
```

### macOS ou Windows: ambiente Linux com Docker (opcional)

Com Docker instalado, executar na raiz do repositório:

```bash
docker build -t wattcore-dev .
docker run --name wattcore-dev --rm -it -v "$PWD:/workspace" wattcore-dev
```

Dentro do contentor, executar `make` e `make test`. Para abrir outro terminal no **mesmo contentor**:

```bash
docker exec -it wattcore-dev bash
```

Os dois processos precisam de partilhar o mesmo `/tmp`. Não criar um contentor separado para cada executável. Em Windows, também é possível utilizar WSL2 com Ubuntu; em macOS, uma VM Ubuntu é outra opção.

## Execução prevista

Após implementar os módulos TODO, iniciar em dois terminais do mesmo Linux:

```bash
# Terminal 1 — gestor (fator opcional, padrão 1440)
./gestor_energia 1440
```

```bash
# Terminal 2 — simulador com três postos
./simulador_postos_carregamento 3
```

Encerrar primeiro o simulador e depois o gestor com Ctrl+C. O gestor deve remover `/tmp/pipe_carregamento` e `/tmp/pipe_alertas` ao encerrar normalmente. Não executar duas instâncias do gestor em simultâneo.

## Organização

| Módulo | Responsável | Função |
|---|---|---|
| `simulador_postos_carregamento.c`, `simulador.c` | I | Validação, processos e encerramento |
| `posto.c` | I | Ciclo, potência, manutenção |
| `memoria_partilhada.c` | I | Memória e sincronização |
| `alertas.c` | I | Eventos e eleição por PID |
| `gestor_energia.c`, `gestor.c` | Pedro | FIFOs, select, leitura e limpeza |
| `energia.c` | Pedro | Conversão e acumulação de energia |
| `common.h` | Ambos | Contrato IPC |
| `Makefile`, CI e README | Pedro | Compilação e documentação de utilização |
| `docs/`, `tests/` | Ambos | Decisões técnicas, testes e integração |

## Desenvolvimento

Criar branches `feat/simulador` (I) e `feat/gestor` (Pedro) a partir de `main`. Integrar por pull requests pequenas. Acordar alterações ao contrato IPC antes de modificar `common.h`. Documentar o motivo das decisões, as pré-condições de sincronização e os erros tratados.

## Testes

`make test` executa atualmente apenas testes de argumentos inválidos. Os testes funcionais estão planeados em [docs/testes.md](docs/testes.md). Consultar [docs/decisoes_tecnicas.md](docs/decisoes_tecnicas.md) antes de implementar os módulos.

## Limpeza

`make clean` remove apenas os artefactos de compilação. A limpeza de recursos IPC é responsabilidade dos processos que os criaram.
