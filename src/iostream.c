/****************************************************************************
**
**  This file is part of GAP, a system for computational discrete algebra.
**
**  Copyright of GAP belongs to its developers, whose names are too numerous
**  to list here. Please refer to the COPYRIGHT file for details.
**
**  SPDX-License-Identifier: GPL-2.0-or-later
**
**
**  This file will contains the functions for communicating with other
**  processes via ptys and sockets
**
**  The eventual intent is that there will be InputOutputStreams at the GAP
**  level with some API to be defined, and two ways of creating them. One is
**  like Process except that the external process is left running, the other
**  connects as client to a specified socket.
**
**  At this level, we provide the two interfaces separately. For each we have
**  an integer identifier for each open connection, and creation, read and
**  write functions, and possibly some sort of probe function.
**
*/

#include "iostream.h"

#include "bool.h"
#include "error.h"
#include "integer.h"
#include "io.h"
#include "lists.h"
#include "modules.h"
#include "plist.h"
#include "stringobj.h"
#include "sysenv.h"
#include "sysfiles.h"
#include "sysopt.h"

#include "hpc/thread.h"

#include "config.h"

#include <errno.h>

#ifdef SYS_IS_MINGW
#include <fcntl.h>                      // for _O_RDONLY, _O_BINARY
#include <io.h>                         // for _get_osfhandle
#include <signal.h>                     // for SIGTERM, SIGINT
#include <stdlib.h>                     // for malloc, free
#ifndef SIGKILL
#define SIGKILL 9                       // POSIX value, not known to mingw
#endif
#include <string.h>                     // for strlen, strpbrk
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// How a child process ended. At most one of <termSignal> and <execError> is
// nonzero, and <exitCode> is meaningful only if both are zero.
typedef struct {
    UInt4 exitCode;    // Windows exit codes use all 32 bits
    int termSignal;    // signal that killed the child
    int execError;     // errno if the child could not be started
} SyProcessResult;

// the POSIX implementation, on top of fork and pseudo terminals
#if !defined(GAP_DISABLE_SUBPROCESS_CODE) && !defined(SYS_IS_MINGW)

#include <fcntl.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>

#ifdef HAVE_SYS_WAIT_H
#include <sys/wait.h>
#endif

#ifdef HAVE_OPENPTY
  #if defined(HAVE_UTIL_H)
    #include <util.h>     // for openpty() on macOS, OpenBSD and NetBSD
  #elif defined(HAVE_LIBUTIL_H)
    #include <libutil.h>  // for openpty() on FreeBSD
  #elif defined(HAVE_PTY_H)
    #include <pty.h>      // for openpty() on Cygwin, Interix, OSF/1 4 and 5
  #endif
#endif

#ifdef HAVE_SPAWN_H
#define __USE_GNU    // ensures glibc exports posix_spawn_file_actions_addchdir_np
#include <spawn.h>
#endif

#ifdef SYS_IS_CYGWIN32
#include <process.h>
#endif

#ifdef HAVE_SELECT
#include <sys/time.h>
#endif

// LOCKING
// In HPC-GAP, be sure to HashLock PtyIOStreams before accessing any of
// the IOStream related variables, including FreeptyIOStreams

typedef struct {
  pid_t childPID;   // Also used as a link to make a linked free list
  int ptyFD;      // GAP reading from external prog
  int inuse;      /* we need to scan all the "live" structures when we have
                     had SIGCHLD so, for now, we just walk the array for
                     the ones marked in use */
  int changed;    /* set non-zero by the signal handler if our child has
                     done something -- stopped or exited */
  int status;     // status from wait3 -- meaningful only if changed is 1
  int blocked;    // we have already reported a problem, which is still there
  int alive;      /* gets set after waiting for a child actually fails
                     implying that the child has vanished under our noses */
} PtyIOStream;

enum {
    // maximal number of pseudo ttys we will allocate
    MAX_PTYS = 64,

    // maximal length of argument string for CREATE_PTY_IOSTREAM
    MAX_ARGS = 1000
};

static PtyIOStream PtyIOStreams[MAX_PTYS];

// FreePtyIOStreams is the index of the first unused slot of the PtyIOStreams
// array, or else -1 if there is none. The childPID field of each free slot in
// turn is set to the position of the next free slot (or -1), so that the free
// slots form a linked list.
static Int FreePtyIOStreams;

static Int NewStream(void)
{
    Int stream = -1;
    if (FreePtyIOStreams != -1) {
        stream = FreePtyIOStreams;
        FreePtyIOStreams = PtyIOStreams[stream].childPID;
    }
    return stream;
}

static void FreeStream(UInt stream)
{
    PtyIOStreams[stream].childPID = FreePtyIOStreams;
    FreePtyIOStreams = stream;
}

/****************************************************************************
**
*F  SignalChild(<stream>) . .. . . . . . . . . .  interrupt the child process
*/
static void SignalChild(UInt stream, UInt sig)
{
    if (PtyIOStreams[stream].childPID != -1) {
        kill(PtyIOStreams[stream].childPID, sig);
    }
}

/****************************************************************************
**
*F  KillChild(<stream>) . . . . . . . . . . . . . . .  kill the child process
*/
static void KillChild(UInt stream)
{
    if (PtyIOStreams[stream].childPID != -1) {
        close(PtyIOStreams[stream].ptyFD);
        SignalChild(stream, SIGKILL);
    }
}


/****************************************************************************
**
*/
#define PErr(msg)                                                            \
    Pr(msg ": %s (errno %d)\n", (Int)strerror(errno), (Int)errno);

/****************************************************************************
**
*F  OpenPty( <parent>, <child> ) . . . . . . . . open a pseudo terminal
*/

#ifdef HAVE_OPENPTY

static UInt OpenPty(int * parent, int * child)
{
    /* openpty is available on OpenBSD, NetBSD and FreeBSD, macOS,
       Cygwin, Interix, OSF/1 4 and 5, and glibc (since 1998), and hence
       on most modern Linux systems. See also:
       https://www.gnu.org/software/gnulib/manual/html_node/openpty.html */
    return (openpty(parent, child, NULL, NULL, NULL) < 0);
}

#elif defined(HAVE_POSIX_OPENPT)

static UInt OpenPty(int * parent, int * child)
{
    /* Attempt to use POSIX 98 pseudo ttys. Opening a parent tty is done
       via posix_openpt, which is available on virtually every current
       UNIX system; indeed, according to gnulib, it is available on at
       least the following systems:
         - glibc >= 2.2.1 (released January 2001; but is a stub on GNU/Hurd),
         - macOS >= 10.4 (released April 2005),
         - FreeBSD >= 5.1 (released June 2003),
         - NetBSD >= 3.0 (released December 2005),
         - AIX >= 5.2 (released October 2002),
         - HP-UX >= 11.31 (released February 2007),
         - Solaris >= 10 (released January 2005),
         - Cygwin >= 1.7 (released December 2009).
       Systems lacking posix_openpt (in addition to older versions of
       the systems listed above) include:
         - OpenBSD
         - Minix 3.1.8
         - IRIX 6.5
         - OSF/1 5.1
         - mingw
         - MSVC 9
         - Interix 3.5
         - BeOS
       */
    *parent = posix_openpt(O_RDWR | O_NOCTTY);
    if (*parent < 0) {
        PErr("OpenPty: posix_openpt failed");
        return 1;
    }

    if (grantpt(*parent)) {
        PErr("OpenPty: grantpt failed");
        goto error;
    }
    if (unlockpt(*parent)) {
        close(*parent);
        PErr("OpenPty: unlockpt failed");
        goto error;
    }

    *child = open(ptsname(*parent), O_RDWR, 0);
    if (*child < 0) {
        PErr("OpenPty: opening child tty failed");
        goto error;
    }
    return 0;

error:
    close(*parent);
    return 1;
}

