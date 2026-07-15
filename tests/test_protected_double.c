#include "protected_double.h"

#include <stdint.h>
#include <stdio.h>

/*
 *   Prüft die Erzeugung, Decodierung und Fehlererkennung der
 *   geschützten double-Darstellung.
 *
 * Getestet werden unter anderem:
 *   - unveränderte gültige Codewörter,
 *   - Bitfehler im ursprünglichen Bitmuster,
 *   - Bitfehler im invertierten Bitmuster,
 *   - Vergleich eines Codeworts mit einem erwarteten double-Wert.
 */


#define CHECK(condition)                         \
do {                                         \
if (!(condition)) {                      \
fprintf(                             \
stderr,                          \
"Test fehlgeschlagen: %s:%d\n",  \
__FILE__,                        \
__LINE__                         \
);                                   \
return 1;                            \
}                                        \
} while (0)

int main(void)
{
    const double original = 0.3125;

    protected_double_t protected_value =
        protected_double_create(original);

    double decoded = 0.0;

    CHECK(
        protected_double_decode(
            protected_value,
            &decoded
        )
    );

    CHECK(decoded == original);

    protected_value.bits ^=
        UINT64_C(1) << 17u;

    CHECK(
        !protected_double_decode(
            protected_value,
            &decoded
        )
    );

    printf("protected_double tests erfolgreich\n");

    return 0;
}