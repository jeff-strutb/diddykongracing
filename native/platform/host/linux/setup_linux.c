/* setup_linux.c: the first launch's window on Linux (GTK 3), on a desktop or a Steam Deck; the work is setup/setup.c.
 *
 *   1 the player's two ROMs, each checked by MD5 as it is chosen
 *   2 the data made from them, with progress
 *   3 ready: the ROMs can be put away; the game can be added to the desktop's applications, where Steam's Add a
 *     Non-Steam Game finds it; Play
 *
 * After an update, or in a copy of the game unpacked in a new place, there is only 2, and the game starts by itself. The
 * game's own window comes after this one, in the same run of the program.
 *
 * GTK is the system's, and is loaded only here: the game itself runs without it. DKR_SNAPSHOT=1 starts by itself with two good ROMs. */
#include <errno.h>
#include <spawn.h>
#include <dlfcn.h>
#include <gtk/gtk.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "host.h"
#include "setup.h"

/* ---- GTK, by name ------------------------------------------------------------------------- */
#define GTK_NAMES(F) \
    F(gtk_init_check) F(gtk_window_new) F(gtk_window_set_title) F(gtk_window_set_default_size) F(gtk_window_set_icon_from_file) \
    F(gtk_window_set_position) F(gtk_window_present) F(gtk_widget_show_all) F(gtk_widget_destroy) F(gtk_widget_set_sensitive) \
    F(gtk_widget_get_sensitive) F(gtk_widget_set_margin_top) F(gtk_widget_set_can_default) F(gtk_widget_grab_default) \
    F(gtk_widget_get_style_context) F(gtk_style_context_add_class) F(gtk_box_new) F(gtk_box_pack_start) F(gtk_box_pack_end) \
    F(gtk_container_add) F(gtk_container_set_border_width) F(gtk_label_new) F(gtk_label_set_markup) F(gtk_label_set_text) \
    F(gtk_label_set_xalign) F(gtk_label_set_line_wrap) F(gtk_label_set_max_width_chars) F(gtk_label_set_width_chars) \
    F(gtk_label_set_ellipsize) F(gtk_label_set_selectable) F(gtk_button_new_with_mnemonic) F(gtk_button_new_with_label) \
    F(gtk_progress_bar_new) F(gtk_progress_bar_set_fraction) F(gtk_file_chooser_native_new) F(gtk_native_dialog_run) \
    F(gtk_file_chooser_get_filename) F(gtk_file_chooser_add_filter) F(gtk_file_filter_new) F(gtk_file_filter_set_name) \
    F(gtk_file_filter_add_pattern) F(gtk_message_dialog_new) F(gtk_message_dialog_format_secondary_text) F(gtk_dialog_run) \
    F(gtk_main_iteration_do) F(gtk_events_pending) \
    F(g_signal_connect_data) F(g_object_unref) F(g_free) F(g_markup_printf_escaped) F(g_idle_add) \
    F(g_set_prgname)
#define DECLARE(f) static __typeof__(f) *p_##f;
GTK_NAMES(DECLARE)