#else

static UInt OpenPty(int * parent, int * child)
{
    Pr("no pseudo tty support available\n", 0, 0);
    return 1;
}

#endif


/****************************************************************************
**
*F  StartChildProcess( <dir>, <name>, <args> )
**  Start a subprocess using ptys. Returns the stream number of the IOStream
**  that is connected to the new process
*/


// Clean up a signalled or exited child process
// CheckChildStatusChanged must be called by libraries which replace GAP's
// signal handler, or call 'waitpid'.
// The function should be passed a PID, and the return value of waitpid.
// Returns 1 if that PID was a child owned by GAP, or 0 otherwise.
int CheckChildStatusChanged(int childPID, int status)
{
    GAP_ASSERT(childPID > 0);
    GAP_ASSERT((WIFEXITED(status) || WIFSIGNALED(status)));
    HashLock(PtyIOStreams);
    for (UInt i = 0; i < MAX_PTYS; i++) {
        if (PtyIOStreams[i].inuse && PtyIOStreams[i].childPID == childPID) {
            PtyIOStreams[i].changed = 1;
            PtyIOStreams[i].status = status;
            PtyIOStreams[i].blocked = 0;
            HashUnlock(PtyIOStreams);
            return 1;
        }
    }
    HashUnlock(PtyIOStreams);
    return 0;
}

static void ChildStatusChanged(int whichsig)
{
    UInt i;
    int  status;
    int  retcode;
    assert(whichsig == SIGCHLD);
    HashLock(PtyIOStreams);
    for (i = 0; i < MAX_PTYS; i++) {
        if (PtyIOStreams[i].inuse) {
            retcode = waitpid(PtyIOStreams[i].childPID, &status,
                              WNOHANG | WUNTRACED);
            if (retcode != -1 && retcode != 0 &&
                (WIFEXITED(status) || WIFSIGNALED(status))) {
                PtyIOStreams[i].changed = 1;
                PtyIOStreams[i].status = status;
                PtyIOStreams[i].blocked = 0;
            }
        }
    }
    HashUnlock(PtyIOStreams);

#if !defined(HPCGAP)
    signal(SIGCHLD, ChildStatusChanged);
#endif
}

#ifdef HPCGAP
static Obj FuncDEFAULT_SIGCHLD_HANDLER(Obj self)
{
    ChildStatusChanged(SIGCHLD);
    return (Obj)0;
}
#endif


//
// posix_spawn_file_actions_addchdir was only "recently" added to POSIX, and
// most implementations therefore do not yet use this final name, but instead
// provide the functionality under the alternate name
// posix_spawn_file_actions_addchdir_np.
//
// For most platforms, configure checks are sufficient to choose between the
// standard and _np names. macOS is trickier: recent SDKs declare the standard
// name, but a binary built against them may still target an older macOS which
// only provides the _np symbol at runtime, possibly leading to crashes.
// See issue <https://github.com/gap-system/gap/issues/6118> for details.
// To preserve that compatibility, we continue to prefer the _np API on Apple
// for now and locally suppress its deprecation warning in newer SDKs. If
// Apple ever removes the _np symbol, we can revisit this and switch to a more
// complex runtime selection scheme.
#if defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR) ||                       \
    defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR_NP)

#if !defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR)
#define HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR
#endif

static int posix_spawn_file_actions_addchdir_func(
    posix_spawn_file_actions_t * file_actions, const char * dir)
{
#if defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR_NP) && defined(__APPLE__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    return posix_spawn_file_actions_addchdir_np(file_actions, dir);
#pragma GCC diagnostic pop
#elif defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR_NP)
    return posix_spawn_file_actions_addchdir_np(file_actions, dir);
#else
    return posix_spawn_file_actions_addchdir(file_actions, dir);
#endif
}

#endif


// Disable posix_spawn in HPC-GAP if we can't use it in a thread-safe manner
#if defined(HPCGAP) && !defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR)
#undef HAVE_POSIX_SPAWN
#endif

// if neither posix_spawn_file_actions_addchdir nor O_CLOEXEC are available,
// our posix_spawn code should not be used. This affects e.g. Linux systems
// with an old glibc, see https://github.com/gap-system/gap/issues/3918.
#if !defined(HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR) && !defined(O_CLOEXEC)
#undef HAVE_POSIX_SPAWN
#endif


#ifdef HAVE_POSIX_SPAWN

// O_DIRECTORY is not available in old Linux / glibc versions, but the way we
// use it below, it is optional anyway
#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif


// The following function behaves like posix_spawn, but also
// changes the working directory temporarily to 'dir'.
static int posix_spawn_with_dir(pid_t *                      pid,
                                const char *                 path,
                                posix_spawn_file_actions_t * file_actions,
                                const posix_spawnattr_t *    attrp,
                                char * const                 argv[],
                                char * const                 envp[],
                                const char *                 dir)
{
    // For systems that don't support fork+exec well (e.g. embedded systems,
    // but also Windows), the POSIX Issue 6 (~2001) added posix_spawn() and
    // friends. These can be used as a replacement for fork+exec in many
    // applications. However, they curiously miss one very common demand when
    // launching subprocesses: there is no way to override the working
    // directory for the child process. This well-known deficiency has finally
    // been realized as a problem by POSIX in 2018, just about 17 years after
    // posix_spawn was first put into the standard, and so we might see a
    // proper fix for this soon, i.e., possibly even within the next decade!
    // See also <http://austingroupbugs.net/view.php?id=1208>.
    //
    // UPDATE: musl libc 1.1.24, glibc 2.29 and macOS 10.15 added preview
    // versions of these new APIs (with suffix `_np` to indicate it), so we
    // can actually start using them.
    //
    // UPDATE: the proposed change was accepted and applied to the draft of
    // the next POSIX revision in mid-2020. When this will appear in public
    // is anyones guess. On the upside, also OpenBSD, FreeBSD, and Solaris
    // implement the _np versions of the API.
    //
    // UPDATE: For now we still prefer the _np version if available, to
    // avoid issues in macOS 26 (see <https://github.com/gap-system/gap/issues/6118>.

#ifdef HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR
    if (posix_spawn_file_actions_addchdir_func(file_actions, dir)) {
        PErr("posix_spawn_with_dir: addchdir failed");
        return 1;
    }
#else
    // For older systems that lack posix_spawn_file_actions_addchdir or
    // posix_spawn_file_actions_addchdir_np, we use the following fallback
    // code.
    //
    // WARNING: This is not thread safe! As explained above, until recently,
    // there was no portable way to do this race free, without using an
    // external shim executable which sets the wd and then calls the actually
    // target executable.
    int oldwd = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (oldwd == -1) {
        PErr("posix_spawn_with_dir: cannot open current working directory");
        return 1;
    }
    if (chdir(dir) == -1) {
        PErr("posix_spawn_with_dir: cannot change working "
             "directory for subprocess");
        return 1;
    }
#endif

    // spawn subprocess
    int res = posix_spawn(pid, path, file_actions, attrp, argv, envp);
    if (res) {
        PErr("StartChildProcess: posix_spawn failed");
    }

#ifndef HAVE_POSIX_SPAWN_FILE_ACTIONS_ADDCHDIR
    // restore working directory
    if (fchdir(oldwd)) {
        PErr("StartChildProcess: failed to restore working dir");
    }
    close(oldwd);    // ignore error
#endif
    return res;
}

#endif


