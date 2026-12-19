CC = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Iinclude
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -g
LDLIBS = -pthread
GESTOR = gestor_energia
SIMULADOR = simulador_postos_carregamento
GESTOR_OBJ = $(addprefix build/,gestor_energia.o gestor.o energia.o interface.o)
SIM_OBJ = $(addprefix build/,simulador_postos_carregamento.o simulador.o posto.o memoria_partilhada.o alertas.o)
.PHONY: all clean test
all: $(GESTOR) $(SIMULADOR)
$(GESTOR): $(GESTOR_OBJ)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(SIMULADOR): $(SIM_OBJ)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@
build/%.o: src/%.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
-include $(GESTOR_OBJ:.o=.d) $(SIM_OBJ:.o=.d)
# Os testes usam os mesmos FIFOs em /tmp e correm em sequência.
test: all
	sh tests/test_cli.sh
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_gestor.c src/gestor.c src/energia.c src/interface.c $(LDLIBS) -lm -o build/test_gestor
	WATTCORE_LOG=1 ./build/test_gestor
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_alertas.c src/alertas.c src/memoria_partilhada.c $(LDLIBS) -o build/test_alertas
	./build/test_alertas
	python3 tests/test_simulador.py
	python3 tests/test_painel.py
	@echo "Todos os testes do WattCore passaram."
clean:
	rm -rf build $(GESTOR) $(SIMULADOR)

