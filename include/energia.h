#ifndef WATTCORE_ENERGIA_H
#define WATTCORE_ENERGIA_H

typedef struct {
    double total_kwh;
    double fator_tempo;
} Energia;

/** Converte uma amostra de potência e duração real em energia simulada. */
double energia_amostra(int potencia_kw, double segundos, double fator);
#endif