static Int
StartChildProcess(const Char * dir, const Char * prg, Char * args[])
{
    int child; // pipe to child
    Int stream;

    struct termios tst; // old and new terminal state

    HashLock(PtyIOStreams);

    // Get a stream record
    stream = NewStream();
    if (stream == -1) {
        HashUnlock(PtyIOStreams);
        return -1;
    }

    // open pseudo terminal for communication with gap
    if (OpenPty(&PtyIOStreams[stream].ptyFD, &child)) {
        PErr("StartChildProcess: open pseudo tty failed");
        FreeStream(stream);
        HashUnlock(PtyIOStreams);
        return -1;
    }

    // Now fiddle with the terminal sessions on the pty
    if (tcgetattr(child, &tst) == -1) {
        PErr("StartChildProcess: tcgetattr on child pty failed");
        goto cleanup;
    }
    tst.c_cc[VINTR] = 0377;
    tst.c_cc[VQUIT] = 0377;
    tst.c_iflag    &= ~(INLCR|ICRNL);
    tst.c_cc[VMIN]  = 1;
    tst.c_cc[VTIME] = 0;
    tst.c_lflag    &= ~(ECHO|ICANON);
    tst.c_oflag    &= ~(ONLCR);
    if (tcsetattr(child, TCSANOW, &tst) == -1) {
        PErr("StartChildProcess: tcsetattr on child pty failed");
        goto cleanup;
    }

    // set input to non blocking operation
    // Not any more

    PtyIOStreams[stream].inuse = 1;
    PtyIOStreams[stream].alive = 1;
    PtyIOStreams[stream].blocked = 0;
    PtyIOStreams[stream].changed = 0;
    // fork
#ifdef HAVE_POSIX_SPAWN
    posix_spawn_file_actions_t file_actions;

    // setup file actions
    if (posix_spawn_file_actions_init(&file_actions)) {
        PErr("StartChildProcess: posix_spawn_file_actions_init failed");
        goto cleanup;
    }

    if (posix_spawn_file_actions_addclose(&file_actions,
                                          PtyIOStreams[stream].ptyFD)) {
        PErr("StartChildProcess: addclose failed");
        posix_spawn_file_actions_destroy(&file_actions);
        goto cleanup;
    }

    if (posix_spawn_file_actions_adddup2(&file_actions, child, 0)) {
        PErr("StartChildProcess: adddup2(child, 0) failed");
        posix_spawn_file_actions_destroy(&file_actions);
        goto cleanup;
    }

    if (posix_spawn_file_actions_adddup2(&file_actions, child, 1)) {
        PErr("StartChildProcess: adddup2(child, 1) failed");
        posix_spawn_file_actions_destroy(&file_actions);
        goto cleanup;
    }

    // spawn subprocess
    if (posix_spawn_with_dir(&PtyIOStreams[stream].childPID, prg,
                             &file_actions, 0, args, environ, dir)) {
        PErr("StartChildProcess: posix_spawn_with_dir failed");
        goto cleanup;
    }

    // cleanup
    if (posix_spawn_file_actions_destroy(&file_actions)) {
        PErr("StartChildProcess: posix_spawn_file_actions_destroy failed");
        goto cleanup;
    }
#else
    PtyIOStreams[stream].childPID = fork();
    if (PtyIOStreams[stream].childPID == 0) {
        // Set up the child
        close(PtyIOStreams[stream].ptyFD);
        if (dup2(child, 0) == -1)
            _exit(-1);
        fcntl(0, F_SETFD, 0);

        if (dup2(child, 1) == -1)
            _exit(-1);
        fcntl(1, F_SETFD, 0);

        if (chdir(dir) == -1) {
            _exit(-1);
        }

#ifdef HAVE_SETPGID
        setpgid(0, 0);
#endif

        execv(prg, args);

        // This should never happen
        close(child);
        _exit(1);
    }
#endif

    // Now we're back in the parent
    // check if the fork was successful
    if (PtyIOStreams[stream].childPID == -1) {
        PErr("StartChildProcess: cannot fork to subprocess");
        goto cleanup;
    }
    close(child);


    HashUnlock(PtyIOStreams);
    return stream;

cleanup:
    close(child);
    close(PtyIOStreams[stream].ptyFD);
    PtyIOStreams[stream].inuse = 0;
    FreeStream(stream);
    HashUnlock(PtyIOStreams);
    return -1;
}


#ifndef GAP_DISABLE_SUBPROCESS_CODE

/****************************************************************************
**
*F  SyExecuteProcess( <dir>, <prg>, <in>, <out>, <args> ) . . . . new process
**
**  Start  <prg> in  directory <dir>  with  standard input connected to <in>,
**  standard  output  connected to <out>   and arguments.  No  path search is
**  performed.
*/

/****************************************************************************
**
*f  SyExecuteProcess( <dir>, <prg>, <in>, <out>, <args> )
*/

#if defined(HAVE_FORK) || defined(HAVE_VFORK)

#ifndef WEXITSTATUS
#define WEXITSTATUS(stat_val) ((unsigned)(stat_val) >> 8)
#endif
#ifndef WIFEXITED
#define WIFEXITED(stat_val) (((stat_val)&255) == 0)
#endif

#ifdef SYS_IS_CYGWIN32

static SyProcessResult
SyExecuteProcess(Char * dir, Char * prg, Int in, Int out, Char * args[])
{
    int savestdin, savestdout;
    Int tin, tout;
    int res;
    SyProcessResult result = { 0, 0, 0 };

    // if <in> is -1 open "/dev/null"
    if (in == -1)
        tin = open("/dev/null", O_RDONLY);
    else
        tin = SyBufFileno(in);
    if (tin == -1) {
        result.execError = errno;
        return result;
    }

    // if <out> is -1 open "/dev/null"
    if (out == -1)
        tout = open("/dev/null", O_WRONLY);
    else
        tout = SyBufFileno(out);
    if (tout == -1) {
        result.execError = errno;
        if (in == -1)
            close(tin);
        return result;
    }

    // set standard input to <in>, standard output to <out>
    savestdin = -1;    // Just to please the compiler
    if (tin != 0) {
        savestdin = dup(0);
        if (savestdin == -1 || dup2(tin, 0) == -1) {
            result.execError = errno;
            if (out == -1)
                close(tout);
            if (in == -1)
                close(tin);
            return result;
        }
        fcntl(0, F_SETFD, 0);
    }

    savestdout = -1;
    if (tout != 1) {
        savestdout = dup(1);
        if (savestdout == -1 || dup2(tout, 1) == -1) {
            result.execError = errno;
            if (tin != 0) {
                close(0);
                dup2(savestdin, 0);
                close(savestdin);
            }
            if (out == -1)
                close(tout);
            if (in == -1)
                close(tin);
            return result;
        }
        fcntl(1, F_SETFD, 0);
    }

    FreezeStdin = 1;

    // spawnve cannot set the child's working directory, so change GAP's own
    // just for the call
    int oldwd = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (oldwd == -1 || chdir(dir) == -1)
        res = -1;
    else
        res = spawnve(_P_WAIT, prg, (const char * const *)args,
                      (const char * const *)environ);

    // restore it, keeping errno from chdir or spawnve
    if (oldwd != -1) {
        int savedErrno = errno;
        if (fchdir(oldwd) == -1)
            PErr("SyExecuteProcess: cannot restore working directory");
        close(oldwd);
        errno = savedErrno;
    }

    // remember why, before the repairs below overwrite errno
    int spawnErrno = errno;

    // Now repair the open file descriptors:
    if (tout != 1) {
        close(1);
        dup2(savestdout, 1);
        close(savestdout);
    }
    if (tin != 0) {
        close(0);
        dup2(savestdin, 0);
        close(savestdin);
    }
    if (out == -1)
        close(tout);
    if (in == -1)
        close(tin);

    FreezeStdin = 0;

    // Report result:
    if (res < 0) {
        result.execError = spawnErrno;
        return result;
    }
    if (WIFSIGNALED(res)) {
        result.termSignal = WTERMSIG(res);
        return result;
    }
    result.exitCode = WEXITSTATUS(res);
    return result;
}