static int gtk_there(void)
{
    void *h = dlopen("libgtk-3.so.0", RTLD_NOW | RTLD_GLOBAL);      /* (it brings GLib) */
    if (!h)
        return 0;
#define FIND(f) if (!(p_##f = (__typeof__(f) *)dlsym(h, #f))) { fprintf(stderr, "setup: GTK has no %s\n", #f); return 0; }
    GTK_NAMES(FIND)
    return 1;
}
#define gtk_init_check p_gtk_init_check
#define gtk_window_new p_gtk_window_new
#define gtk_window_set_title p_gtk_window_set_title
#define gtk_window_set_default_size p_gtk_window_set_default_size
#define gtk_window_set_icon_from_file p_gtk_window_set_icon_from_file
#define gtk_window_set_position p_gtk_window_set_position
#define gtk_window_present p_gtk_window_present
#define gtk_widget_show_all p_gtk_widget_show_all
#define gtk_widget_destroy p_gtk_widget_destroy
#define gtk_widget_set_sensitive p_gtk_widget_set_sensitive
#define gtk_widget_get_sensitive p_gtk_widget_get_sensitive
#define gtk_widget_set_margin_top p_gtk_widget_set_margin_top
#define gtk_widget_set_can_default p_gtk_widget_set_can_default
#define gtk_widget_grab_default p_gtk_widget_grab_default
#define gtk_widget_get_style_context p_gtk_widget_get_style_context
#define gtk_style_context_add_class p_gtk_style_context_add_class
#define gtk_box_new p_gtk_box_new
#define gtk_box_pack_start p_gtk_box_pack_start
#define gtk_box_pack_end p_gtk_box_pack_end
#define gtk_container_add p_gtk_container_add
#define gtk_container_set_border_width p_gtk_container_set_border_width
#define gtk_label_new p_gtk_label_new
#define gtk_label_set_markup p_gtk_label_set_markup
#define gtk_label_set_text p_gtk_label_set_text
#define gtk_label_set_xalign p_gtk_label_set_xalign
#define gtk_label_set_line_wrap p_gtk_label_set_line_wrap
#define gtk_label_set_max_width_chars p_gtk_label_set_max_width_chars
#define gtk_label_set_width_chars p_gtk_label_set_width_chars
#define gtk_label_set_ellipsize p_gtk_label_set_ellipsize
#define gtk_label_set_selectable p_gtk_label_set_selectable
#define gtk_button_new_with_mnemonic p_gtk_button_new_with_mnemonic
#define gtk_button_new_with_label p_gtk_button_new_with_label
#define gtk_progress_bar_new p_gtk_progress_bar_new
#define gtk_progress_bar_set_fraction p_gtk_progress_bar_set_fraction
#define gtk_file_chooser_native_new p_gtk_file_chooser_native_new
#define gtk_native_dialog_run p_gtk_native_dialog_run
#define gtk_file_chooser_get_filename p_gtk_file_chooser_get_filename
#define gtk_file_chooser_add_filter p_gtk_file_chooser_add_filter
#define gtk_file_filter_new p_gtk_file_filter_new
#define gtk_file_filter_set_name p_gtk_file_filter_set_name
#define gtk_file_filter_add_pattern p_gtk_file_filter_add_pattern
#define gtk_message_dialog_new p_gtk_message_dialog_new
#define gtk_message_dialog_format_secondary_text p_gtk_message_dialog_format_secondary_text
#define gtk_dialog_run p_gtk_dialog_run
#define gtk_main_iteration_do p_gtk_main_iteration_do
#define gtk_events_pending p_gtk_events_pending
#define g_signal_connect_data p_g_signal_connect_data
#define g_object_unref p_g_object_unref
#undef g_free
#define g_free p_g_free
#define g_markup_printf_escaped p_g_markup_printf_escaped
#define g_idle_add p_g_idle_add
#define g_set_prgname p_g_set_prgname

static GtkWidget *s_win, *s_page, *s_bar, *s_status, *s_go, *s_cancel_btn, *s_line[SETUP_ROMS];
static int s_why, s_working, s_leaving, s_answer;       /* s_answer: -1 while it is open */
static char s_rom[SETUP_ROMS][4096];
static int s_checking[SETUP_ROMS], s_checked[SETUP_ROMS];       /* checks running; s_check is s_rom's */
static setup_check s_check[SETUP_ROMS];
static volatile int s_cancel;
static char s_err[1024];
static int s_ok;

/* ---- the folders ----------------------------------------------------------------------------- */
const char *setup_beside(void)
{
    static char here[4096];
    ssize_t k;
    char *s;
    if (here[0])
        return here;
    k = readlink("/proc/self/exe", here, sizeof here - 1);
    if (k <= 0)
        return NULL;
    here[k] = 0;
    if ((s = strrchr(here, '/')) != NULL)
        *s = 0;
    return here;
}

