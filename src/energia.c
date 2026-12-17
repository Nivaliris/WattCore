#include <errno.h>
#include "energia.h"

double energia_amostra(int potencia_kw, double segundos, double fator)
{
    // Validar argumentos
    if (potencia_kw <= 0 || segundos < 0 || fator < 0) {
        errno = EINVAL;
        return -1.0;
    }

    // Calcular energia
    return potencia_kw * (segundos / 3600.0) * fator;
}
