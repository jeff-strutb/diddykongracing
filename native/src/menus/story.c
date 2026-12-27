/* story.c: the film that tells how the story begins, before the genie's welcome of a new game. It is of the
 * Nintendo DS cartridge (film.h), and there is none without it. That console wrote what is said on its
 * second screen; here it stands over the picture as the subtitles do.
 *
 * A clip is black for a moment, comes out of black, and goes back to it before its end; the film runs on
 * all the while. The next begins behind it. A button ends it all. */
#include "menuscreens.h"
#include "film.h"
#include "textures.h"
#include "font.h"

#define TICKS_A_PICTURE (60 / FILM_RATE)
#define FADE_TICKS 30
#define BLACK_TICKS 16                  /* before a clip comes out of black, and after it went there */
#define LAST_PICTURES 9                 /* of a clip: with so many left it fades */
#define TICKS_A_LETTER 2                /* how long a line takes to be written there */
#define LEAVE_TICKS 30

#define FILM_FOV 42.66f                 /* up and down, in a picture of 4:3 */
#define FILM_NEAR 0.5f
#define FILM_FAR 600.0f
#define FINE 512.0f                     /* units of a vertex that bones move, for one of theirs */
#define RADIANS (2.0f * 3.14159265f / FILM_TURN)

#define COLOUR_FILM 0x00FF00FF
#define DRAW_FILM 0x8000003             /* against the depth, with smooth edges, without fog */

#define KEY_SCENE 0                     /* the parts have the numbers behind it */

/* what is said */
#define LINE_WINDOW 6
#define LINE_FONT 1
#define LINE_LEFT 32
#define LINE_RIGHT 288
#define LINE_BOTTOM 222
#define LINE_HEIGHT 14
#define LINE_ROOM 6                     /* above and below them */
#define LINE_ROWS 4
#define LINE_FADE 32                    /* a tick, of 256 */

typedef struct Placed {                 /* a bone in the world: rows, and where it is */
    f32 m[4][3];
} Placed;

static const Film *sFilm;
static Texture **sTextures[FILM_CLIPS][FILM_PARTS + 1];     /* of each part, the scene's behind the last */
static Vertex *sVertices;               /* those that bones move, of all parts */
static Placed *sBones;
static s32 sClip;
static s32 sTick;                       /* of the clip */
static s32 sSerial;                     /* counts clips: nothing of one is blended with the one before */
static s32 sFading;                     /* 1: the clip goes to black */
static s32 sLeave;                      /* ticks until the screen is left, 0: it is not */
static s32 sLine;                       /* the one that is shown */
static s32 sLineTicks;                  /* how long */
static s32 sBlinkTicks[FILM_PARTS + 1];             /* of each part: since its eyes began to shut; below 0 they wait */
static u32 sRandom;
static char sRows[LINE_ROWS][64];
static s32 sRowCount;

static Transition sFadeOut = { 0, 0, 0, 0, FADE_TICKS, 0xFFFF };
static Transition sFadeIn = { 0x80, 0, 0, 0, FADE_TICKS, 0 };

/* storyIsThere: whether the game was made with the film */
s32 storyIsThere(void) {
    return packCount(PACK_FILM) > 0;
}

/* modelOf: a clip's part, or its scene when the number is one more than the last */
static const FilmModel *modelOf(const FilmClip *clip, s32 part) {
    return part == clip->partCount ? clip->scene : clip->parts[part].model;
}

/* lineShow: breaks a line of the film into rows as wide as the box */
static void lineShow(s32 line) {
    const char *from;
    s32 length;
    s32 i;

    sLine = line;
    sLineTicks = 0;
    sRowCount = 0;
    from = sFilm->lines[menuLanguage()][line];
    while (*from != 0 && sRowCount < LINE_ROWS) {
        length = 0;
        for (i = 1; i < (s32) sizeof(sRows[0]) && from[i - 1] != 0; i++) {
            if (from[i] == ' ' || from[i] == 0) {
                memcpy(sRows[sRowCount], from, i);
                sRows[sRowCount][i] = 0;
                if (length != 0 && fontTextWidth(sRows[sRowCount], 0, LINE_FONT) > LINE_RIGHT - LINE_LEFT - 16) {
                    break;
                }
                length = i;
            }
        }
        if (length == 0) {
            break;
        }
        sRows[sRowCount++][length] = 0;
        from += length;
        while (*from == ' ') {
            from++;
        }
    }
}

