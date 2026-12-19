# Decisões técnicas do WattCore

## Processos e memória

O simulador valida N entre 1 e 128. O limite mantém previsível o tamanho das tabelas e da fila. Antes de criar os filhos com `fork()`, o pai reserva a memória com `mmap(MAP_SHARED | MAP_ANONYMOUS)` e inicializa o semáforo com `pshared=1`. Assim, todos os filhos veem os mesmos PIDs, estados e eventos.

Um pipe anónimo serve de barreira. Cada filho fecha a extremidade de escrita e aguarda EOF. O pai só fecha a sua extremidade depois de registar os PIDs. Cada posto passa de pendente a ativo após abrir os dois FIFOs.

## Potência e tempo

Cada filho escolhe uma potência de 7, 11, 22, 50, 100 ou 150 kW e mantém-na durante 5 a 15 amostras, com um segundo real entre envios. No fim de cada carregamento, a probabilidade de entrar em manutenção é de aproximadamente 1/3. O posto suspende os envios durante 45 segundos reais e retoma o tempo restante se o sono for interrompido, exceto no encerramento.

O fator F representa horas simuladas por hora real. O gestor soma, por amostra, `P × (1 / 3600) × F` kWh simulados. A 100 kW, 60 amostras e F=1440 resultam em 2400 kWh ou 0,0024 GWh. O fator altera a energia atribuída a cada amostra. Os intervalos reais de envio e manutenção mantêm-se fixos.

O FIFO transporta inteiros sem PID. O gestor estima a potência somando as amostras recebidas em janelas de aproximadamente um segundo medidas com `CLOCK_MONOTONIC`. Atrasos de escalonamento podem deslocar amostras entre janelas. A energia é contabilizada por mensagem válida, independentemente da janela.

## Alertas

O semáforo protege a alteração de estado e a inserção do evento na mesma secção crítica. Cada posto ativo verifica a fila antes de enviar potência. O irmão ativo com menor PID, excluindo sempre a origem, envia o aviso. A eleição é refeita no momento do envio. Uma escrita curta e não bloqueante dentro da secção crítica evita que dois irmãos enviem o mesmo evento.

- Se todos os irmãos estiverem indisponíveis, o evento aguarda. Outros eventos elegíveis podem avançar. A hora de receção do alerta pode diferir da hora da transição.
- Com N=1, o estado muda normalmente. Não há irmão possível, pelo que o posto não cria eventos nem envia avisos sobre si próprio.
- A fila suporta 512 eventos. Se esgotar, a operação falha com `ENOSPC` e o simulador encerra. Uma falha abrupta de um processo não garante entrega de todos os avisos.

## Comunicação e terminal

O gestor usa `flock()` para impedir dois gestores simultâneos. Cria ou reutiliza FIFOs do próprio utilizador em `/tmp/pipe_carregamento` e `/tmp/pipe_alertas`. Mantém descritores auxiliares de escrita para evitar EOF contínuo quando não há postos ligados. O ciclo com `select()` atende ambos os canais e atualiza o painel mesmo em períodos sem dados.

As mensagens terminam em nova linha e cabem numa escrita atómica de tamanho inferior a PIPE_BUF. O leitor mantém um buffer por canal para reconstruir linhas fragmentadas e separar mensagens agrupadas. Se o FIFO de dados encher, o posto espera por espaço com `poll()` fora do semáforo. Se o FIFO de alertas encher, o aviso mantém-se na fila.

O painel redesenha a potência e a energia ao fechar cada janela. Cada alerta é apresentado imediatamente, com histórico dos últimos cinco eventos. O modo `--log` e a saída redirecionada permitem consultar todas as mensagens.

## Encerramento

Os handlers alteram apenas flags de tipo `sig_atomic_t`. O pai bloqueia sinais durante o arranque e espera com `sigsuspend()`. Ao terminar, ou se um filho sair, sinaliza os restantes e usa `waitpid()` antes de destruir o semáforo e libertar a memória. O gestor restaura o cursor, fecha os descritores e remove os FIFOs com `unlink()`. O ficheiro de bloqueio pode permanecer em /tmp. O fecho do descritor liberta o bloqueio.
