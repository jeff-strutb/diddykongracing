/* files.c: the cartridge's files, as they lie there. A table at 0xECB60 holds how many
 * there are, then where each begins and where the last ends, counted from 0xECC30. */
#include <stdarg.h>
#include <stdlib.h>
#include "convert.h"

#define FILE_TABLE 0xECB60
#define FILES_FIRST 0xECC30
#define FILES 50

void conv_stop(const char *format, ...) {
    va_list args;

    va_start(args, format);
    fprintf(stderr, "convert: ");
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
    dkr_convert_stop();
}

const u8 *conv_file(s32 file, u32 *size) {
    const u8 *table;
    u32 start;
    u32 end;

    table = dkr_rom_bytes(FILE_TABLE, (FILES + 2) * 4);
    if (be32(table) != FILES) {
        conv_stop("the cartridge's table is of %u files, not of %d", be32(table), FILES);
    }
    if (file < 0 || file >= FILES) {
        conv_stop("there is no file %d", file);
    }
    start = be32(table + (file + 1) * 4);
    end = be32(table + (file + 2) * 4);
    if (end < start) {
        conv_stop("file %d ends before it begins", file);
    }
    if (size != NULL) {
        *size = end - start;
    }
    return dkr_rom_bytes(FILES_FIRST + start, end - start);
}