/* lineDraw: writes it into the subtitles' window, each row in white and black behind it */
static void lineDraw(void) {
    s32 opacity;
    s32 height;
    s32 y;
    s32 i;

    opacity = MIN(sLineTicks * LINE_FADE, 256);
    height = sRowCount * LINE_HEIGHT + LINE_ROOM;
    textWindowClear(LINE_WINDOW);
    textWindowSetBox(LINE_WINDOW, LINE_LEFT, LINE_BOTTOM - height, LINE_RIGHT, LINE_BOTTOM);
    textWindowSetFill(LINE_WINDOW, 64, 96, 96, opacity * 160 >> 8);
    textWindowSetBackColour(LINE_WINDOW, 0, 0, 0, 0);
    textWindowSetFont(LINE_WINDOW, LINE_FONT);
    y = LINE_ROOM / 2 + 1;
    for (i = 0; i < sRowCount; i++) {
        textWindowSetColour(LINE_WINDOW, 255, 255, 255, 255, opacity * 255 >> 8);
        textWindowAdd(LINE_WINDOW, (LINE_RIGHT - LINE_LEFT) / 2, y, sRows[i], 1, ALIGN_MIDDLE_X);
        textWindowSetColour(LINE_WINDOW, 0, 0, 0, 255, opacity * 255 >> 8);
        textWindowAdd(LINE_WINDOW, (LINE_RIGHT - LINE_LEFT) / 2 + 1, y + 1, sRows[i], 1, ALIGN_MIDDLE_X);
        y += LINE_HEIGHT;
    }
    textWindowShow(LINE_WINDOW);
}

/* lineUpdate: a line that has stood its time is followed by the next, unless that waits for its clip */
static void lineUpdate(s32 ticks) {
    s32 letters;

    sLineTicks += ticks;
    letters = strlen(sFilm->lines[menuLanguage()][sLine]);
    if (sFilm->waits[sLine] >= 0 && sLine + 1 < FILM_LINES && !(sClip + 1 < FILM_CLIPS && sFilm->clips[sClip + 1].line == sLine + 1)
        && sLineTicks >= letters * TICKS_A_LETTER + sFilm->waits[sLine]) {
        lineShow(sLine + 1);
    }
}

/* clipBegin: the next clip, black at first */
static void clipBegin(s32 number) {
    s32 i;

    sClip = number;
    sTick = 0;
    sFading = FALSE;
    sSerial++;
    for (i = 0; i <= FILM_PARTS; i++) {
        sBlinkTicks[i] = 0;
    }
    lineShow(sFilm->clips[number].line);
}

/* storyInit: loads all the film needs */
void storyInit(void) {
    const FilmClip *clip;
    const FilmModel *model;
    s32 vertices;
    s32 most;
    s32 bones;
    s32 i;
    s32 j;
    s32 k;

    menuChangeScene(-1, -1, 0);
    sFilm = packFile(PACK_FILM, 0);
    musicUnlock();
    musicPlay(sFilm->tune);
    musicFadeCancel();
    most = 0;
    bones = 0;
    for (i = 0; i < FILM_CLIPS; i++) {
        clip = &sFilm->clips[i];
        vertices = 0;
        for (j = 0; j <= clip->partCount; j++) {
            model = modelOf(clip, j);
            vertices += j < clip->partCount ? model->vertexCount : 0;
            sTextures[i][j] = memAllocSafe((model->textureCount + FILM_BLINKS) * sizeof(Texture *), COLOUR_FILM);
            for (k = 0; k < model->textureCount; k++) {
                sTextures[i][j][k] = textureLoad(ID_2D | model->textures[k]);
            }
            for (; k < model->textureCount + FILM_BLINKS; k++) {
                sTextures[i][j][k] = model->blinkTexture < 0 ? NULL : textureLoad(ID_2D | model->blinks[k - model->textureCount]);
            }
        }
        most = MAX(most, vertices);
        bones = MAX(bones, clip->bones);
    }
    sVertices = memAllocSafe(most * sizeof(Vertex), COLOUR_FILM);
    sBones = memAllocSafe(bones * sizeof(Placed), COLOUR_FILM);
    fontLoad(LINE_FONT);
    sLeave = 0;
    sRandom = 1;
    transitionBegin(&sFadeOut);
    clipBegin(0);
}

