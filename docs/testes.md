# Validação em Linux

Na raiz do projeto, com o gestor e o simulador parados, executar `make clean && make test`. Os testes são sequenciais porque utilizam os mesmos FIFOs em /tmp. São necessários GCC, Make e Python 3.

## Testes automáticos

| Ficheiro | Verificação | Resultado em Linux |
|---|---|---|
| test_cli.sh | Rejeição de 11 combinações inválidas de argumentos | Passou |
| test_gestor.c | Energia, mensagens inválidas, SIGTERM e remoção dos FIFOs | Passou |
| test_alertas.c | Eleição, exclusão da origem, entrada e saída, evento pendente sem candidato e N=1 durante mais de 512 ciclos | Passou |
| test_simulador.py | Arranque com três postos, amostras válidas e encerramento | Passou |
| test_painel.py | Sete alertas sem tráfego de potência, linhas divididas e agrupadas, 2400 kWh, reposição do cursor e limpeza após SIGINT | Passou |

## Execução conjunta

Em dois terminais do mesmo Linux, iniciar `./gestor_energia --log` e depois `./simulador_postos_carregamento 10`. Consultar os filhos do simulador com `ps --ppid PID_DO_PAI`. Deixar correr até observar entradas e saídas. Terminar o simulador e depois o gestor com Ctrl+C.

Na execução de aproximadamente 72 segundos observaram-se dez filhos e seis pares de avisos de entrada e saída. Ambos os programas terminaram com código zero. O número de eventos varia entre execuções. Estes avisos podem chegar atrasados e não medem a duração exata da suspensão de cada filho.

## Cenários para validação adicional

- Medir diretamente no filho os 45 segundos de manutenção e confirmar a ausência de escritas nesse período.
- Induzir uma falha parcial de fork num ambiente isolado e verificar a recolha dos filhos já criados.
- Saturar os FIFOs e a fila de eventos para verificar o comportamento sob carga prolongada.
- Repetir os testes dentro da imagem Docker após reconstruí-la.
