/* main.c: the release builder's Linux front end (GTK 3), on a desktop or a Steam Deck in its
 * desktop mode.
 *
 *   1 what to build for: Linux or Android, each on ARM or x86-64
 *   2 the player's own two ROMs, the N64 game's and the DS game's, checked by MD5, and the folder to build into
 *   3 the build (core/build.c), with progress
 *   4 the result: the game's folder (which the player can add to the desktop's applications, where
 *     Steam's Add a Non-Steam Game finds it) or the .apk, or what went wrong
 *
 * The game, the converter and the Android app are plain files in the payload folder: in the AppImage,
 * usr/share/diddy-kong-racing-builder beside usr/bin; else payload/ beside the builder.
 *
 * Arguments fill in the choices for a scripted run, and --build starts it:
 *   --target linux|linux-x86_64|linux-arm64|android-arm64|android-x86_64  --dest DIR
 *   --rom FILE  --dsrom FILE  --build
 * --cli builds without a window (the same arguments), its progress on the terminal: over SSH, say. */
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "rb.h"

#define PRG "diddy-kong-racing-builder"

static GtkWidget *s_win, *s_page_box, *s_bar, *s_status, *s_build, *s_cancel_btn, *s_romtext[RB_ROMS];
static int s_page, s_target = -1;
static char s_dest[2048], s_rom[RB_ROMS][2048];
static int s_checking[RB_ROMS], s_checked[RB_ROMS];      /* checks running; s_check is s_rom's */
static rb_check s_check[RB_ROMS];
static volatile int s_cancel;
static char s_err[1024], s_out[2048];
static int s_result;

/* ---- the payload ---------------------------------------------------------------------- */
static void payload_dir(char *out, size_t n)
{
    char here[2048], d[2300], *s;
    ssize_t k = readlink("/proc/self/exe", here, sizeof here - 1);
    if (k <= 0)
        k = snprintf(here, sizeof here, "./x");
    here[k] = 0;
    if ((s = strrchr(here, '/')) != NULL)
        *s = 0;
    snprintf(d, sizeof d, "%s/../share/" PRG, here);
    if (g_file_test(d, G_FILE_TEST_IS_DIR))
        snprintf(out, n, "%s", d);
    else
        snprintf(out, n, "%s/payload", here);
}

int rb_host_payload(const char *name, char *path, size_t n, char *err, size_t errlen)
{
    char dir[2048];
    payload_dir(dir, sizeof dir);
    snprintf(path, n, "%s/%s%s", dir, name, !strncmp(name, "android-", 8) ? ".apk" : "");
    if (access(path, R_OK) != 0) {
        snprintf(err, errlen, "the builder is missing its copy of the game (%s); download it again", name);
        return 0;
    }
    return 1;
}

/* ---- a build without a window (--cli) ------------------------------------------------------- */
static void cli_progress(void *ctx, double f, const char *s)
{
    (void)ctx;
    if (s)
        printf("%3d%%  %s\n", (int)(f * 100), s);
    fflush(stdout);
}

static int cli(void)
{
    rb_job job = { 0 };
    rb_check c;
    int ok, i;
    for (i = 0; i < RB_ROMS; i++) {
        if (!s_rom[i][0]) {
            fprintf(stderr, PRG ": it needs your ROMs of both " RB_ROM_NAME " (--rom FILE) and " RB_DS_NAME " (--dsrom FILE)\n");
            return 2;
        }
    }
    for (i = 0; i < RB_ROMS; i++) {
        rb_check_rom(i, s_rom[i], &c);
        printf("%s\n  expected MD5  %s\n  your file's   %s  %s\n  %s\n", s_rom[i], rb_rom_md5(i), c.md5, c.ok ? "matches" : "does not match",
               c.note);
        if (!c.ok)
            return 1;
        job.rom[i] = s_rom[i];
    }
    job.target = s_target;
    job.dest_dir = s_dest;
    printf("Building " RB_PRODUCT " for %s into %s\n", rb_target_name(s_target), s_dest);
    ok = rb_build(&job, cli_progress, NULL, &s_cancel, s_err, sizeof s_err);
    rb_output_path(&job, s_out, sizeof s_out);
    if (ok)
        printf("Built %s\n", s_out);
    else
        fprintf(stderr, PRG ": %s\n", s_err);
    return ok ? 0 : 1;
}