/* storyFree: gives it back */
void storyFree(void) {
    const FilmClip *clip;
    const FilmModel *model;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < FILM_CLIPS; i++) {
        clip = &sFilm->clips[i];
        for (j = 0; j <= clip->partCount; j++) {
            model = modelOf(clip, j);
            for (k = 0; k < model->textureCount + FILM_BLINKS; k++) {
                if (sTextures[i][j][k] != NULL) {
                    textureFree(sTextures[i][j][k]);
                }
            }
            memFree(sTextures[i][j]);
        }
    }
    memFree(sVertices);
    memFree(sBones);
    fontFree(LINE_FONT);
    textWindowHide(LINE_WINDOW);
    textWindowClear(LINE_WINDOW);
}

/* between: the way of an angle between two pictures, by the shorter side */
static f32 between(f32 from, f32 to, f32 part) {
    f32 way;

    way = to - from;
    way -= FILM_TURN * floorf(way / FILM_TURN + 0.5f);
    return (from + way * part) * RADIANS;
}

/* turned: the rows of three angles, about z, then x, then y */
static void turned(const f32 *angle, f32 m[4][3]) {
    f32 sx;
    f32 cx;
    f32 sy;
    f32 cy;
    f32 sz;
    f32 cz;

    sx = sinf(angle[0]);
    cx = cosf(angle[0]);
    sy = sinf(angle[1]);
    cy = cosf(angle[1]);
    sz = sinf(angle[2]);
    cz = cosf(angle[2]);
    m[0][0] = cy * cz;
    m[0][1] = cy * sz;
    m[0][2] = -sy;
    m[1][0] = sx * sy * cz - cx * sz;
    m[1][1] = sx * sy * sz + cx * cz;
    m[1][2] = sx * cy;
    m[2][0] = cx * sy * cz + sx * sz;
    m[2][1] = cx * sy * sz - sx * cz;
    m[2][2] = cx * cy;
}

/* along: a place a bone has, in what the bone is in */
static void along(const Placed *bone, const f32 *at, f32 *to) {
    s32 i;

    for (i = 0; i < 3; i++) {
        to[i] = at[0] * bone->m[0][i] + at[1] * bone->m[1][i] + at[2] * bone->m[2][i] + bone->m[3][i];
    }
}

/* bonesPlace: where all bones are at a moment between two pictures. The camera's stays as it is turned */
static void bonesPlace(const FilmClip *clip, s32 picture, f32 part) {
    const FilmPose *from;
    const FilmPose *to;
    Placed own;
    Placed *parent;
    f32 angle[3];
    s32 i;
    s32 j;
    s32 k;

    from = &clip->poses[picture * clip->bones];
    to = &clip->poses[MIN(picture + 1, clip->frames - 1) * clip->bones];
    for (i = 0; i < clip->bones; i++, from++, to++) {
        for (j = 0; j < 3; j++) {
            angle[j] = between(from->angle[j], to->angle[j], part);
        }
        turned(angle, own.m);
        for (j = 0; j < 3; j++) {
            own.m[3][j] = from->place[j] + (to->place[j] - from->place[j]) * part;
            for (k = 0; k < 3 && i != clip->camera; k++) {
                own.m[j][k] *= from->scale[j] + (to->scale[j] - from->scale[j]) * part;
            }
        }
        if (clip->parents[i] < 0 || i == clip->camera) {
            sBones[i] = own;
            continue;
        }
        parent = &sBones[clip->parents[i]];
        along(parent, own.m[3], sBones[i].m[3]);
        for (j = 0; j < 3; j++) {
            for (k = 0; k < 3; k++) {
                sBones[i].m[j][k] = own.m[j][0] * parent->m[0][k] + own.m[j][1] * parent->m[1][k] + own.m[j][2] * parent->m[2][k];
            }
        }
    }
}