#else

typedef void sig_handler_t(int);

static void NullSignalHandler(int scratch)
{
}

// In the child: tell the parent through <fd> why the program could not be
// started. The parent goes by this, not by the exit code.
static void SyChildFailed(int fd, int errorNumber)
{
    if (write(fd, &errorNumber, sizeof(errorNumber)) < 0) {
        // nothing left to try
    }
    _exit(255);
}

static SyProcessResult
SyExecuteProcess(Char * dir, Char * prg, Int in, Int out, Char * args[])
{
    pid_t pid;    // process id
    pid_t wait_pid;
    int   status;    // do not use `Int'
    Int   tin;       // temp in
    Int   tout;      // temp out
    sig_handler_t * volatile func2;
    int   execErrorPipe[2];
    SyProcessResult result = { 0, 0, 0 };


    // turn off the SIGCHLD handling, so that we can be sure to collect this
    // child `After that, we call the old signal handler, in case any other
    // children have died in the meantime. This resets the handler

    func2 = signal(SIGCHLD, SIG_DFL);

    // This may return SIG_DFL (0x0) or SIG_IGN (0x1) if the previous handler
    // was set to the default or 'ignore'. In these cases (or if SIG_ERR is
    // returned), just use a null signal handler - the default on most systems
    // is to do nothing
    if (func2 == SIG_ERR || func2 == SIG_DFL || func2 == SIG_IGN)
        func2 = &NullSignalHandler;

    // The child reports a failure to start through this pipe. A successful
    // execve closes the write end, leaving the pipe empty.
    if (pipe(execErrorPipe) == -1) {
        result.execError = errno;
        return result;
    }
    fcntl(execErrorPipe[0], F_SETFD, FD_CLOEXEC);
    fcntl(execErrorPipe[1], F_SETFD, FD_CLOEXEC);

    // Never block on reading: a process forked by another thread before the
    // flags above were set may hold the write end open indefinitely.
    fcntl(execErrorPipe[0], F_SETFL, O_NONBLOCK);

    // clone the process
    pid = fork();
    if (pid == -1) {
        result.execError = errno;
        close(execErrorPipe[0]);
        close(execErrorPipe[1]);
        return result;
    }

    // we are the parent
    if (pid != 0) {
        close(execErrorPipe[1]);

        // Stop trying to read input
        FreezeStdin = 1;

        // ignore a CTRL-C
        struct sigaction sa;
        struct sigaction oldsa;

        sa.sa_handler = SIG_IGN;
        sigemptyset(&(sa.sa_mask));
        sa.sa_flags = 0;
        sigaction(SIGINT, &sa, &oldsa);

        // wait for some action
        wait_pid = waitpid(pid, &status, 0);
        FreezeStdin = 0;
        sigaction(SIGINT, &oldsa, NULL);
        (*func2)(SIGCHLD);

        if (wait_pid == -1) {
            result.execError = errno;
            close(execErrorPipe[0]);
            return result;
        }

        // the child is gone, so whatever it reported is in the pipe by now
        int childError = 0;
        ssize_t nread = read(execErrorPipe[0], &childError, sizeof(childError));
        close(execErrorPipe[0]);

        if (nread == sizeof(childError)) {
            result.execError = childError;
            return result;
        }
        if (WIFSIGNALED(status)) {
            result.termSignal = WTERMSIG(status);
            return result;
        }
        result.exitCode = WEXITSTATUS(status);
        return result;
    }

    // we are the child
    else {
        close(execErrorPipe[0]);

        // change the working directory
        if (chdir(dir) == -1) {
            SyChildFailed(execErrorPipe[1], errno);
        }

        // if <in> is -1 open "/dev/null"
        if (in == -1) {
            tin = open("/dev/null", O_RDONLY);
        }
        else {
            tin = SyBufFileno(in);
        }
        if (tin == -1) {
            SyChildFailed(execErrorPipe[1], errno);
        }

        // if <out> is -1 open "/dev/null"
        if (out == -1) {
            tout = open("/dev/null", O_WRONLY);
        }
        else {
            tout = SyBufFileno(out);
        }
        if (tout == -1) {
            SyChildFailed(execErrorPipe[1], errno);
        }

        // set standard input to <in>, standard output to <out>
        if (tin != 0) {
            if (dup2(tin, 0) == -1) {
                SyChildFailed(execErrorPipe[1], errno);
            }
        }
        fcntl(0, F_SETFD, 0);

        if (tout != 1) {
            if (dup2(tout, 1) == -1) {
                SyChildFailed(execErrorPipe[1], errno);
            }
        }
        fcntl(1, F_SETFD, 0);

        // now try to execute the program
        execve(prg, args, environ);
        SyChildFailed(execErrorPipe[1], errno);
    }

    // this should not happen
    result.execError = ECHILD;
    return result;
}
#endif

#endif

#endif    // !GAP_DISABLE_SUBPROCESS_CODE

// This function assumes that the caller invoked HashLock(PtyIOStreams).
// It unlocks just before throwing any error.
static void HandleChildStatusChanges(UInt pty)
{
    // common error handling, when we are asked to read or write to a stopped
    // or dead child
    if (PtyIOStreams[pty].alive == 0) {
        PtyIOStreams[pty].changed = 0;
        PtyIOStreams[pty].blocked = 0;
        HashUnlock(PtyIOStreams);
        ErrorQuit("Child Process is unexpectedly dead", 0, 0);
    }
    else if (PtyIOStreams[pty].blocked) {
        HashUnlock(PtyIOStreams);
        ErrorQuit("Child Process is still dead", 0, 0);
    }
    else if (PtyIOStreams[pty].changed) {
        PtyIOStreams[pty].blocked = 1;
        PtyIOStreams[pty].changed = 0;
        Int cPID = PtyIOStreams[pty].childPID;
        Int status = PtyIOStreams[pty].status;
        HashUnlock(PtyIOStreams);
        ErrorQuit("Child Process %d has stopped or died, status %d", cPID,
                  status);
    }
}

static Obj FuncCREATE_PTY_IOSTREAM(Obj self, Obj dir, Obj prog, Obj args)
{
    Obj    allargs[MAX_ARGS + 1];
    Char * argv[MAX_ARGS + 2];
    UInt   i, len;
    Int    pty;
    RequirePlainList(SELF_NAME, args);
    len = LEN_PLIST(args);
    if (len > MAX_ARGS)
        ErrorQuit("Too many arguments", 0, 0);
    ConvString(dir);
    ConvString(prog);
    for (i = 1; i <= len; i++) {
        allargs[i] = ELM_PLIST(args, i);
        ConvString(allargs[i]);
    }
    // From here we cannot afford to have a garbage collection
    argv[0] = CSTR_STRING(prog);
    for (i = 1; i <= len; i++) {
        argv[i] = CSTR_STRING(allargs[i]);
    }
    argv[i] = (Char *)0;
    pty = StartChildProcess(CONST_CSTR_STRING(dir), CONST_CSTR_STRING(prog),
                            argv);
    if (pty < 0)
        return Fail;
    else
        return ObjInt_Int(pty);
}


