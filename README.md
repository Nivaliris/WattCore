# WattCore

Simulador de um parque de carregamento de veículos elétricos em C para Linux. Cada posto é um processo independente. O gestor apresenta a potência agregada, a energia acumulada e os alertas de manutenção num painel de terminal.

**Sistemas Operativos · Engenharia Informática · 2026/2027**
João e Pedro

## Arquitetura

```mermaid
flowchart LR
    P[Simulador] -->|fork| A[Posto 1]
    P -->|fork| B[Posto 2]
    P -->|fork| C[Posto 3 em manutenção]
    A --- M[Memória partilhada e semáforo]
    B --- M
    C --- M
    A --> D[FIFO de potência]
    B --> D
    A -. aviso sobre o posto 3 .-> E[FIFO de alertas]
    D --> G[Gestor de energia]
    E --> G
```

Neste exemplo, o posto 1 tem o menor PID entre os irmãos ativos do posto 3. O gestor usa `select()` para atender os dois canais sem ficar à espera de um em particular.

## Preparar o ambiente

### Linux

Na raiz do projeto, em Ubuntu ou Debian, instala o compilador, o Make e o Python 3 (usado apenas nos testes).

```bash
sudo apt update
sudo apt install build-essential python3
make
make test
```

### Docker em Windows ou macOS

Na raiz do projeto, em PowerShell ou Bash, executa no primeiro terminal:

```sh
docker build -t wattcore-dev .
docker run --name wattcore-dev --rm -it -v "${PWD}:/workspace" wattcore-dev
```

Dentro do contentor, executa `make` e `make test`. Mantém esse terminal aberto. No segundo terminal do computador, entra no mesmo contentor para partilhar os FIFOs em `/tmp`:

```sh
docker exec -it -w /workspace wattcore-dev bash
```

## Executar em dois terminais Linux

**Terminal 1 — gestor.** Inicia o gestor primeiro e aguarda pelo painel.

```bash
./gestor_energia 1440
```

**Terminal 2 — simulador.** O exemplo cria três processos filhos.

```bash
./simulador_postos_carregamento 3
```

O simulador pode ficar silencioso. Acompanha os valores no primeiro terminal. Para terminar, usa Ctrl+C no simulador e depois no gestor. O gestor apresenta o total final e remove os dois FIFOs.

| Opção | Comportamento |
|---|---|
| `./gestor_energia [--log] [fator]` | Fator positivo e finito, por omissão 1440. Um minuto real equivale a 24 horas simuladas com esse fator. |
| `./gestor_energia --log 1440` | Imprime cada amostra e alerta. Para guardar o histórico, acrescenta `> wattcore.log 2>&1`. Usa apenas um gestor de cada vez. |
| `./simulador_postos_carregamento N` | Aceita 1 a 128 postos. Usa pelo menos dois para observar alertas entre irmãos. |

O painel mostra os cinco eventos mais recentes. A potência corresponde à soma das amostras recebidas na última janela de aproximadamente um segundo. Cada amostra representa um segundo real. A manutenção dura 45 segundos reais, independentemente do fator.

## Código e testes

| Módulo em `src/` | Responsabilidade |
|---|---|
| `simulador_postos_carregamento.c`, `simulador.c` | Argumentos, criação e recolha dos filhos |
| `posto.c`, `memoria_partilhada.c`, `alertas.c` | Carregamentos, sincronização e eleição do emissor |
| `gestor_energia.c`, `gestor.c`, `energia.c` | Argumentos, FIFOs, monitorização e cálculo da energia |
| `interface.c` | Painel ANSI e modo de registo textual |

Os cabeçalhos estão em `include/`. Consulta as [decisões técnicas](docs/decisoes_tecnicas.md) e os [testes e resultados](docs/testes.md).

Executa `make test` com os dois programas parados, pois os testes utilizam os mesmos FIFOs. Usa `make clean` para remover os binários e a pasta de compilação.