/* viewOf: the matrix of what the camera sees: it stands at its bone and looks against that one's third row */
static void viewOf(const Placed *camera, MtxF view) {
    s32 i;
    s32 j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            view[i][j] = camera->m[j][i];
        }
        view[i][3] = 0.0f;
        view[3][i] = -(camera->m[3][0] * camera->m[i][0] + camera->m[3][1] * camera->m[i][1] + camera->m[3][2] * camera->m[i][2]);
    }
    view[3][3] = 1.0f;
}

/* blinkOf: which picture of its eyes a part shows: it shuts and opens them, and waits up to four seconds */
static s32 blinkOf(s32 part, s32 ticks) {
    f32 at;

    sBlinkTicks[part] += ticks;
    if (sBlinkTicks[part] < 0) {
        return 0;
    }
    at = sBlinkTicks[part] * (0.35f / 2);
    if (at < FILM_BLINKS - 1) {
        return (s32) at;
    }
    at = 2 * (FILM_BLINKS - 1) - at;
    if (at > 0.0f) {
        return (s32) at;
    }
    sRandom = sRandom * 1103515245 + 12345;
    sBlinkTicks[part] = -(s32) ((sRandom >> 16) % 220);
    return 0;
}

/* modelDraw: one model of the clip; clear: its batches that are, else the others */
static void modelDraw(const FilmModel *model, Texture **textures, const Vertex *vertices, s32 eyes, s32 clear) {
    const FilmBatch *batch;
    Texture *texture;
    s32 i;

    for (i = 0; i < model->batchCount; i++) {
        batch = &model->batches[i];
        if (batch->clear != clear) {
            continue;
        }
        texture = NULL;
        if (batch->texture >= 0) {
            texture = textures[batch->texture == model->blinkTexture ? model->textureCount + eyes : batch->texture];
        }
        textureSetFrame(&gMenuDlist, texture, DRAW_FILM, 0);
        gSPVertices(gMenuDlist++, vertices + batch->vertex, batch[1].vertex - batch->vertex);
        gSPTriangles(gMenuDlist++, model->triangles + batch->triangle, batch[1].triangle - batch->triangle, texture != NULL);
    }
}

/* fine: a length as a moved vertex has it */
static s16 fine(f32 length) {
    return MAX(-32767.0f, MIN(32767.0f, floorf(length * FINE + 0.5f)));
}

/* partPlace: moves a part's vertices with their bones, about its first one, whose place its matrix has */
static void partPlace(const FilmPart *part, Vertex *to, MtxF m) {
    const FilmModel *model;
    const Placed *bones;
    f32 at[3];
    f32 moved[3];
    s32 i;

    model = part->model;
    bones = &sBones[part->bone];
    for (i = 0; i < model->vertexCount; i++) {
        at[0] = (f32) model->vertices[i].x / model->unit;
        at[1] = (f32) model->vertices[i].y / model->unit;
        at[2] = (f32) model->vertices[i].z / model->unit;
        along(&bones[model->bones[i]], at, moved);
        to[i] = model->vertices[i];
        to[i].x = fine(moved[0] - bones->m[3][0]);
        to[i].y = fine(moved[1] - bones->m[3][1]);
        to[i].z = fine(moved[2] - bones->m[3][2]);
    }
    memset(m, 0, sizeof(MtxF));
    for (i = 0; i < 3; i++) {
        m[i][i] = 1.0f / FINE;
        m[3][i] = bones->m[3][i];
    }
    m[3][3] = 1.0f;
}