static Int ReadFromPty2(UInt stream, Char * buf, Int maxlen, UInt block)
{
    // read at most maxlen bytes from stream, into buf. If block is non-zero
    // then wait for at least one byte to be available. Otherwise don't.
    // Return the number of bytes read, or -1 for error. A blocking return
    // having read zero bytes definitely indicates an end of file

    Int nread = 0;
    int ret;

    while (maxlen > 0) {
#ifdef HAVE_SELECT
        if (!block || nread > 0) {
            fd_set         set;
            struct timeval tv;
            do {
                FD_ZERO(&set);
                FD_SET(PtyIOStreams[stream].ptyFD, &set);
                tv.tv_sec = 0;
                tv.tv_usec = 0;
                ret = select(PtyIOStreams[stream].ptyFD + 1, &set, NULL, NULL,
                             &tv);
            } while (ret == -1 && errno == EAGAIN);
            if (ret == -1 && nread == 0)
                return -1;
            if (ret < 1)
                return nread ? nread : -1;
        }
#endif
        do {
            ret = read(PtyIOStreams[stream].ptyFD, buf, maxlen);
        } while (ret == -1 && errno == EAGAIN);
        if (ret == -1 && nread == 0)
            return -1;
        if (ret < 1)
            return nread;
        nread += ret;
        buf += ret;
        maxlen -= ret;
    }
    return nread;
}


static UInt WriteToPty(UInt stream, Char * buf, Int len)
{
    Int res;
    Int old;
    if (len < 0) {
        // FIXME: why allow 'len' to be negative here? To allow
        // invoking a "raw" version of `write` perhaps? But we don't
        // seem to use that anywhere. So perhaps get rid of it or
        // even turn it into an error?!
        return write(PtyIOStreams[stream].ptyFD, buf, -len);
    }
    old = len;
    while (0 < len) {
        res = write(PtyIOStreams[stream].ptyFD, buf, len);
        if (res < 0) {
            HandleChildStatusChanges(stream);
            if (errno == EAGAIN) {
                continue;
            }
            else
                // FIXME: by returning errno, we make it impossible for the
                // caller to detect errors.
                return errno;
        }
        len -= res;
        buf += res;
    }
    return old;
}

static UInt HashLockStreamIfAvailable(Obj stream)
{
    UInt pty = INT_INTOBJ(stream);
    HashLock(PtyIOStreams);
    if (!PtyIOStreams[pty].inuse) {
        HashUnlock(PtyIOStreams);
        ErrorMayQuit("IOSTREAM %d is not in use", pty, 0);
    }
    return pty;
}

static Obj FuncWRITE_IOSTREAM(Obj self, Obj stream, Obj string, Obj len)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    HandleChildStatusChanges(pty);
    ConvString(string);
    UInt result = WriteToPty(pty, CSTR_STRING(string), INT_INTOBJ(len));
    HashUnlock(PtyIOStreams);
    return ObjInt_Int(result);
}

static Obj FuncREAD_IOSTREAM(Obj self, Obj stream, Obj len)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    /* HandleChildStatusChanges(pty);   Omit this to allow picking up
     * "trailing" bytes*/
    Obj string = NEW_STRING(INT_INTOBJ(len));
    Int ret = ReadFromPty2(pty, CSTR_STRING(string), INT_INTOBJ(len), 1);
    HashUnlock(PtyIOStreams);
    if (ret == -1)
        return Fail;
    SET_LEN_STRING(string, ret);
    ResizeBag(string, SIZEBAG_STRINGLEN(ret));
    return string;
}

static Obj FuncREAD_IOSTREAM_NOWAIT(Obj self, Obj stream, Obj len)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    /* HandleChildStatusChanges(pty);   Omit this to allow picking up
     * "trailing" bytes*/
    Obj string = NEW_STRING(INT_INTOBJ(len));
    Int ret = ReadFromPty2(pty, CSTR_STRING(string), INT_INTOBJ(len), 0);
    HashUnlock(PtyIOStreams);
    if (ret == -1)
        return Fail;
    SET_LEN_STRING(string, ret);
    ResizeBag(string, SIZEBAG_STRINGLEN(ret));
    return string;
}

static Obj FuncKILL_CHILD_IOSTREAM(Obj self, Obj stream)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    // Don't check for child having changes status
    KillChild(pty);

    HashUnlock(PtyIOStreams);
    return 0;
}

static Obj FuncSIGNAL_CHILD_IOSTREAM(Obj self, Obj stream, Obj sig)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    // Don't check for child having changes status
    SignalChild(pty, INT_INTOBJ(sig));

    HashUnlock(PtyIOStreams);
    return 0;
}

static Obj FuncCLOSE_PTY_IOSTREAM(Obj self, Obj stream)
{
    UInt pty = HashLockStreamIfAvailable(stream);
    int status, retcode;

    // Close down the child
    kill(PtyIOStreams[pty].childPID, SIGTERM);

    // GAP (or another library) might wait on this PID before
    // we handle it. If that happens, waitpid will return -1.
    retcode = waitpid(PtyIOStreams[pty].childPID, &status, WNOHANG);
    if (retcode == 0) {
        // Give process a second to quit
        sleep(1);
        retcode = waitpid(PtyIOStreams[pty].childPID, &status, WNOHANG);
    }
    if (retcode == 0) {
        // Hard kill process
        kill(PtyIOStreams[pty].childPID, SIGKILL);
        retcode = waitpid(PtyIOStreams[pty].childPID, &status, 0);
    }

    retcode = close(PtyIOStreams[pty].ptyFD);
    if (retcode)
        Pr("Strange close return code %d\n", retcode, 0);

    PtyIOStreams[pty].inuse = 0;

    FreeStream(pty);
    HashUnlock(PtyIOStreams);
    return 0;
}

static Obj FuncIS_BLOCKED_IOSTREAM(Obj self, Obj stream)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    int isBlocked = (PtyIOStreams[pty].blocked || PtyIOStreams[pty].changed ||
                     !PtyIOStreams[pty].alive);
    HashUnlock(PtyIOStreams);
    return isBlocked ? True : False;
}

static Obj FuncFD_OF_IOSTREAM(Obj self, Obj stream)
{
    UInt pty = HashLockStreamIfAvailable(stream);

    Obj result = ObjInt_Int(PtyIOStreams[pty].ptyFD);
    HashUnlock(PtyIOStreams);
    return result;
}

#else // !defined(GAP_DISABLE_SUBPROCESS_CODE) && !defined(SYS_IS_MINGW)

int CheckChildStatusChanged(int childPID, int status)
{
    return 0;
}

#if defined(SYS_IS_MINGW) && !defined(GAP_DISABLE_SUBPROCESS_CODE)

/****************************************************************************
**
**  IOStreams on native Windows, on top of anonymous pipes: standard output
**  and error share one pipe as they share the pty elsewhere. The child
**  does not see a terminal, so it must flush its own output.
*/

enum { MAX_PIPE_STREAMS = 64 };

typedef struct {
    BOOL   inuse;
    BOOL   eof;         // the read side saw end of file
    BOOL   crlast;      // a chunk-final \r is held back, not yet delivered
    HANDLE hProcess;    // the child process
    HANDLE hWrite;      // to the child's standard input
    int    readFD;      // C runtime view of the read side
} WinPipeStream;

static WinPipeStream WinStreams[MAX_PIPE_STREAMS];

static UInt syWinQuoteArg(char * dst, UInt pos, const char * arg);