/* ---- layout ------------------------------------------------------------------------------- */
static void clear_page(void)
{
    if (s_page_box)
        gtk_widget_destroy(s_page_box);
    s_page_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(s_page_box), 24);
    gtk_container_add(GTK_CONTAINER(s_win), s_page_box);
    s_bar = s_status = s_build = s_cancel_btn = NULL;
    memset(s_romtext, 0, sizeof s_romtext);
}

static GtkWidget *label(const char *markup, int wrap)
{
    GtkWidget *l = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(l), markup);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), wrap);
    gtk_label_set_max_width_chars(GTK_LABEL(l), 70);
    if (wrap)                          /* (else the window is made as high as the text would be at its narrowest) */
        gtk_label_set_width_chars(GTK_LABEL(l), 60);
    return l;
}

static void put(GtkWidget *w) { gtk_box_pack_start(GTK_BOX(s_page_box), w, FALSE, FALSE, 0); }

static GtkWidget *text(const char *s)
{
    char *m = g_markup_escape_text(s, -1);
    GtkWidget *l = label(m, 1);
    g_free(m);
    put(l);
    return l;
}

static void title(const char *s)
{
    char *m = g_markup_printf_escaped("<span size='x-large' weight='bold'>%s</span>", s);
    put(label(m, 0));
    g_free(m);
}

/* a path on one line, its middle left out when it is too long */
static GtkWidget *path_label(const char *p)
{
    char *m = g_markup_printf_escaped("<tt>%s</tt>", p);
    GtkWidget *l = label(m, 0);
    g_free(m);
    gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_MIDDLE);
    return l;
}

/* the buttons' row, at the bottom right; its buttons are added from the right */
static GtkWidget *buttons(void)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(s_page_box), gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(s_page_box), row, FALSE, FALSE, 0);
    return row;
}

static GtkWidget *button(GtkWidget *row, const char *s, GCallback cb, int def)
{
    GtkWidget *b = gtk_button_new_with_mnemonic(s);
    g_signal_connect(b, "clicked", cb, NULL);
    gtk_box_pack_end(GTK_BOX(row), b, FALSE, FALSE, 0);
    if (def) {
        gtk_widget_set_can_default(b, TRUE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "suggested-action");
        gtk_widget_grab_default(b);
    }
    return b;
}

/* ---- 1: what to build for ------------------------------------------------------------------- */
static void page_rom(void);
static void build(void);

static void on_target(GtkToggleButton *b, gpointer t)
{
    if (gtk_toggle_button_get_active(b))
        s_target = GPOINTER_TO_INT(t);
}

static void on_next(void) { page_rom(); }

static void page_target(void)
{
    GtkWidget *group = NULL;
    int k[RB_TARGETS], n = rb_targets(k), i;
    s_page = 1;
    clear_page();
    title(RB_BUILDER);
    text(RB_BUILDER " makes a native build of Diddy Kong Racing (Nintendo 64, 1997) from your own copy of it: the game as C, "
         "compiled for your device, with nothing emulated, and with the racers, tracks and scenery of Diddy Kong Racing DS (2007) "
         "from your copy of that. Choose what to build it for.");
    for (i = 0; i < n; i++) {
        char *m = g_markup_printf_escaped("<b>%s</b>", rb_target_title(k[i]));
        GtkWidget *r = gtk_radio_button_new_from_widget(group ? GTK_RADIO_BUTTON(group) : NULL);
        gtk_container_add(GTK_CONTAINER(r), label(m, 0));
        g_free(m);
        group = r;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(r), k[i] == s_target);
        g_signal_connect(r, "toggled", G_CALLBACK(on_target), GINT_TO_POINTER(k[i]));
        gtk_widget_set_margin_top(r, 8);
        put(r);
        gtk_widget_set_margin_start(text(rb_target_what(k[i])), 26);
    }
    button(buttons(), "_Continue", G_CALLBACK(on_next), 1);
    gtk_widget_show_all(s_win);
}

