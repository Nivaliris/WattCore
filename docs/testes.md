# Plano de testes

| Caso | Resultado esperado | Responsável | Estado |
|---|---|---|---|
| Argumentos inválidos | Erro e código de saída não zero | Ambos | Automatizado |
| N=3 | Três filhos e PIDs registados | I | Pendente |
| Falha parcial de fork | Filhos recolhidos e memória libertada | I | Pendente |
| Potência constante por veículo | Amostras regulares com mesmo valor | I | Pendente |
| Manutenção | 45 segundos sem potência | I | Pendente |
| Entrada e saída | Mensagem exata enviada por irmão de menor PID ativo | I | Pendente |
| Origem com menor PID na saída | Origem excluída da eleição | I | Pendente |
| Eventos simultâneos | Sem perdas ou duplicados em execução normal | I | Pendente |
| Sem candidato / N=1 | Política acordada, sem autoalerta | I | Pendente |
| 100 kW, 60s, F=1440 | 2400 kWh | Pedro | Pendente |
| FIFO de alertas sem dados no outro | select continua a receber alertas | Pedro | Pendente |
| Leituras partidas e agregadas | Mensagens reconstruídas corretamente | Pedro | Pendente |
| Ctrl+C e falhas de abertura | Sem FIFOs próprios abandonados | Pedro | Pendente |
| Gestor encerra antes do simulador | EPIPE tratado, sem bloqueio indefinido | Ambos | Pendente |
| Execução completa em Linux | Sem zombies; recursos libertados | Ambos | Pendente |

Para a apresentação, preparar um modo de teste controlado que force manutenção sem reduzir os 45 segundos exigidos. Demonstrar os dois terminais, eleição, energia e limpeza. Registar resultados reais neste ficheiro à medida que os testes forem realizados.
