#ifndef TESTPRINT_H
#define TESTPRINT_H

/* A message of the test version. The game that was sold prints nothing: the name is defined as nothing, so of
   `testPrint("text %d\n", n);` only the brackets are left, and with them the text in .rodata. The ROM still holds
   161 such texts that no code reads, and a few short ones between them, as "FREE". The tests around them leave no
   code of their own but count when the compiler gives out registers. Used only for a text that is in the ROM; what
   a test compares is inferred from its text. */
#define testPrint

#endif