const char *setup_home(void) { return host_own_dir(); }

/* ---- layout ------------------------------------------------------------------------------------- */
static void clear_page(void)
{
    if (s_page)
        gtk_widget_destroy(s_page);
    s_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(s_page), 24);
    gtk_container_add(GTK_CONTAINER(s_win), s_page);
    s_bar = s_status = s_go = s_cancel_btn = NULL;
    memset(s_line, 0, sizeof s_line);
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

static void put(GtkWidget *w) { gtk_box_pack_start(GTK_BOX(s_page), w, FALSE, FALSE, 0); }

static GtkWidget *say(const char *format, const char *s, int wrap)
{
    char *m = g_markup_printf_escaped(format, s);
    GtkWidget *l = label(m, wrap);
    g_free(m);
    put(l);
    return l;
}
#define TITLE "<span size='x-large' weight='bold'>%s</span>"

/* the buttons' row, at the bottom right; its buttons are added from the right */
static GtkWidget *buttons(void)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(s_page), gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(s_page), row, FALSE, FALSE, 0);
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

static void thread(void *(*fn)(void *), void *arg, size_t stack)
{
    pthread_attr_t a;
    pthread_t t;
    pthread_attr_init(&a);
    if (stack)
        pthread_attr_setstacksize(&a, stack);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_create(&t, &a, fn, arg);
    pthread_attr_destroy(&a);
}

static void message(GtkMessageType type, const char *head, const char *body)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(s_win), GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", head);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(m), "%s", body);
    gtk_dialog_run(GTK_DIALOG(m));
    gtk_widget_destroy(m);
}

/* ---- 1: the ROMs ------------------------------------------------------------------------------------ */
static void setup(int why);

/* the ROMs' lines and the button, as things stand */
static void show_roms(void)
{
    int i, all = 1;
    for (i = 0; i < SETUP_ROMS; i++) {
        const setup_check *c = &s_check[i];
        const char *name = strrchr(s_rom[i], '/') ? strrchr(s_rom[i], '/') + 1 : s_rom[i];
        char *m;
        all = all && s_checked[i] && c->ok && !s_checking[i];
        if (!s_line[i] || !s_rom[i][0])
            continue;
        if (!s_checked[i])
            m = g_markup_printf_escaped("<tt>%s: checking...</tt>", name);
        else
            m = g_markup_printf_escaped("<tt>%s\nYour file's MD5  %s  </tt><span foreground='%s'>%s</span>\n%s", name, c->md5,
                                        c->ok ? "#2a9d4a" : "#d03030", c->ok ? "✓ matches" : "✗ does not match", c->note);
        gtk_label_set_markup(GTK_LABEL(s_line[i]), m);
        g_free(m);
    }
    if (s_go)
        gtk_widget_set_sensitive(s_go, all);
}

typedef struct check_job { int which; char path[4096]; setup_check c; } check_job;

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
    if (getenv("DKR_SNAPSHOT") && s_go && gtk_widget_get_sensitive(s_go))
        setup(SETUP_ASK);
    return G_SOURCE_REMOVE;
}

static void *check_thread(void *p)
{
    check_job *j = p;
    setup_check_rom(j->which, j->path, &j->c);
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
    thread(check_thread, j, 0);
}

