/* sections.c: where the game's variables lie that are a race's state (include/racestate.h): the
 * linker puts all of them into two sections of the program, and says where those begin and end. */
#include "machine.h"

#ifdef __APPLE__
extern u8 s_zero_start[] __asm("section$start$__DATA$__dkrracez");
extern u8 s_zero_end[] __asm("section$end$__DATA$__dkrracez");
extern u8 s_data_start[] __asm("section$start$__DATA$__dkrraced");
extern u8 s_data_end[] __asm("section$end$__DATA$__dkrraced");
#else
extern u8 s_zero_start[] __asm("__start_dkrracez");
extern u8 s_zero_end[] __asm("__stop_dkrracez");
extern u8 s_data_start[] __asm("__start_dkrraced");
extern u8 s_data_end[] __asm("__stop_dkrraced");
#endif

void MachineRaceVariables(u8 *start[2], size_t size[2])
{
    start[0] = s_zero_start;
    size[0] = (size_t)(s_zero_end - s_zero_start);
    start[1] = s_data_start;
    size[1] = (size_t)(s_data_end - s_data_start);
}
