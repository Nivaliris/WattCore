#include <errno.h>
#include "energia.h"

double energia_amostra(int potencia_kw, double segundos, double fator)
{
    // Validar os argumentos recebidos pela função.
    // A potência tem de ser positiva.
    // O tempo e o fator não podem ser negativos.
    if (potencia_kw <= 0 || segundos < 0 || fator < 0) {

        // Indica que foram recebidos argumentos inválidos.
        errno = EINVAL;

        // Devolve -1.0 para indicar que ocorreu um erro.
        return -1.0;
    }

    // Calcula a energia consumida em kWh simulados.
    // Potência (kW) × tempo (horas) × fator de simulação.
    return potencia_kw * (segundos / 3600.0) * fator;
}