static void on_pick(GtkButton *b, gpointer p)
{
    static const char *const pats[SETUP_ROMS][6] = { { "*.z64", "*.v64", "*.n64", "*.Z64", "*.V64", "*.N64" }, { "*.nds", "*.NDS" } };
    int which = GPOINTER_TO_INT(p), i;
    GtkFileChooserNative *d = gtk_file_chooser_native_new("Choose your ROM", GTK_WINDOW(s_win), GTK_FILE_CHOOSER_ACTION_OPEN, "_Choose", "_Cancel");
    GtkFileFilter *f = gtk_file_filter_new(), *all = gtk_file_filter_new();
    (void)b;
    gtk_file_filter_set_name(f, which == SETUP_DS ? "DS ROM (.nds)" : "N64 ROM (.z64, .v64, .n64)");
    for (i = 0; i < 6 && pats[which][i]; i++)
        gtk_file_filter_add_pattern(f, pats[which][i]);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
    gtk_file_filter_set_name(all, "All files");
    gtk_file_filter_add_pattern(all, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), all);
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        if (path) {
            snprintf(s_rom[which], sizeof s_rom[which], "%s", path);
            g_free(path);
            start_check(which);
        }
    }
    g_object_unref(d);
}

static void on_go(void) { setup(SETUP_ASK); }
static void on_play(void) { s_answer = 1; }

/* the window closed: a setup under way is stopped first, and cleans up after itself */
static void stop(void)
{
    s_cancel = 1;
    if (s_cancel_btn)
        gtk_widget_set_sensitive(s_cancel_btn, FALSE);
    if (s_status)
        gtk_label_set_text(GTK_LABEL(s_status), "Stopping...");
}

static void leave(void)
{
    if (s_working) {
        s_leaving = 1;
        stop();
    } else {
        s_answer = 0;
    }
}
static gboolean on_close(void) { leave(); return TRUE; }

static void page_ask(void)
{
    GtkWidget *r;
    int i;
    clear_page();
    say(TITLE, SETUP_ASK_TITLE, 0);
    say("%s", SETUP_ASK_TEXT, 1);
    for (i = 0; i < SETUP_ROMS; i++) {
        GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *c = gtk_button_new_with_label("Choose...");
        char *m = g_markup_printf_escaped("<b>%s</b>", setup_rom_title[i]);
        gtk_box_pack_start(GTK_BOX(h), label(m, 0), TRUE, TRUE, 0);
        g_free(m);
        g_signal_connect(c, "clicked", G_CALLBACK(on_pick), GINT_TO_POINTER(i));
        gtk_box_pack_end(GTK_BOX(h), c, FALSE, FALSE, 0);
        gtk_widget_set_margin_top(h, 12);
        put(h);
        say("<tt>Expected MD5  %s</tt>", setup_rom_md5[i], 0);
        s_line[i] = say("<tt>%s</tt>", "No file chosen", 1);
    }
    r = buttons();
    s_go = button(r, "_Set Up", G_CALLBACK(on_go), 1);
    button(r, "_Quit", G_CALLBACK(leave), 0);
    gtk_widget_show_all(s_win);
    for (i = 0; i < SETUP_ROMS; i++)
        if (s_rom[i][0] && !s_checked[i] && !s_checking[i])
            start_check(i);
    show_roms();
}

/* ---- 2: the data -------------------------------------------------------------------------------------- */
static pthread_mutex_t s_pm = PTHREAD_MUTEX_INITIALIZER;        /* over the three below */
static double s_fraction;
static char s_status_text[256];
static int s_queued;

static gboolean progressed(gpointer p)
{
    (void)p;
    pthread_mutex_lock(&s_pm);
    s_queued = 0;
    if (s_bar)
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(s_bar), s_fraction);
    if (s_status && !s_cancel)
        gtk_label_set_text(GTK_LABEL(s_status), s_status_text);
    pthread_mutex_unlock(&s_pm);
    return G_SOURCE_REMOVE;
}

static void progress(void *ctx, double f, const char *s)
{
    (void)ctx;
    pthread_mutex_lock(&s_pm);
    s_fraction = f;
    if (s)
        snprintf(s_status_text, sizeof s_status_text, "%s", s);
    if (!s_queued) {
        s_queued = 1;
        g_idle_add(progressed, NULL);
    }
    pthread_mutex_unlock(&s_pm);
}

