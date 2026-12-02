#!/bin/sh
set -eu
reject() {
    if output=$("$@" 2>&1); then
        echo "FAIL: $* deveria falhar" >&2; exit 1
    fi
    case "$output" in *"por implementar"*) echo "FAIL: argumento inválido aceite" >&2; exit 1;; esac
    test -n "$output"
}
reject ./simulador_postos_carregamento
reject ./simulador_postos_carregamento 0
reject ./simulador_postos_carregamento -1
reject ./simulador_postos_carregamento abc
reject ./simulador_postos_carregamento 2x
reject ./simulador_postos_carregamento 129
reject ./gestor_energia 0
reject ./gestor_energia nan
reject ./gestor_energia inf
reject ./gestor_energia abc
reject ./gestor_energia 1 2
echo 'OK: 11 testes de argumentos inválidos.'