/* ---- 2: the player's ROMs ------------------------------------------------------------------ */
#define A_FOLDER -1
/* a chooser: a folder, or one of the ROMs */
static int pick(int which, char *out, size_t n)
{
    int folder = which == A_FOLDER;
    GtkFileChooserNative *d = gtk_file_chooser_native_new(folder ? "Choose a folder" : "Choose your ROM", GTK_WINDOW(s_win),
                                                          folder ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER
                                                                 : GTK_FILE_CHOOSER_ACTION_OPEN, "_Choose", "_Cancel");
    int ok = 0;
    if (!folder) {
        static const char *const pats[RB_ROMS][6] = { { "*.z64", "*.v64", "*.n64", "*.Z64", "*.V64", "*.N64" }, { "*.nds", "*.NDS" } };
        GtkFileFilter *f = gtk_file_filter_new(), *all = gtk_file_filter_new();
        size_t i;
        gtk_file_filter_set_name(f, which == RB_DS ? "DS ROM (.nds)" : "N64 ROM (.z64, .v64, .n64)");
        for (i = 0; i < G_N_ELEMENTS(pats[which]) && pats[which][i]; i++)
            gtk_file_filter_add_pattern(f, pats[which][i]);
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
        gtk_file_filter_set_name(all, "All files");
        gtk_file_filter_add_pattern(all, "*");
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), all);
    } else {
        gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), out);
    }
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        if (p) {
            snprintf(out, n, "%s", p);
            g_free(p);
            ok = 1;
        }
    }
    g_object_unref(d);
    return ok;
}

/* the ROMs' lines and the Build button, as things stand */
static void show_roms(void)
{
    int i, all = 1;
    for (i = 0; i < RB_ROMS; i++) {
        const rb_check *c = &s_check[i];
        const char *name = strrchr(s_rom[i], '/') ? strrchr(s_rom[i], '/') + 1 : s_rom[i];
        char *m;
        all = all && s_checked[i] && c->ok && !s_checking[i];
        if (!s_romtext[i] || !s_rom[i][0])
            continue;
        if (!s_checked[i])
            m = g_markup_printf_escaped("<tt>%s: checking...</tt>", name);
        else
            m = g_markup_printf_escaped("<tt>%s\nYour file's MD5  %s  </tt><span foreground='%s'>%s</span>\n%s", name, c->md5,
                                        c->ok ? "#008000" : "#c00000", c->ok ? "✓ matches" : "✗ does not match", c->note);
        gtk_label_set_markup(GTK_LABEL(s_romtext[i]), m);
        g_free(m);
    }
    if (s_build)
        gtk_widget_set_sensitive(s_build, all);
}

typedef struct check_job { int which; char path[2048]; rb_check c; } check_job;

static gboolean checked(gpointer p)
{
    check_job *j = p;
    s_checking[j->which]--;
    if (!strcmp(j->path, s_rom[j->which])) {   /* (a file chosen since has a check of its own) */
        s_check[j->which] = j->c;
        s_checked[j->which] = 1;
    }
    free(j);
    show_roms();
    return G_SOURCE_REMOVE;
}

static gpointer check_thread(gpointer p)
{
    check_job *j = p;
    rb_check_rom(j->which, j->path, &j->c);
    g_idle_add(checked, j);
    return NULL;
}

static void start_check(int which)
{
    check_job *j = calloc(1, sizeof *j);
    if (!j)
        return;
    j->which = which;
    snprintf(j->path, sizeof j->path, "%s", s_rom[which]);
    s_checked[which] = 0;
    s_checking[which]++;
    show_roms();
    g_thread_unref(g_thread_new("check", check_thread, j));
}

static void on_pick(GtkButton *b, gpointer p)
{
    int which = GPOINTER_TO_INT(p);
    (void)b;
    if (pick(which, s_rom[which], sizeof s_rom[which]))
        start_check(which);
}

static void on_dest(void)
{
    if (pick(A_FOLDER, s_dest, sizeof s_dest))
        page_rom();
}

static void on_back(void)
{
    if (s_page == 4)
        page_rom();
    else
        page_target();
}