static gboolean done(gpointer p);

static void *work_thread(void *p)
{
    const char *rom[SETUP_ROMS] = { s_rom[SETUP_N64], s_rom[SETUP_DS] };
    (void)p;
    s_ok = setup_work(s_why, rom, progress, NULL, &s_cancel, s_err, sizeof s_err);
    g_idle_add(done, NULL);
    return NULL;
}

static void setup(int why)
{
    s_why = why;
    s_cancel = 0;
    s_working = 1;
    clear_page();
    say(TITLE, why == SETUP_ASK ? SETUP_WORK_TITLE : SETUP_AGAIN_TITLE, 0);
    s_bar = gtk_progress_bar_new();
    gtk_widget_set_margin_top(s_bar, 20);
    put(s_bar);
    s_status = say("%s", "Starting", 1);
    if (why == SETUP_ASK)
        s_cancel_btn = button(buttons(), "_Cancel", G_CALLBACK(stop), 0);
    gtk_widget_show_all(s_win);
    thread(work_thread, NULL, SETUP_STACK);
}

/* ---- 3: the result --------------------------------------------------------------------------------------- */
/* The game starts no other program, and a release cannot: the calls that do are in SDL (its processes, its web pages: the
 * game uses it for its window, sound and controllers alone), and are answered here. Hidden: GTK's own are the system's */
#define HERE __attribute__((visibility("hidden")))
HERE pid_t vfork(void) { errno = ENOSYS; return -1; }
HERE pid_t fork(void) { errno = ENOSYS; return -1; }
HERE int posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *acts, const posix_spawnattr_t *attr,
                      char *const argv[], char *const envp[])
{
    (void)pid, (void)file, (void)acts, (void)attr, (void)argv, (void)envp;
    return ENOSYS;
}

/* the game among the player's applications: a desktop entry for where this folder is */
static int add_apps(void)
{
    char dir[4200], file[4300], exe[4200], quoted[8500];
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME"), *p;
    char *q = quoted;
    FILE *f;
    int ok;
    if (data && data[0] == '/')
        snprintf(dir, sizeof dir, "%s/applications", data);
    else if (home && home[0])
        snprintf(dir, sizeof dir, "%s/.local/share/applications", home);
    else
        return 0;
    setup_join(file, sizeof file, dir, "diddykongracing.desktop");
    setup_join(exe, sizeof exe, setup_beside(), "diddykongracing");
    for (p = exe; *p; p++) {                    /* (as the entry's rules have it) */
        if (strchr("\"`$\\", *p))
            *q++ = '\\';
        if (*p == '%')
            *q++ = '%';
        *q++ = *p;
    }
    *q = 0;
    if (!setup_mkdirs(dir) || !(f = setup_fopen(file, "w")))
        return 0;
    fprintf(f, "[Desktop Entry]\nType=Application\nName=" SETUP_PRODUCT "\nExec=\"%s\"\nIcon=%s/icon.png\nCategories=Game;ArcadeGame;\n"
               "StartupWMClass=diddykongracing\nTerminal=false\n", quoted, setup_beside());
    ok = !ferror(f);
    return (fclose(f) == 0) & ok;
}

static void on_add_apps(GtkButton *b)
{
    if (add_apps()) {
        message(GTK_MESSAGE_INFO, SETUP_PRODUCT " is in your applications",
                "Find it in your desktop's menu. In Steam: Games, Add a Non-Steam Game to My Library, then tick it.");
        gtk_widget_set_sensitive(GTK_WIDGET(b), FALSE);
    } else {
        message(GTK_MESSAGE_ERROR, "It could not be added to your applications", "Is your home folder writable?");
    }
}