/* clipDraw: the clip as it is at this tick: all that is solid to the eye first */
static void clipDraw(s32 ticks) {
    const FilmClip *clip;
    const Vertex *vertices[FILM_PARTS + 1];
    MtxF places[FILM_PARTS + 1];
    MtxF view;
    Vertex *to;
    s32 eyes[FILM_PARTS + 1];
    s32 picture;
    s32 clear;
    s32 i;

    clip = &sFilm->clips[sClip];
    picture = MIN(sTick / TICKS_A_PICTURE, clip->frames - 1);
    bonesPlace(clip, picture, (f32) (sTick % TICKS_A_PICTURE) / TICKS_A_PICTURE);
    to = sVertices;
    for (i = 0; i < clip->partCount; i++) {
        partPlace(&clip->parts[i], to, places[i]);
        vertices[i] = to;
        to += clip->parts[i].model->vertexCount;
        eyes[i] = blinkOf(i, ticks);
    }
    memset(places[i], 0, sizeof(MtxF));
    places[i][0][0] = places[i][1][1] = places[i][2][2] = 1.0f / clip->scene->unit;
    places[i][3][3] = 1.0f;
    vertices[i] = clip->scene->vertices;
    eyes[i] = 0;
    viewOf(&sBones[clip->camera], view);
    cameraDrawFilm(&gMenuDlist, view, FILM_FOV, FILM_NEAR, FILM_FAR);
    for (clear = 0; clear < 2; clear++) {
        for (i = clip->partCount; i >= 0; i--) {
            gxKey(gMenuDlist++, &sFilm, sSerial, (KEY_SCENE + clip->partCount - i) << 1 | clear);
            cameraPutFilm(&gMenuDlist, &gMenuMtx, places[i]);
            modelDraw(modelOf(clip, i), sTextures[sClip][i], vertices[i], eyes[i], clear);
        }
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    drawReset(&gMenuDlist);
    rcpStartDrawing(&gMenuDlist);
}

/* storyLoop: a tick of the film. After it comes what plays after a new game was begun
   entry: ticks; exit: 0 to stay */
s32 storyLoop(s32 updateRate) {
    const FilmClip *clip;
    s32 fadeAt;
    s32 buttons;
    s32 i;

    clip = &sFilm->clips[sClip];
    buttons = 0;
    for (i = 0; i < 4; i++) {
        buttons |= joypadNew(i);
    }
    if (sLeave == 0 && !gMenuIgnoreInput && (buttons & (BUTTONS_ACCEPT | CONT_B))) {
        sLeave = LEAVE_TICKS;
        transitionBegin(&sFadeOut);
        musicFade(-LEAVE_TICKS * 256 / 60);
    }
    gMenuIgnoreInput = 0;
    if (sLeave > 0) {
        sLeave -= updateRate;
        if (sLeave <= 0) {
            storyFree();
            menuOpen(MENU_CUTSCENE);
            return 0;
        }
    }
    fadeAt = (clip->frames - LAST_PICTURES) * TICKS_A_PICTURE;
    if (sLeave == 0) {
        if (sTick < BLACK_TICKS && sTick + updateRate >= BLACK_TICKS) {
            transitionBegin(&sFadeIn);
        }
        if (!sFading && sTick >= fadeAt) {
            sFading = TRUE;
            transitionBegin(&sFadeOut);
            if (sClip == FILM_CLIPS - 1) {
                musicFade(-FADE_TICKS * 256 / 60);
            }
        }
        if (sTick >= fadeAt + FADE_TICKS + BLACK_TICKS) {
            if (sClip == FILM_CLIPS - 1) {
                storyFree();
                menuOpen(MENU_CUTSCENE);
                return 0;
            }
            clipBegin(sClip + 1);
        }
    }
    clipDraw(updateRate);
    lineUpdate(updateRate);
    lineDraw();
    sTick += updateRate;
    return 0;
}