// Start <prg> with command line <cmdline> in directory <dir>, attached to
// the inheritable handles <in>, <out> and <err>, and store its handles in
// <pi>. Unlike plain CreateProcess, the child inherits only these three:
// any other inheritable handle, such as a file GAP has open, would stay
// open, hence undeletable, for as long as the child runs.
static BOOL syWinCreateProcess(const char *          prg,
                               char *                cmdline,
                               const char *          dir,
                               HANDLE                in,
                               HANDLE                out,
                               HANDLE                err,
                               DWORD                 flags,
                               PROCESS_INFORMATION * pi)
{
    // the list must not contain duplicates, nor a missing standard error
    HANDLE list[3];
    int    n = 0;
    list[n++] = in;
    if (out != in)
        list[n++] = out;
    if (err != NULL && err != INVALID_HANDLE_VALUE && err != in && err != out)
        list[n++] = err;

    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    LPPROC_THREAD_ATTRIBUTE_LIST attrs = malloc(size);
    if (attrs == NULL)
        return FALSE;
    if (!InitializeProcThreadAttributeList(attrs, 1, 0, &size)) {
        free(attrs);
        return FALSE;
    }

    BOOL ok =
        UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                  list, n * sizeof(HANDLE), NULL, NULL);
    if (ok) {
        STARTUPINFOEXA si;
        memset(&si, 0, sizeof(si));
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = in;
        si.StartupInfo.hStdOutput = out;
        si.StartupInfo.hStdError = err;
        si.lpAttributeList = attrs;
        ok = CreateProcessA(prg, cmdline, NULL, NULL, TRUE,
                            flags | EXTENDED_STARTUPINFO_PRESENT, NULL, dir,
                            &si.StartupInfo, pi);
    }
    // callers report failure by GetLastError
    DWORD error = GetLastError();
    DeleteProcThreadAttributeList(attrs);
    free(attrs);
    SetLastError(error);
    return ok;
}

static UInt WinStreamCheck(Obj stream)
{
    Int i = GetSmallInt("IOSTREAM", stream);
    if (i < 0 || i >= MAX_PIPE_STREAMS || !WinStreams[i].inuse)
        ErrorQuit("IOSTREAM %d is not in use", i, 0);
    return i;
}

static Obj FuncCREATE_PTY_IOSTREAM(Obj self, Obj dir, Obj prog, Obj args)
{
    UInt                slot, i, len, pos;
    char *              cmdline;
    HANDLE              hInRead, hInWrite, hOutRead, hOutWrite;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };

    RequirePlainList(SELF_NAME, args);
    ConvString(dir);
    ConvString(prog);
    len = LEN_PLIST(args);
    for (i = 1; i <= len; i++)
        ConvString(ELM_PLIST(args, i));

    for (slot = 0; slot < MAX_PIPE_STREAMS; slot++)
        if (!WinStreams[slot].inuse)
            break;
    if (slot == MAX_PIPE_STREAMS)
        return Fail;

    // build the command line as in SyExecuteProcess; no garbage
    // collection may happen from here until the strings are consumed
    pos = 1 + 2 * GET_LEN_STRING(prog) + 4;
    for (i = 1; i <= len; i++)
        pos += 2 * GET_LEN_STRING(ELM_PLIST(args, i)) + 4;
    cmdline = malloc(pos);
    if (cmdline == NULL)
        return Fail;
    pos = 0;
    cmdline[pos++] = '"';
    for (const char * p = CONST_CSTR_STRING(prog); *p; p++)
        cmdline[pos++] = *p == '/' ? '\\' : *p;
    cmdline[pos++] = '"';
    for (i = 1; i <= len; i++) {
        cmdline[pos++] = ' ';
        pos = syWinQuoteArg(cmdline, pos, CONST_CSTR_STRING(ELM_PLIST(args, i)));
    }
    cmdline[pos] = '\0';

    if (!CreatePipe(&hInRead, &hInWrite, &sa, 0) ) {
        free(cmdline);
        return Fail;
    }
    if (!CreatePipe(&hOutRead, &hOutWrite, &sa, 0)) {
        CloseHandle(hInRead);
        CloseHandle(hInWrite);
        free(cmdline);
        return Fail;
    }
    // only the child side of each pipe may be inherited
    SetHandleInformation(hInWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hOutRead, HANDLE_FLAG_INHERIT, 0);

    // distinct handles: a child rearranging its standard error must not
    // close standard output with it
    HANDLE hErrWrite;
    if (!DuplicateHandle(GetCurrentProcess(), hOutWrite, GetCurrentProcess(),
                         &hErrWrite, 0, TRUE, DUPLICATE_SAME_ACCESS)) {
        CloseHandle(hInRead);
        CloseHandle(hInWrite);
        CloseHandle(hOutRead);
        CloseHandle(hOutWrite);
        free(cmdline);
        return Fail;
    }

    // a new process group keeps the <ctr>-C typed into GAP's console from
    // reaching the child, as its own pty does on POSIX
    BOOL ok = syWinCreateProcess(CONST_CSTR_STRING(prog), cmdline,
                                 CONST_CSTR_STRING(dir), hInRead, hOutWrite,
                                 hErrWrite, CREATE_NEW_PROCESS_GROUP, &pi);
    free(cmdline);
    CloseHandle(hInRead);
    CloseHandle(hOutWrite);
    CloseHandle(hErrWrite);
    if (!ok) {
        CloseHandle(hInWrite);
        CloseHandle(hOutRead);
        return Fail;
    }
    CloseHandle(pi.hThread);

    int readFD = _open_osfhandle((intptr_t)hOutRead, _O_RDONLY | _O_BINARY);
    if (readFD == -1) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hProcess);
        CloseHandle(hInWrite);
        CloseHandle(hOutRead);
        return Fail;
    }

    WinStreams[slot].inuse = TRUE;
    WinStreams[slot].eof = FALSE;
    WinStreams[slot].crlast = FALSE;
    WinStreams[slot].hProcess = pi.hProcess;
    WinStreams[slot].hWrite = hInWrite;
    WinStreams[slot].readFD = readFD;

    return ObjInt_Int(slot);
}

// read at most maxlen bytes into buf; if block is non-zero, wait for at
// least one byte. Return the number of bytes read, or -1 for "nothing
// available"; a blocking return of zero bytes indicates end of file.
static Int WinReadFromPipe(UInt s, char * buf, Int maxlen, UInt block)
{
    WinPipeStream * ws = &WinStreams[s];
    HANDLE          h = (HANDLE)_get_osfhandle(ws->readFD);
    DWORD           avail, got;
    char            next;
    Int             nread = 0;

    while (nread < maxlen) {
        // poll rather than block in ReadFile, to keep GAP responsive
        while (1) {
            if (!PeekNamedPipe(h, &next, 1, &got, &avail, NULL)) {
                // pipe broken: end of file; deliver a held back \r first
                ws->eof = TRUE;
                if (ws->crlast) {
                    buf[nread++] = '\r';
                    ws->crlast = FALSE;
                }
                return nread;
            }
            if (avail > 0)
                break;
            if (!block || nread > 0)
                return nread ? nread : -1;
            // fail on <ctr>-C, as an interrupted read does on POSIX; the
            // executor then enters the break loop
            if (SyIsIntr())
                return -1;
            Sleep(10);
        }

        // native children emit \r\n where a pty delivers the bytes verbatim:
        // squash \r\n to \n, keep a lone \r, and hold back a chunk-final \r
        // until its successor is known
        if (ws->crlast) {
            ws->crlast = FALSE;
            if (next != '\n') {
                buf[nread++] = '\r';
                continue;
            }
            ReadFile(h, &next, 1, &got, NULL);
            buf[nread++] = '\n';
            continue;
        }
        if (!ReadFile(h, buf + nread, maxlen - nread, &got, NULL) || got == 0) {
            ws->eof = TRUE;
            return nread;
        }
        char * chunk = buf + nread;
        DWORD  in, out;
        for (in = out = 0; in < got; in++) {
            if (chunk[in] == '\r') {
                if (in + 1 == got) {
                    ws->crlast = TRUE;
                    break;
                }
                if (chunk[in + 1] == '\n')
                    continue;
            }
            chunk[out++] = chunk[in];
        }
        nread += out;
        // a chunk of just a held back \r yields nothing: keep waiting
    }
    return nread;
}

