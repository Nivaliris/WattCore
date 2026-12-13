"""Teste de integração Linux. Executar na raiz após make.
Usa os FIFOs reais: não executar em paralelo com o gestor.
"""
import os
import subprocess
import time
from pathlib import Path

paths = [Path('/tmp/pipe_carregamento'), Path('/tmp/pipe_alertas')]
created, fds = [], []
p = None
try:
    for path in paths:
        os.mkfifo(path, 0o600)
        created.append(path)
        fds.append(os.open(path, os.O_RDWR | os.O_NONBLOCK))
    p = subprocess.Popen(['./simulador_postos_carregamento', '3'])
    time.sleep(3)
    dados = os.read(fds[0], 4096).decode().splitlines()
    assert len(dados) >= 6 and all(int(x) in (7,11,22,50,100,150) for x in dados)
    p.terminate()
    assert p.wait(timeout=5) == 0
    print('OK: três postos, amostras e encerramento.')
finally:
    if p is not None and p.poll() is None:
        p.terminate()
        p.wait(timeout=5)
    for fd in fds:
        os.close(fd)
    for path in created:
        path.unlink()
