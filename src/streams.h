/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**  This file contains the  various read-eval-print loops and streams related
**  stuff.  The system depend part is in "sysfiles.c".
*/

#ifndef GAP_STREAMS_H
#define GAP_STREAMS_H

#include "common.h"

/****************************************************************************
**
*F * * * * * * * * * streams and files related functions  * * * * * * * * * *
*/


/****************************************************************************
**
*F  READ_AS_FUNC()  . . . . . . . . . . . . .  read current input as function
**
**  Read the current input as function. The caller is responsible for opening
**  and closing the input.
*/
Obj READ_AS_FUNC(TypInputFile * input);


/****************************************************************************
**
*F  READ_GAP_ROOT( <filename> ) . . .  read from gap root, dyn-load or static
**
**  'READ_GAP_ROOT' tries to find  a file under  the root directory,  it will
**  search all   directories given   in 'SyGapRootPaths',  check  dynamically
**  loadable modules and statically linked modules.
*/
Int READ_GAP_ROOT(const Char * filename);

// READ_ALL_COMMANDS reads a string of GAP statements and executes them
// allowing to capture and process outputs
extern Obj
READ_ALL_COMMANDS(Obj instream, Obj echo, Obj capture, Obj resultCallback);

// Values of the 'status' component of the records of READ_EVAL_COMMANDS and
// READ_EVAL_ONE_COMMAND; exported to GAP under the same names.
enum {
    COMMAND_STATUS_OK = 0,
    COMMAND_STATUS_ERROR = 1,
    COMMAND_STATUS_RETURN = 2,
    COMMAND_STATUS_QUIT = 3,
    COMMAND_STATUS_QQUIT = 4,
    COMMAND_STATUS_EOF = 5,
};

// Values of the 'status' component returned by CHECK_ALL_COMMANDS; exported
// to GAP under the same names.
enum {
    INPUT_COMPLETE = 0,
    INPUT_INCOMPLETE = 1,
    INPUT_ERROR = 2,
};


/****************************************************************************
**
*F * * * * * * * * * * * * * initialize module * * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*F  InitInfoStreams() . . . . . . . . . . . . . . . . table of init functions
*/
StructInitInfo * InitInfoStreams ( void );


#endif // GAP_STREAMS_H
