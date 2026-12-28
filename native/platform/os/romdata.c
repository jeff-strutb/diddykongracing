/* romdata.c: the cartridge's data, for the conversion alone (packrt.h). --convert reads
 * it from the file DKR_ROMDATA names, else romdata.bin beside the game, as
 * tools/assets.py wrote it: ROM 0xDCE60 to its end, in the cartridge's byte order, and the
 * sum of the code's bytes before it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "packrt.h"
#include "dkr_core.h"

#define ROM_FIRST 0xDCE60u              /* where the program's initialised data starts */
#define ROM_END   0xC00000u
#define DATA_ADDR 0x800DC260u           /* and where it lies in the console's memory */
#define DATA_END  0x800EBF60u

const uint8_t *dkr_romdata, *dkr_romdata_end;
uint32_t dkr_rom_code_sum;

int dkr_romdata_load(void)
{
    char path[1100];
    const char *e = getenv("DKR_ROMDATA");
    uint8_t *p;
    size_t n;
    FILE *f;
    if (e)
        snprintf(path, sizeof path, "%s", e);
    else
        snprintf(path, sizeof path, "%s/romdata.bin", host_resource_dir());
    f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "diddykongracing: no cartridge data at %s\n", path);
        return 0;
    }
    p = (uint8_t *)malloc(ROM_END - ROM_FIRST + 5);
    n = p ? fread(p, 1, ROM_END - ROM_FIRST + 5, f) : 0;
    fclose(f);
    if (!dkr_romdata_use(p, n)) {
        fprintf(stderr, "diddykongracing: %s is not the cartridge's data (tools/assets.py makes it)\n", path);
        free(p);
        return 0;
    }
    return 1;
}

int dkr_romdata_use(const uint8_t *p, size_t n)
{
    if (!p || n != ROM_END - ROM_FIRST + 4)
        return 0;
    dkr_romdata = p;
    dkr_romdata_end = p + (ROM_END - ROM_FIRST);
    dkr_rom_code_sum = dkr_rd32(dkr_romdata_end);
    return 1;
}

const uint8_t *dkr_rom_bytes(uint32_t rom, uint32_t n)
{
    if (!dkr_romdata || rom < ROM_FIRST || rom > ROM_END || n > ROM_END - rom) {
        fprintf(stderr, "diddykongracing: convert: ROM %X, %u bytes: not in the cartridge's data\n", rom, n);
        dkr_convert_stop();
    }
    return dkr_romdata + (rom - ROM_FIRST);
}

void dkr_rom_read(uint32_t rom, void *dst, uint32_t n)
{
    memcpy(dst, dkr_rom_bytes(rom, n), n);
}

const uint8_t *dkr_data_bytes(uint32_t addr, uint32_t n)
{
    if (addr < DATA_ADDR || addr > DATA_END || n > DATA_END - addr) {
        fprintf(stderr, "diddykongracing: convert: %08X, %u bytes: not in the program's initialised data\n", addr, n);
        dkr_convert_stop();
    }
    return dkr_rom_bytes(addr - DATA_ADDR + ROM_FIRST, n);
}

uint32_t dkr_data_word(uint32_t addr)
{
    return dkr_rd32(dkr_data_bytes(addr, 4));
}
