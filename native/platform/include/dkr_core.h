/* dkr_core.h: the cartridge's byte order, and the cartridge's data for the converter
 * (convert/, os/lift.c) alone: the game in play has the pack and never sees it. Addresses
 * are the program's (0x80......), places on the cartridge are offsets in the ROM. */
#ifndef DKR_CORE_H
#define DKR_CORE_H
#include <stdint.h>

static inline uint16_t dkr_rd16(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint16_t)(b[0] << 8 | b[1]);
}
static inline uint32_t dkr_rd32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}
static inline void dkr_wr16(void *p, uint16_t v)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(v >> 8);
    b[1] = (uint8_t)v;
}
static inline void dkr_wr32(void *p, uint32_t v)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(v >> 24);
    b[1] = (uint8_t)(v >> 16);
    b[2] = (uint8_t)(v >> 8);
    b[3] = (uint8_t)v;
}
static inline float dkr_rdf(const void *p)
{
    union { uint32_t u; float f; } x;
    x.u = dkr_rd32(p);
    return x.f;
}

/* bytes [rom, rom + n) of the cartridge; the header and the code (below 0xDCE60) are not
 * there, and to ask for them, or past the end, stops the conversion */
void dkr_rom_read(uint32_t rom, void *dst, uint32_t n);
/* the same in place, not copied; and all of it, ROM 0xDCE60 to its end (os/romdata.c) */
const uint8_t *dkr_rom_bytes(uint32_t rom, uint32_t n);
extern const uint8_t *dkr_romdata, *dkr_romdata_end;
extern uint32_t dkr_rom_code_sum;       /* of the code's bytes, ROM 0x1000 to 0xDCE60 */

/* the program's initialised data as the cartridge has it: a word, and n bytes in place */
uint32_t dkr_data_word(uint32_t addr);
const uint8_t *dkr_data_bytes(uint32_t addr, uint32_t n);

/* the native object, or the place in it, that an address of the program's data is; NULL
 * when none is there */
void *dkr_data_ptr(uint32_t addr);
#endif
