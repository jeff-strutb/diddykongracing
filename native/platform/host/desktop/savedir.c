/* savedir.c: the folder of the player's saves on a computer: "saves", in the game's own folder (host.h).
 *
 * The first time a copy of the game is played its folder is made from the saves there are: those of the copy played
 * last, whose place is noted in the player's own folder of the system, else those the game kept in that folder itself, up
 * to 1.4. They are copied, never moved, into a folder with another name, which gets its own when all are there: a
 * start that stops partway leaves nothing. Where the game's folder cannot be written (a Mac's app opened from the
 * disk image or straight from Downloads is such a one) it plays with those saves where they are. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define SEP '\\'
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#define SEP '/'
#endif
#include "host.h"
#include "savedir.h"

#define LONG_PATH 1024
#define NOTE "save-folder.txt"

static void join(char *out, const char *a, const char *b) { snprintf(out, LONG_PATH, "%s%c%s", a, SEP, b); }

static int is_dir(const char *p)
{
#ifdef _WIN32
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

/* p and every folder above it */
static int mkdirs(const char *p)
{
    char b[LONG_PATH];
    char *s;
    snprintf(b, sizeof b, "%s", p);
    for (s = b + 1; *s; s++)
        if (*s == SEP) {
            *s = 0;
            host_mkdir(b);
            *s = SEP;
        }
    host_mkdir(b);
    return is_dir(p);
}

static int can_write(const char *dir)
{
    char p[LONG_PATH];
    FILE *f;
    join(p, dir, ".diddykongracing-write");
    if (!(f = fopen(p, "wb")))
        return 0;
    fclose(f);
    remove(p);
    return 1;
}

static int copy_file(const char *from, const char *to)
{
    char buf[1 << 14];
    size_t n;
    int ok;
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    if (!out) {
        if (in)
            fclose(in);
        return 0;
    }
    while ((n = fread(buf, 1, sizeof buf, in)) > 0 && fwrite(buf, 1, n, out) == n)
        ;
    ok = !ferror(in) && !ferror(out) && feof(in);
    fclose(in);
    return fclose(out) == 0 && ok;
}

/* a save or a setting, and not the log, a note of a folder or a file half written */
static int is_kept(const char *name)
{
    size_t n = strlen(name);
    return name[0] != '.' && strcmp(name, "log.txt") && strcmp(name, NOTE) && strcmp(name, "data-folder.txt")
           && !(n > 4 && !strcmp(name + n - 4, ".tmp"));
}

/* each file of from: copied to the folder to, or without one removed. 1 when all were */
static int each_file(const char *from, const char *to)
{
    char a[LONG_PATH], b[LONG_PATH];
    const char *name;
    int ok = 1;
#ifdef _WIN32
    WIN32_FIND_DATAA d;
    HANDLE h;
    join(a, from, "*");
    if ((h = FindFirstFileA(a, &d)) == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND || !is_dir(from);
    do {
        name = d.cFileName;
#else
    struct dirent *d;
    DIR *h = opendir(from);
    if (!h)
        return !is_dir(from);
    while ((d = readdir(h)) != NULL) {
        name = d->d_name;
#endif
        join(a, from, name);
        if (!is_dir(a) && (!to || is_kept(name))) {
            if (to) {
                join(b, to, name);
                ok = copy_file(a, b) && ok;
            } else {
                ok = remove(a) == 0 && ok;
            }
        }
#ifdef _WIN32
    } while (FindNextFileA(h, &d));
    FindClose(h);
#else
    }
    closedir(h);
#endif
    return ok;
}

static void drop(const char *dir)
{
    if (!is_dir(dir))
        return;
    each_file(dir, NULL);
#ifdef _WIN32
    RemoveDirectoryA(dir);
#else
    rmdir(dir);
#endif
}

/* the saves folder of the copy played last, when it is still there */
static int noted(const char *own, char out[LONG_PATH])
{
    char p[LONG_PATH];
    size_t n;
    FILE *f;
    join(p, own, NOTE);
    if (!(f = fopen(p, "rb")))
        return 0;
    n = fread(out, 1, LONG_PATH - 1, f);
    fclose(f);
    out[n] = 0;
    return n > 0 && is_dir(out);
}

static void note(const char *own, const char *saves)
{
    char p[LONG_PATH], was[LONG_PATH];
    FILE *f;
    if ((noted(own, was) && !strcmp(was, saves)) || !mkdirs(own))
        return;
    join(p, own, NOTE);
    if ((f = fopen(p, "wb"))) {
        fputs(saves, f);
        fclose(f);
    }
}

const char *desktop_save_dir(const char *game, const char *own)
{
    static char dir[LONG_PATH];
    char from[LONG_PATH], made[LONG_PATH + 8];
    const char *e = getenv("DKR_SAVEDIR");
    if (dir[0])
        return dir;
    if (e && e[0]) {
        snprintf(dir, sizeof dir, "%s", e);
        mkdirs(dir);
        return dir;
    }
    join(dir, game, "saves");
    if (is_dir(dir) && can_write(dir)) {
        note(own, dir);
        return dir;
    }
    if (!noted(own, from))
        snprintf(from, sizeof from, "%s", own);
    if (!is_dir(dir) && mkdirs(game) && can_write(game)) {
        snprintf(made, sizeof made, "%s.new", dir);
        drop(made);
        if (host_mkdir(made) && each_file(from, made) && host_rename(made, dir)) {
            note(own, dir);
            return dir;
        }
        drop(made);
    }
    snprintf(dir, sizeof dir, "%s", from);
    mkdirs(dir);
    return dir;
}