/* a line with a Choose... button at its end */
static void choose_row(GtkWidget *a, GtkWidget *b, GCallback cb, int which)
{
    GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *c = gtk_button_new_with_label("Choose...");
    gtk_box_pack_start(GTK_BOX(h), a, !b, !b, 0);
    if (b)
        gtk_box_pack_start(GTK_BOX(h), b, TRUE, TRUE, 0);
    g_signal_connect(c, "clicked", cb, GINT_TO_POINTER(which));
    gtk_box_pack_end(GTK_BOX(h), c, FALSE, FALSE, 0);
    gtk_widget_set_margin_top(h, 12);
    put(h);
}

static void page_rom(void)
{
    GtkWidget *r;
    char *m;
    int i;
    s_page = 2;
    clear_page();
    title("Your copies of the game");
    text("The game's data is copyrighted, so the builder cannot include it. Provide a ROM of each of the two cartridges; both are "
         "needed. For the Nintendo 64 that is the No-Intro dump of " RB_ROM_NAME " (.z64; the same dump as .v64 or .n64 is accepted), "
         "for the Nintendo DS the American cartridge, " RB_DS_NAME " (.nds).");
    for (i = 0; i < RB_ROMS; i++) {
        m = g_markup_printf_escaped("<b>%s</b>", rb_rom_title(i));
        choose_row(label(m, 0), NULL, G_CALLBACK(on_pick), i);
        g_free(m);
        m = g_markup_printf_escaped("<tt>Expected MD5  %s</tt>", rb_rom_md5(i));
        put(label(m, 0));
        g_free(m);
        s_romtext[i] = label("<tt>No file chosen</tt>", 1);
        put(s_romtext[i]);
    }
    choose_row(label("<b>Build into:</b>", 0), path_label(s_dest), G_CALLBACK(on_dest), 0);
    r = buttons();
    s_build = button(r, "_Build", G_CALLBACK(build), 1);
    button(r, "Bac_k", G_CALLBACK(on_back), 0);
    gtk_widget_show_all(s_win);
    for (i = 0; i < RB_ROMS; i++)
        if (s_rom[i][0] && !s_checked[i] && !s_checking[i])
            start_check(i);
    show_roms();
}

/* ---- 3: the build --------------------------------------------------------------------------- */
static GMutex s_pm;                     /* over the three below */
static double s_fraction;
static char s_status_text[256];
static int s_queued;

static gboolean progressed(gpointer p)
{
    (void)p;
    g_mutex_lock(&s_pm);
    s_queued = 0;
    if (s_bar)
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(s_bar), s_fraction);
    if (s_status && !s_cancel)
        gtk_label_set_text(GTK_LABEL(s_status), s_status_text);
    g_mutex_unlock(&s_pm);
    return G_SOURCE_REMOVE;
}

static void progress(void *ctx, double f, const char *s)
{
    (void)ctx;
    g_mutex_lock(&s_pm);
    s_fraction = f;
    if (s)
        snprintf(s_status_text, sizeof s_status_text, "%s", s);
    if (!s_queued) {
        s_queued = 1;
        g_idle_add(progressed, NULL);
    }
    g_mutex_unlock(&s_pm);
}

static void page_result(void);

static gboolean built(gpointer p)
{
    (void)p;
    page_result();
    return G_SOURCE_REMOVE;
}

static gpointer build_thread(gpointer p)
{
    rb_job job = { 0 };
    int i;
    (void)p;
    job.target = s_target;
    job.dest_dir = s_dest;
    for (i = 0; i < RB_ROMS; i++)
        job.rom[i] = s_rom[i];
    s_result = rb_build(&job, progress, NULL, &s_cancel, s_err, sizeof s_err);
    rb_output_path(&job, s_out, sizeof s_out);
    g_idle_add(built, NULL);
    return NULL;
}

static void on_cancel(void)
{
    s_cancel = 1;
    if (s_cancel_btn)
        gtk_widget_set_sensitive(s_cancel_btn, FALSE);
    if (s_status)
        gtk_label_set_text(GTK_LABEL(s_status), "Stopping...");
}

