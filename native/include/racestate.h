/* racestate.h: puts the variables of the file that is compiled into the race's memory: the one piece
 * that a network race copies every tick and puts back when it has to run ticks again
 * (src/net/racestate.c). build.sh has the compiler read this before every file of src that
 * tools/outside.txt does not name.
 */
#ifndef RACESTATE_H
#define RACESTATE_H

/* The two sections: variables that start out zero, and those with a value */
#ifdef __APPLE__
#define RACE_ZERO "__DATA,__dkrracez"
#define RACE_DATA "__DATA,__dkrraced"
#pragma clang section bss = "__DATA,__dkrracez" data = "__DATA,__dkrraced"
#else
#define RACE_ZERO "dkrracez"
#define RACE_DATA "dkrraced"
#pragma clang section bss = "dkrracez" data = "dkrraced"
#endif

#endif
