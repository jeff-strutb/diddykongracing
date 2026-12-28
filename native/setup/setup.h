/* setup.h: a release's first launch: the game's data made from the player's own ROMs.
 *
 * A release is the finished game with none of the cartridges' data in it. The first time it is started it asks for the
 * player's ROMs of Diddy Kong Racing and Diddy Kong Racing DS, checks both by MD5, and makes its data folder:
 *
 *   dkrdata.bin   the data as the game loads it (platform/os/pack.c), the same bytes on every system
 *   romdata.bin   what is data on the N64 cartridge (none of its code, but for the sum of its bytes)
 *   dsdata.bin    the DS cartridge without its empty end
 *   setup.txt     which conversion made the first: written last, so a folder without it is not whole
 *
 * The ROMs are not needed after that. A later version of the game that wants its data otherwise makes dkrdata.bin
 * again from the two files kept for that, with nothing asked.
 *
 * Where the folder, "data", is:
 *   Windows, Linux   beside the game; where that cannot be written, %LOCALAPPDATA%\Diddy Kong Racing or
 *                    ~/.local/share/Diddy Kong Racing. A new version unpacked elsewhere copies the data of the one
 *                    played last, whose place is noted in the player's own folder
 *   macOS            the same, the folder being "Diddy Kong Racing Data" beside the app (in the app it would break its
 *                    signature, and go with it at an update), or ~/Library/Application Support/Diddy Kong Racing
 *   iOS              the app's Application Support, left out of backups
 *   Android          the app's own files that are left out of backups
 *
 * The work is here, in portable C. Each host has the screens (platform/host/.../setup_*) and asks for it. Paths are
 * UTF-8. A long call says how far it is and stops early, with an error, when *cancel is not zero. */
#ifndef DKR_SETUP_H
#define DKR_SETUP_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SETUP_PRODUCT "Diddy Kong Racing"

/* ---- the ROMs ---------------------------------------------------------------------------- */
enum { SETUP_N64, SETUP_DS, SETUP_ROMS };
typedef struct setup_check {
    int  ok;                                    /* it is the dump the game is made from */
    char md5[33];                               /* the file's own, as it is */
    char note[256];                             /* what it is */
} setup_check;
int setup_check_rom(int which, const char *path, setup_check *out);
extern const char *const setup_rom_title[SETUP_ROMS], *const setup_rom_md5[SETUP_ROMS];

/* ---- the first launch ---------------------------------------------------------------------- */
/* before the game's window: 1 when the data is there, made now if need be, and dkr_pack_load finds it; 0 when the
 * player has left. A start with everything in place shows nothing */
int setup_first_launch(void);
/* the data was damaged: the next start makes it again */
void setup_forget(void);

/* why the screens are shown: for the ROMs; for a new version, which converts the data it has again; or for a copy in a
 * new place, which takes the other's. The last two ask for nothing */
enum { SETUP_ASK, SETUP_UPDATE, SETUP_TAKE, SETUP_READY };
int setup_look(void);                           /* finds the folder: which of them it is now, or that all is there */
typedef void (*setup_progress)(void *ctx, double fraction, const char *status);
/* the work, on a thread of the screens' own with a stack of SETUP_STACK: 1, or 0 with the reason in err and nothing
 * left behind. rom: the two files, for SETUP_ASK */
int setup_work(int why, const char *const rom[SETUP_ROMS], setup_progress cb, void *ctx, volatile int *cancel, char *err, size_t n);
#define SETUP_STACK (16u << 20)
const char *setup_data_dir(void);
/* a scripted run: the ROMs named beforehand (--rom, --dsrom), and --go, which sets up without a window and goes on to
 * play; what went wrong is then said on stderr, and the program ends */
extern const char *setup_given[SETUP_ROMS];
extern int setup_go;
int setup_plain(int why);                       /* the work without a window */

/* what the screens say, the same words everywhere */
#define SETUP_ASK_TITLE   "Your copies of the game"
#define SETUP_ASK_TEXT    "The game's data is copyrighted, so it is not included. The first time you play, it is made from your own " \
                          "ROMs of both cartridges: " SETUP_N64_NAME " for the Nintendo 64 (.z64, .v64 or .n64), and " SETUP_DS_NAME \
                          " for the Nintendo DS (.nds)."
#define SETUP_WORK_TITLE  "Setting up " SETUP_PRODUCT
#define SETUP_AGAIN_TITLE "Updating " SETUP_PRODUCT
#define SETUP_DONE_TITLE  SETUP_PRODUCT " is ready"
#define SETUP_DONE_TEXT   "Your ROM files are no longer needed to play. You can archive them or remove them from this device."
#define SETUP_FAIL_TITLE  "The setup did not finish"
#define SETUP_N64_NAME    "Diddy Kong Racing (USA) (En,Fr)"
#define SETUP_DS_NAME     "Diddy Kong Racing DS (USA)"

/* ---- supplied by each host's screens --------------------------------------------------------- */
/* shows them and does the work, on the thread that keeps the windows: 1 to play, 0 when the player has left */
int host_setup(int why);
/* the folder of the game itself where data/ can be beside it, else NULL; and the player's own, where it is else */
const char *setup_beside(void);
const char *setup_home(void);

/* ---- files (files.c), on every system ---------------------------------------------------------- */
#ifdef _WIN32
#define SETUP_SEP '\\'
#else
#define SETUP_SEP '/'
#endif
FILE    *setup_fopen(const char *path, const char *mode);
uint64_t setup_file_size(const char *path);             /* 0 when there is none */
int      setup_is_dir(const char *path);
int      setup_exists(const char *path);
int      setup_mkdirs(const char *path);                /* with those above it; 1 when it is there */
int      setup_rmtree(const char *path);                /* with all in it; 1 when it is gone */
int      setup_rename(const char *from, const char *to);
int      setup_write_file(const char *path, const void *p, size_t n);
void    *setup_read_file(const char *path, size_t *n);  /* malloc'd; NULL when it cannot be read */
void     setup_join(char *out, size_t n, const char *a, const char *b);
void     setup_dirname(char *out, size_t n, const char *path);
void     setup_error(char *err, size_t n, const char *fmt, ...);

typedef struct setup_md5 { uint32_t a, b, c, d; uint64_t len; uint8_t buf[64]; } setup_md5;      /* md5.c */
void setup_md5_init(setup_md5 *m);
void setup_md5_update(setup_md5 *m, const void *p, size_t n);
void setup_md5_final(setup_md5 *m, uint8_t out[16]);
void setup_md5_hex(const uint8_t d[16], char out[33]);
#endif
