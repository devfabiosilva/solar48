#ifndef TYPES_H
 #define TYPES_H
#include <stdbool.h>
#include <stdint.h>

#define MIN_U64TOA_SIZE (size_t)21

bool is_string_number(char *);
char *u64toa(char *, size_t, uint64_t);
char *real_u32_prec(char *, size_t, int *, uint32_t, uint32_t);
char *bcd_u8(char *, size_t, uint8_t);
char *bcd_u16(char *, size_t, uint16_t);
#endif