static Obj FuncWRITE_IOSTREAM(Obj self, Obj stream, Obj string, Obj len)
{
    UInt   s = WinStreamCheck(stream);
    DWORD  written;
    Int    todo = INT_INTOBJ(len);
    Int    done = 0;

    ConvString(string);
    while (done < todo) {
        // report the bytes written so far, which WriteAll compares with
        // the length of its text
        if (!WriteFile(WinStreams[s].hWrite, CSTR_STRING(string) + done,
                       todo - done, &written, NULL))
            break;
        done += written;
    }
    return ObjInt_Int(done);
}

static Obj FuncREAD_IOSTREAM(Obj self, Obj stream, Obj len)
{
    UInt s = WinStreamCheck(stream);
    Obj  string = NEW_STRING(INT_INTOBJ(len));
    Int  ret = WinReadFromPipe(s, CSTR_STRING(string), INT_INTOBJ(len), 1);
    if (ret == -1)
        return Fail;
    SET_LEN_STRING(string, ret);
    ResizeBag(string, SIZEBAG_STRINGLEN(ret));
    return string;
}

static Obj FuncREAD_IOSTREAM_NOWAIT(Obj self, Obj stream, Obj len)
{
    UInt s = WinStreamCheck(stream);
    Obj  string = NEW_STRING(INT_INTOBJ(len));
    Int  ret = WinReadFromPipe(s, CSTR_STRING(string), INT_INTOBJ(len), 0);
    if (ret == -1)
        return Fail;
    SET_LEN_STRING(string, ret);
    ResizeBag(string, SIZEBAG_STRINGLEN(ret));
    return string;
}

static Obj FuncKILL_CHILD_IOSTREAM(Obj self, Obj stream)
{
    UInt s = WinStreamCheck(stream);
    TerminateProcess(WinStreams[s].hProcess, 1);
    return 0;
}

static Obj FuncSIGNAL_CHILD_IOSTREAM(Obj self, Obj stream, Obj sig)
{
    UInt s = WinStreamCheck(stream);
    Int  signr = GetSmallInt(SELF_NAME, sig);
    // there are no signals; treat the fatal ones as termination and
    // ignore the rest
    if (signr == SIGTERM || signr == SIGINT || signr == SIGKILL)
        TerminateProcess(WinStreams[s].hProcess, 1);
    return 0;
}

static Obj FuncCLOSE_PTY_IOSTREAM(Obj self, Obj stream)
{
    UInt s = WinStreamCheck(stream);

    // closing its input gives the child a chance to exit on its own
    CloseHandle(WinStreams[s].hWrite);
    if (WaitForSingleObject(WinStreams[s].hProcess, 1000) != WAIT_OBJECT_0) {
        TerminateProcess(WinStreams[s].hProcess, 1);
        WaitForSingleObject(WinStreams[s].hProcess, INFINITE);
    }
    CloseHandle(WinStreams[s].hProcess);
    _close(WinStreams[s].readFD);
    WinStreams[s].inuse = FALSE;
    return 0;
}

static Obj FuncIS_BLOCKED_IOSTREAM(Obj self, Obj stream)
{
    UInt s = WinStreamCheck(stream);
    return (WinStreams[s].eof ||
            WaitForSingleObject(WinStreams[s].hProcess, 0) == WAIT_OBJECT_0)
               ? True
               : False;
}

static Obj FuncFD_OF_IOSTREAM(Obj self, Obj stream)
{
    UInt s = WinStreamCheck(stream);
    return ObjInt_Int(WinStreams[s].readFD);
}

#else

static Obj FuncCREATE_PTY_IOSTREAM(Obj self, Obj dir, Obj prog, Obj args)
{
    return Fail;
}

static Obj FuncWRITE_IOSTREAM(Obj self, Obj stream, Obj string, Obj len)
{
    return Fail;
}

static Obj FuncREAD_IOSTREAM(Obj self, Obj stream, Obj len)
{
    return Fail;
}

static Obj FuncREAD_IOSTREAM_NOWAIT(Obj self, Obj stream, Obj len)
{
    return Fail;
}

static Obj FuncKILL_CHILD_IOSTREAM(Obj self, Obj stream)
{
    return 0;
}

static Obj FuncSIGNAL_CHILD_IOSTREAM(Obj self, Obj stream, Obj sig)
{
    return 0;
}

static Obj FuncCLOSE_PTY_IOSTREAM(Obj self, Obj stream)
{
    return 0;
}

static Obj FuncIS_BLOCKED_IOSTREAM(Obj self, Obj stream)
{
    return Fail;
}

static Obj FuncFD_OF_IOSTREAM(Obj self, Obj stream)
{
    return Fail;
}

#endif

#endif

#if defined(SYS_IS_MINGW) && !defined(GAP_DISABLE_SUBPROCESS_CODE)

// append <arg> to the command line <dst> at position <pos>, quoted
// following the MSVCRT command line parsing rules; returns the new position.
// MSYS2 programs differ in one case: inside quotes they turn \\ into \,
// unless the argument starts like a Windows path (C: or \\server\), so
// "a\\b c" reaches them as a\b c.
static UInt syWinQuoteArg(char * dst, UInt pos, const char * arg)
{
    UInt nbs;    // number of pending backslashes

    // MSYS2 programs also take ' as a quote, and expand ~ and globs in
    // unquoted arguments
    if (*arg != '\0' && *arg != '~' &&
        strpbrk(arg, " \t\"'*?[{}()") == NULL) {
        // no quoting needed
        while (*arg)
            dst[pos++] = *arg++;
        return pos;
    }

    dst[pos++] = '"';
    while (*arg) {
        nbs = 0;
        while (*arg == '\\') {
            nbs++;
            arg++;
        }
        if (*arg == '\0') {
            // backslashes before the closing quote must be doubled
            for (nbs *= 2; nbs > 0; nbs--)
                dst[pos++] = '\\';
        }
        else if (*arg == '"') {
            // backslashes before a quote must be doubled, the quote escaped
            for (nbs = 2 * nbs + 1; nbs > 0; nbs--)
                dst[pos++] = '\\';
            dst[pos++] = '"';
            arg++;
        }
        else {
            for (; nbs > 0; nbs--)
                dst[pos++] = '\\';
            dst[pos++] = *arg++;
        }
    }
    dst[pos++] = '"';
    return pos;
}

// append <arg> for cmd.exe, which has no escapes: `/C "cp "a b" c"` runs
// `cp "a b" c`
static UInt syWinQuoteCmdArg(char * dst, UInt pos, const char * arg)
{
    BOOL quote = *arg == '\0' || strpbrk(arg, " \t") != NULL;

    if (quote)
        dst[pos++] = '"';
    while (*arg)
        dst[pos++] = *arg++;
    if (quote)
        dst[pos++] = '"';
    return pos;
}

static BOOL syWinIsCmd(const char * prg)
{
    const char * base = prg;

    for (const char * p = prg; *p; p++) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }
    return _stricmp(base, "cmd.exe") == 0;
}

