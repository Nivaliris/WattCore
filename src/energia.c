#include <errno.h>
#include "energia.h"

double energia_amostra(int potencia_kw, double segundos, double fator)
{
    /* TODO(Pedro): validar argumentos e implementar P * segundos / 3600 * F. */
    (void)potencia_kw; (void)segundos; (void)fator;
    errno = ENOSYS;
    return -1.0;
}
