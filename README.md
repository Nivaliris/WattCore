# WattCore

Electric vehicle charging station simulation and monitoring system, developed in C using inter-process communication and synchronization mechanisms.

**Sistemas Operativos · Engenharia Informática · 2026/2027**  
Autores: **I e Pedro**

> Estado: Projeto concluído. Os módulos previstos estão implementados, incluindo a comunicação IPC, a simulação dos postos de carregamento, a monitorização da potência e energia, a gestão de alertas e a limpeza dos recursos utilizados.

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

## Compilação e execução

Na raiz do repositório, executar:

```bash
make
```

### Iniciar o WattCore

O sistema utiliza dois processos independentes, que devem ser executados no mesmo ambiente Linux.

**Terminal 1 — Gestor de energia**

```bash
./gestor_energia 1440
```

O argumento `1440` corresponde ao fator de tempo utilizado no cálculo da energia simulada. É opcional e, quando omitido, assume o valor padrão.

**Terminal 2 — Simulador**

```bash
./simulador_postos_carregamento 3
```

O argumento `3` indica o número de postos de carregamento a simular.

### Encerramento

Para terminar a simulação:

1. Encerrar o simulador.
2. Encerrar o gestor com `Ctrl+C`.

O gestor trata da limpeza dos FIFOs utilizados, incluindo a recuperação de FIFOs antigos de execuções anteriores.

Não executar duas instâncias do gestor em simultâneo.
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

Para executar os testes automatizados do projeto:

```bash
make test
```

Os testes abrangem a validação de argumentos, o cálculo de energia e o funcionamento do gestor.
Os testes funcionais estão planeados em [docs/testes.md](docs/testes.md). Consultar [docs/decisoes_tecnicas.md](docs/decisoes_tecnicas.md) antes de implementar os módulos.

## Limpeza

Para remover os artefactos de compilação:

```bash
make clean
```

Os recursos IPC são geridos pelos processos responsáveis pela sua criação. O gestor assegura a limpeza dos FIFOs, incluindo os que possam ter ficado de execuções anteriores.