/* a message; with `ask`, whether the answer was yes */
static int message(GtkMessageType type, int ask, const char *head, const char *body)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(s_win), GTK_DIALOG_MODAL, type, ask ? GTK_BUTTONS_YES_NO : GTK_BUTTONS_OK, "%s", head);
    int r;
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(m), "%s", body);
    r = gtk_dialog_run(GTK_DIALOG(m));
    gtk_widget_destroy(m);
    return r == GTK_RESPONSE_YES;
}

static void build(void)
{
    rb_job job = { 0 };
    char out[2048], t[4096];
    int ours = 0;
    job.target = s_target;
    job.dest_dir = s_dest;
    if (rb_output_exists(&job, &ours)) {
        rb_output_path(&job, out, sizeof out);
        if (!ours) {
            snprintf(t, sizeof t, "%s was not made by " RB_BUILDER ", so it will not be replaced. Move it away or choose another folder.", out);
            message(GTK_MESSAGE_WARNING, 0, "There is something of that name already", t);
            return;
        }
        snprintf(t, sizeof t, "It is at %s. Your saves and settings are kept: they are %s, not in the build.", out,
                 rb_is_android(s_target) ? "with the app on your device" : "in your home folder (~/.local/share)");
        if (!message(GTK_MESSAGE_QUESTION, 1, "Replace the earlier build?", t))
            return;
    }
    s_cancel = 0;
    s_page = 3;
    clear_page();
    snprintf(t, sizeof t, "Building " RB_PRODUCT " for %s", rb_target_name(s_target));
    title(t);
    s_bar = gtk_progress_bar_new();
    gtk_widget_set_margin_top(s_bar, 20);
    put(s_bar);
    s_status = text("Starting");
    s_cancel_btn = button(buttons(), "_Cancel", G_CALLBACK(on_cancel), 0);
    gtk_widget_show_all(s_win);
    g_thread_unref(g_thread_new("build", build_thread, NULL));
}

/* ---- 4: the result --------------------------------------------------------------------------- */
static void on_show(void)
{
    char *dir = rb_is_android(s_target) ? g_path_get_dirname(s_out) : g_strdup(s_out), *uri = g_filename_to_uri(dir, NULL, NULL);
    if (uri)
        gtk_show_uri_on_window(GTK_WINDOW(s_win), uri, GDK_CURRENT_TIME, NULL);
    g_free(uri);
    g_free(dir);
}

static void on_play(void)
{
    char exe[2100], *argv[2] = { exe, NULL };
    snprintf(exe, sizeof exe, "%s/diddykongracing", s_out);
    g_spawn_async(s_out, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL);
}

/* the game's own install.sh (native/package_linux.sh): its launcher among the player's applications,
 * where the desktop's menus and Steam's Add a Non-Steam Game find it */
static void on_add_apps(GtkButton *b)
{
    char *argv[] = { "/bin/sh", "install.sh", NULL };
    int st = -1;
    if (g_spawn_sync(s_out, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL, &st, NULL) && st == 0) {
        message(GTK_MESSAGE_INFO, 0, RB_PRODUCT " is in your applications",
                "Find it in your desktop's menu. In Steam: Games, Add a Non-Steam Game to My Library, then tick it.");
        gtk_widget_set_sensitive(GTK_WIDGET(b), FALSE);
    } else {
        message(GTK_MESSAGE_ERROR, 0, "It could not be added to your applications", "Is your home folder writable?");
    }
}

static void on_done(void) { gtk_widget_destroy(s_win); }

