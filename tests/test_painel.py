"""Verifica o painel num terminal Linux sem abrir uma janela gráfica."""
import os
import pty
import select
import signal
import subprocess
import time
from pathlib import Path


def esperar(texto, limite=4):
    """Lê até ao marcador, mesmo que a saída chegue em blocos."""
    fim = time.monotonic() + limite
    while texto not in saida:
        restante = fim - time.monotonic()
        if restante <= 0 or not select.select([leitor], [], [], restante)[0]:
            raise AssertionError(f"Não apareceu {texto!r} no painel")
        saida.extend(os.read(leitor, 8192))


leitor, terminal = pty.openpty()
saida = bytearray()
ambiente = dict(os.environ, TERM="xterm")
ambiente.pop("WATTCORE_LOG", None)
gestor = subprocess.Popen(["./gestor_energia"], stdout=terminal, env=ambiente)
try:
    esperar(b"Ctrl+C")
    # Sete alertas no mesmo bloco, sem dados no outro FIFO.
    eventos = [f"evento_{i}".encode() for i in range(7)]
    with open("/tmp/pipe_alertas", "wb") as canal:
        canal.write(b"\n".join(eventos) + b"\n")
    esperar(eventos[-1])
    assert all(evento in saida for evento in eventos)
    # Uma linha dividida e várias amostras na mesma escrita.
    with open("/tmp/pipe_carregamento", "wb", buffering=0) as canal:
        canal.write(b"1")
        time.sleep(0.05)
        canal.write(b"00\n" + b"100\n" * 59)
    esperar(b"2400.000000 kWh_sim")
    esperar(b"0.002400000 GWh_sim")
    gestor.send_signal(signal.SIGINT)
    esperar(b"\033[?25h")
    assert gestor.wait(timeout=4) == 0
    for nome in ("pipe_alertas", "pipe_carregamento"):
        assert not (Path("/tmp") / nome).exists()
    print("OK: alertas consecutivos, energia, cursor e limpeza com SIGINT.")
finally:
    if gestor.poll() is None:
        gestor.kill()
        gestor.wait()
    os.close(terminal)
    os.close(leitor)