static SyProcessResult
SyExecuteProcess(Char * dir, Char * prg, Int in, Int out, Char * args[])
{
    UInt   i, pos, len;
    char * cmdline;
    HANDLE hin, hout, herr;
    BOOL   closein = FALSE, closeout = FALSE;

    SyProcessResult result = { 0, 0, EBADF };

    // inheritable handles for the null device
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };

    // build the command line; worst case doubles every character
    len = 1;
    for (i = 0; args[i] != NULL; i++)
        len += 2 * strlen(args[i]) + 4;
    cmdline = malloc(len);
    if (cmdline == NULL) {
        result.execError = ENOMEM;
        return result;
    }
    // program name quoted, with backslashes: cmd.exe parses its own command
    // line and takes a forward slash path for switches
    pos = 0;
    cmdline[pos++] = '"';
    for (const char * p = args[0]; *p; p++)
        cmdline[pos++] = *p == '/' ? '\\' : *p;
    cmdline[pos++] = '"';

    BOOL iscmd = syWinIsCmd(prg);
    for (i = 1; args[i] != NULL; i++) {
        cmdline[pos++] = ' ';
        pos = iscmd ? syWinQuoteCmdArg(cmdline, pos, args[i])
                    : syWinQuoteArg(cmdline, pos, args[i]);
    }
    cmdline[pos] = '\0';

    // standard input and output for the child; -1 means the null device
    if (in == -1) {
        hin = CreateFileA("NUL", GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_EXISTING, 0, NULL);
        closein = TRUE;
    }
    else {
        hin = (HANDLE)_get_osfhandle(SyBufFileno(in));
        SetHandleInformation(hin, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
    if (out == -1) {
        hout = CreateFileA("NUL", GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                           OPEN_EXISTING, 0, NULL);
        closeout = TRUE;
    }
    else {
        hout = (HANDLE)_get_osfhandle(SyBufFileno(out));
        SetHandleInformation(hout, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
    herr = GetStdHandle(STD_ERROR_HANDLE);
    SetHandleInformation(herr, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

    if (hin != INVALID_HANDLE_VALUE && hout != INVALID_HANDLE_VALUE) {
        PROCESS_INFORMATION pi;

        if (syWinCreateProcess(prg, cmdline, dir, hin, hout, herr, 0, &pi)) {
            DWORD code;

            // stop reading our own standard input while the child runs, and
            // leave a <ctr>-C to the child, which shares our console
            FreezeStdin = 1;
            void (*oldIntr)(int) = signal(SIGINT, SIG_IGN);
            WaitForSingleObject(pi.hProcess, INFINITE);
            signal(SIGINT, oldIntr);
            FreezeStdin = 0;

            // there are no signals; a crashed program exits with an NTSTATUS
            // value such as 0xC0000005
            if (GetExitCodeProcess(pi.hProcess, &code)) {
                result.execError = 0;
                result.exitCode = code;
            }
            else {
                result.execError = EIO;
            }
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        else {
            DWORD err = GetLastError();
            result.execError =
                (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
                    ? ENOENT
                    : EIO;
        }
    }

    free(cmdline);
    if (closein && hin != INVALID_HANDLE_VALUE)
        CloseHandle(hin);
    if (closeout && hout != INVALID_HANDLE_VALUE)
        CloseHandle(hout);
    return result;
}
#endif

#if defined(GAP_DISABLE_SUBPROCESS_CODE) ||                                   \
    !(defined(SYS_IS_MINGW) || defined(HAVE_FORK) || defined(HAVE_VFORK))
// no way to start a subprocess: signal failure
static SyProcessResult
SyExecuteProcess(Char * dir, Char * prg, Int in, Int out, Char * args[])
{
    SyProcessResult result = { 0, 0, ENOSYS };
    return result;
}
#endif

static Obj
FuncExecuteProcess(Obj self, Obj dir, Obj prg, Obj in, Obj out, Obj args)
{
    Obj    ExecArgs[1024];
    Char * ExecCArgs[1024];

    Obj tmp;
    Int i;

    RequireStringRep(SELF_NAME, dir);
    RequireStringRep(SELF_NAME, prg);
    Int iin = GetSmallInt(SELF_NAME, in);
    Int iout = GetSmallInt(SELF_NAME, out);
    RequirePlainList(SELF_NAME, args);

    // create an argument array
    for (i = 1; i <= LEN_PLIST(args); i++) {
        if (i == 1023)
            break;
        tmp = ELM_PLIST(args, i);
        RequireStringRep(SELF_NAME, tmp);
        ExecArgs[i] = tmp;
    }
    ExecCArgs[0] = CSTR_STRING(prg);
    ExecCArgs[i] = 0;
    for (i--; 0 < i; i--) {
        ExecCArgs[i] = CSTR_STRING(ExecArgs[i]);
    }
    if (SyWindow && out == INTOBJ_INT(1))    // standard output
        syWinPut(INT_INTOBJ(out), "@z", "");

    // execute the process
    SyProcessResult res = SyExecuteProcess(CSTR_STRING(dir), CSTR_STRING(prg),
                                           iin, iout, ExecCArgs);

    if (SyWindow && out == INTOBJ_INT(1))    // standard output
        syWinPut(INT_INTOBJ(out), "@mAgIc", "");

    // the program never ran
    if (res.execError != 0)
        return Fail;

    // killed by a signal: report it as a negative value, so that it cannot be
    // mistaken for an exit code
    if (res.termSignal != 0)
        return INTOBJ_INT(-res.termSignal);

    return ObjInt_UInt(res.exitCode);
}


/****************************************************************************
**
*F * * * * * * * * * * * * * initialize module * * * * * * * * * * * * * * *
*/

/****************************************************************************
**
*V  GVarFuncs . . . . . . . . . . . . . . . . . . list of functions to export
*/
static StructGVarFunc GVarFuncs[] = {

    GVAR_FUNC_3ARGS(CREATE_PTY_IOSTREAM, dir, prog, args),
    GVAR_FUNC_3ARGS(WRITE_IOSTREAM, stream, string, len),
    GVAR_FUNC_2ARGS(READ_IOSTREAM, stream, len),
    GVAR_FUNC_2ARGS(READ_IOSTREAM_NOWAIT, stream, len),
    GVAR_FUNC_1ARGS(KILL_CHILD_IOSTREAM, stream),
    GVAR_FUNC_1ARGS(CLOSE_PTY_IOSTREAM, stream),
    GVAR_FUNC_2ARGS(SIGNAL_CHILD_IOSTREAM, stream, signal),
    GVAR_FUNC_1ARGS(IS_BLOCKED_IOSTREAM, stream),
    GVAR_FUNC_1ARGS(FD_OF_IOSTREAM, stream),
#ifdef HPCGAP
    GVAR_FUNC_0ARGS(DEFAULT_SIGCHLD_HANDLER),
#endif
    GVAR_FUNC_5ARGS(ExecuteProcess, dir, prg, in, out, args),

    { 0, 0, 0, 0, 0 }
};

// FIXME/TODO: should probably do some checks preSave for open files etc and
// refuse to save if any are found

/****************************************************************************
**
*F  InitKernel( <module> ) . . . . . . .  initialise kernel data structures
*/
static Int InitKernel(StructInitInfo * module)
{
#if !defined(GAP_DISABLE_SUBPROCESS_CODE) && !defined(SYS_IS_MINGW)
    UInt i;
    PtyIOStreams[0].childPID = -1;
    for (i = 1; i < MAX_PTYS; i++) {
        PtyIOStreams[i].childPID = i - 1;
        PtyIOStreams[i].inuse = 0;
    }
    FreePtyIOStreams = MAX_PTYS - 1;

#if !defined(HPCGAP)
    // Set up the trap to detect future dying children
    signal(SIGCHLD, ChildStatusChanged);
#endif

#endif

    // init filters and functions
    InitHdlrFuncsFromTable(GVarFuncs);

    return 0;
}

/****************************************************************************
**
*F  InitLibrary( <module> ) . . . . . . .  initialise library data structures
*/
static Int InitLibrary(StructInitInfo * module)
{
    // init filters and functions
    InitGVarFuncsFromTable(GVarFuncs);

    return 0;
}

/****************************************************************************
**
*F  InitInfoSysFiles()  . . . . . . . . . . . . . . . table of init functions
*/
static StructInitInfo module = {
    // init struct using C99 designated initializers; for a full list of
    // fields, please refer to the definition of StructInitInfo
    .type = MODULE_BUILTIN,
    .name = "iostream",
    .initKernel = InitKernel,
    .initLibrary = InitLibrary,
};

StructInitInfo * InitInfoIOStream(void)
{
    return &module;
}