static void page_result(void)
{
    GtkWidget *r;
    s_page = 4;
    clear_page();
    if (s_result) {
        title(RB_PRODUCT " is ready");
        text("The build is complete. It carries everything it needs, so your ROMs are no longer required to play.");
        r = path_label(s_out);
        gtk_label_set_selectable(GTK_LABEL(r), TRUE);
        put(r);
        if (rb_is_android(s_target)) {
            text("Copy the .apk to your phone or tablet and open it there; Android asks once whether to allow installing from where you "
                 "opened it. There it is called DKR.");
            text("It is signed with a key of your own, made the first time and kept in ~/.local/share/" RB_BUILDER ": builds from this "
                 "machine install over each other and keep your saves. To go on from another computer, copy that folder there. Removing "
                 "the app deletes its saves.");
        } else if (!rb_runs_here(s_target)) {
            text("It is for another processor than this computer's. Copy the whole folder to the computer it is for and start "
                 "diddykongracing in it; install.sh puts the game in the desktop's menu there.");
        } else {
            text("Alt+Enter or F11 switches to full screen and back. Game controllers work as they are connected, up to four; on the "
                 "keyboard, the arrows steer, X drives, Z brakes, C uses the item, Space hops and Return pauses. Escape opens the "
                 "menu that changes them, for each player.");
            text("Your saves and settings are in ~/.local/share/" RB_PRODUCT "; building again keeps them.");
            text("Add to Applications puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it (on a Steam Deck, it "
                 "then plays in Game Mode).");
        }
        r = buttons();
        if (rb_runs_here(s_target)) {
            button(r, "_Play", G_CALLBACK(on_play), 1);
            button(r, "_Add to Applications", G_CALLBACK(on_add_apps), 0);
        }
        button(r, "_Open Folder", G_CALLBACK(on_show), !rb_runs_here(s_target));
        button(r, "_Done", G_CALLBACK(on_done), 0);
    } else {
        title(s_cancel ? "The build was cancelled" : "The build did not finish");
        if (!s_cancel) {
            char *m = g_markup_printf_escaped("<span foreground='#c00000'>%s</span>", s_err[0] ? s_err : "The build failed.");
            put(label(m, 1));
            g_free(m);
        }
        text("Nothing was left behind in the folder.");
        r = buttons();
        button(r, "Bac_k", G_CALLBACK(on_back), 1);
        button(r, "_Quit", G_CALLBACK(on_done), 0);
    }
    gtk_widget_show_all(s_win);
}

/* ---- the window ------------------------------------------------------------------------------ */
static gboolean on_close(void)
{
    if (s_page == 3) {                 /* stop the build first; it cleans up after itself */
        on_cancel();
        return TRUE;
    }
    return FALSE;
}

/* a path given on the command line, whole: relative ones are the caller's folder's */
static void take_path(char *out, size_t n, const char *v)
{
    char *p = g_canonicalize_filename(v, NULL);
    snprintf(out, n, "%s", p);
    g_free(p);
}

int main(int argc, char **argv)
{
    int i, go = 0, nogui = 0;
    const char *named = "linux";
    snprintf(s_dest, sizeof s_dest, "%s/Games", g_get_home_dir());
    for (i = 1; i < argc; i++) {
        const char *k = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        int which = rb_rom_of_arg(k);
        if (!strcmp(k, "--build")) { go = 1; continue; }
        if (!strcmp(k, "--cli")) { nogui = 1; continue; }
        if (!strcmp(k, "--version")) { printf(RB_BUILDER " %s\n", RB_VERSION); return 0; }
        if (!strcmp(k, "--target")) { s_target = rb_target_arg(v); named = v; }
        else if (!strcmp(k, "--dest")) take_path(s_dest, sizeof s_dest, v);
        else if (which >= 0) take_path(s_rom[which], sizeof s_rom[which], v);
        else continue;
        i++;
    }
    if (s_target < 0 && (s_target = rb_target_arg(named)) < 0) {
        fprintf(stderr, PRG ": --target is linux, linux-x86_64, linux-arm64, android-arm64 or android-x86_64 (got %s)\n", named);
        return 2;
    }
    if (nogui)
        return cli();
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, PRG ": no display; --cli --rom FILE --dsrom FILE --dest DIR builds without one\n");
        return 1;
    }
    g_set_prgname(PRG);
    s_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(s_win), RB_BUILDER);
    gtk_window_set_default_size(GTK_WINDOW(s_win), 660, 620);
    {
        char icon[2200], dir[2048];
        payload_dir(dir, sizeof dir);
        snprintf(icon, sizeof icon, "%s/linux-x86_64/icon.png", dir);
        gtk_window_set_icon_from_file(GTK_WINDOW(s_win), icon, NULL);
    }
    g_signal_connect(s_win, "delete-event", G_CALLBACK(on_close), NULL);
    g_signal_connect(s_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    if (go) {                          /* a scripted run: the build checks the ROMs itself */
        page_rom();
        build();
    } else {
        page_target();
    }
    gtk_main();
    return 0;
}
