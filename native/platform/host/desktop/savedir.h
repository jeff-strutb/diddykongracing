/* savedir.h: the saves of a game on a computer, in the game's own folder (savedir.c) */
#ifndef DKR_SAVEDIR_H
#define DKR_SAVEDIR_H
/* game: the game's own folder, made if need be; own: the player's own folder of the system. DKR_SAVEDIR names another */
const char *desktop_save_dir(const char *game, const char *own);
#endif
