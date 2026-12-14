#ifndef CO_PDO_COMMON_H
#define CO_PDO_COMMON_H

#include "co_pdo.h"

/* What transmit and receive PDOs share; not for the application. */
bool    co_pdo_exists(const co_pdo_tst* self);
bool    co_pdo_works(const co_pdo_tst* self);
uint8_t co_pdo_bytes(uint32_t map_u32);
void    co_pdo_reset(co_pdo_tst* self);
void    co_pdo_begin(co_pdo_tst* self);

#endif
