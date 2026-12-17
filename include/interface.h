#ifndef WATTCORE_INTERFACE_H
#define WATTCORE_INTERFACE_H

/* Inicializa a interface visual ou o modo de texto simples. */
void interface_iniciar(double fator);

/* Guarda os valores e atualiza o painel por janela de potência. */
void interface_potencia(double potencia);
void interface_energia(double amostra, double total);

/* Regista eventos de manutenção e avisos de leitura. */
void interface_alerta(const char *mensagem);
void interface_aviso(const char *mensagem);

/* Restaura o cursor e apresenta o último estado. */
void interface_encerrar(void);

#endif