static gboolean done(gpointer p)
{
    GtkWidget *r;
    (void)p;
    s_working = 0;
    if (s_leaving) {
        s_answer = 0;
    } else if (s_ok && s_why != SETUP_ASK) {
        s_answer = 1;
    } else if (s_ok) {
        clear_page();
        say(TITLE, SETUP_DONE_TITLE, 0);
        say("<b>%s</b>", SETUP_DONE_TEXT, 1);
        say("%s", "New versions of the game do not need them either. The game's data is in this folder:", 1);
        r = say("<tt>%s</tt>", setup_data_dir(), 0);
        gtk_label_set_ellipsize(GTK_LABEL(r), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_selectable(GTK_LABEL(r), TRUE);
        say("%s", "Your saves and settings are in this one. Deleting it deletes them:", 1);
        r = say("<tt>%s</tt>", host_save_dir(), 0);
        gtk_label_set_ellipsize(GTK_LABEL(r), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_selectable(GTK_LABEL(r), TRUE);
        say("%s", "Alt+Enter or F11 switches to full screen and back. Game controllers work as they are connected, up to four; on the "
            "keyboard, the arrows steer, X drives, Z brakes, C uses the item, Space hops and Return pauses. Escape opens the menu "
            "that changes them.", 1);
        say("%s", "Add to Applications puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it (on a Steam Deck, it "
            "then plays in Game Mode).", 1);
        r = buttons();
        button(r, "_Play", G_CALLBACK(on_play), 1);
        button(r, "_Add to Applications", G_CALLBACK(on_add_apps), 0);
        button(r, "_Quit", G_CALLBACK(leave), 0);
        gtk_widget_show_all(s_win);
    } else if (s_cancel) {
        page_ask();
    } else {
        clear_page();
        say(TITLE, SETUP_FAIL_TITLE, 0);
        say("<span foreground='#d03030'>%s</span>", s_err, 1);
        r = buttons();
        button(r, s_why == SETUP_ASK ? "_Back" : "_Choose ROMs", G_CALLBACK(page_ask), 1);
        button(r, "_Quit", G_CALLBACK(leave), 0);
        gtk_widget_show_all(s_win);
    }
    return G_SOURCE_REMOVE;
}

/* ---- the window ---------------------------------------------------------------------------------------------- */
int host_setup(int why)
{
    char icon[4200];
    int i;
    if (!gtk_there() || !gtk_init_check(NULL, NULL)) {
        if (why != SETUP_ASK)                   /* (nothing to ask for) */
            return setup_plain(why);
        fprintf(stderr, "setup: GTK 3 and a display are needed to choose the ROMs\n");
        host_message_box("The first launch asks for your ROMs in a window that needs GTK 3. Install your system's package for it (libgtk-3-0, "
                         "gtk3) and start the game again.", SETUP_PRODUCT);
        return 0;
    }
    g_set_prgname("diddykongracing");
    for (i = 0; i < SETUP_ROMS; i++)
        if (setup_given[i] && !realpath(setup_given[i], s_rom[i]))
            snprintf(s_rom[i], sizeof s_rom[i], "%s", setup_given[i]);
    s_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(s_win), SETUP_PRODUCT);
    gtk_window_set_default_size(GTK_WINDOW(s_win), 660, 540);
    gtk_window_set_position(GTK_WINDOW(s_win), GTK_WIN_POS_CENTER);
    if (setup_beside()) {
        setup_join(icon, sizeof icon, setup_beside(), "icon.png");
        gtk_window_set_icon_from_file(GTK_WINDOW(s_win), icon, NULL);
    }
    g_signal_connect(s_win, "delete-event", G_CALLBACK(on_close), NULL);
    s_answer = -1;
    if (why != SETUP_ASK)
        setup(why);
    else
        page_ask();
    gtk_window_present(GTK_WINDOW(s_win));
    while (s_answer < 0)
        gtk_main_iteration_do(TRUE);
    gtk_widget_destroy(s_win);
    while (gtk_events_pending())                /* (it goes from the screen before the game's comes) */
        gtk_main_iteration_do(FALSE);
    return s_answer;
}
