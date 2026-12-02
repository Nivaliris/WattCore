# Decisões técnicas — WattCore

## Contrato inicial (ambos)

- FIFO de potência: inteiro decimal positivo seguido de newline, sem PID; FIFO de alertas: texto seguido de newline. Formato textual proposto, não obrigatório no enunciado.
- Cada mensagem numa única escrita com comprimento <= PIPE_BUF. Tratar leituras parciais e múltiplas linhas por read(). Verificar erros, EINTR, EAGAIN e EPIPE.
- Amostra regular de 1 segundo real; fator F em horas simuladas por hora real (1440 = 24 horas simuladas por minuto real). Manutenção: sleep(45), independente de F.
- Limite inicial N=128 por simplicidade, não imposto pelo docente. Potências, duração e probabilidade de manutenção devem ser definidas em conjunto.

## I — processos e sincronização

Criar mmap MAP_SHARED | MAP_ANONYMOUS e sem_init(pshared=1) antes de fork. Registar todos os PIDs antes de libertar a barreira inicial. Acesso a estado/eventos protegido pelo semáforo; nunca dormir ou efetuar I/O bloqueante com o mutex adquirido. A fila não deve perder eventos em simultâneo. Definir reserva e confirmação de envio sem duplicação em execução normal; em falhas abruptas não prometer entrega exatamente uma vez sem protocolo adicional.

O eleito é o menor PID ativo diferente da origem, inclusive na saída de manutenção. Reavaliar a eleição se o estado mudar. Sem irmão ativo, conservar evento e discutir com docente se deve ser adiado ou se deve impedir manutenção sem candidato. N=1 é aceite inicialmente, mas não permite alertas por irmãos; esclarecer com docente. Não enviar alertas pelo pai nem pelo próprio posto. Definir comportamento de fila cheia sem bloquear a recuperação de postos em manutenção.

No encerramento, sinalizar filhos, recolher com waitpid (incluindo falha parcial de fork) e só depois destruir semáforo e memória. Sinais devem apenas alterar flags sig_atomic_t; limpeza no fluxo normal. Tratar interrupção de sleep e SIGPIPE.

## Pedro — I/O e energia

Criar FIFOs com permissões restritas; verificar EEXIST e tipo do caminho, sem remover ficheiros arbitrários. Definir política para FIFOs antigos e impedir duas instâncias. Abrir sem bloquear num único canal; select com fd_set reconstruído a cada iteração. Tratar EOF sem busy loop (por exemplo, descritor de escrita auxiliar, documentando a escolha). Fechar todos os descritores e remover apenas FIFOs próprios, incluindo falhas de inicialização parcial.

Energia de cada amostra: P(kW) × duração real(s)/3600 × F. Acumular em double (kWh); GWh = kWh / 1e6. Exemplo: 100 kW durante 60 segundos com F=1440 resulta em 2400 kWh. Usar CLOCK_MONOTONIC para janelas de medição; não somar potências indefinidamente como se fossem energia.

**Limitação do enunciado:** mensagens com apenas potência não identificam postos nem fronteiras de intervalos. Proposta: somar amostras para energia e apresentar potência agregada por janela comum, explicitamente estimada. Atrasos e amostras finais incompletas podem afetar a estimativa. Confirmar com professor se permite identificação por PID ou protocolo de rondas. Não alterar formato sem acordo. Definir também como comunicar o fator ao simulador para converter duração simulada de carregamento em tempo real (por exemplo, argumento opcional ou variável de ambiente comum, sujeito a acordo).

## Documentação

Usar comentários Doxygen para APIs e comentários junto de secções críticas explicando invariantes, ownership de recursos e tratamento de erros. Verificar retornos de chamadas ao sistema. Não comentar cada linha trivial.
