//
// mutex.c
// 
// A Stata plugin that uses an on-disk file as a locking
// mechanism.  The plugin is loaded using:
//
//     . program mutex, plugin
//
// The plugin can manage a single lock only.  A lock is
// acquired using the "lock" action with a filename that
// all synchronized instances of the program will use:
//
//     . plugin call mutex, lock "../xls-lock-file"
//
// The program will block until the lock has been acquired.
// After the program has completed the section of code
// that must be serialized, the lock is released:
//
//     . plugin call mutex, unlock
//
// and any other instance waiting on the lock may be the
// one to acquire it and continue its execution.
//
// Dr. J Frey
// University of Delaware, IT-RCI
//

#include "stplugin.h"
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>

/**
 * The actions to which the command responds.
 */
typedef enum {
    kMutexActionLock = 0,   /*!< create the file and acquire the lock on it */
    kMutexActionUnlock,     /*!< drop the lock that was acquired */
    kMutexActionInvalid     /*!< action passed to the plugin was not one of the above */
} MutexAction;

/**
 * Tokens associated with the actions enumerated above.
 * The string the caller can pass to request a given action.  Case
 * does not matter -- "LOCK" or "Lock" or "lock" will all match.
 */
static const char
MutexActionTokens[kMutexActionInvalid] = {
    "lock",
    "unlock" };

/**
 * Parse an action string
 * Turn a string passed to the plugin by the user into a value
 * from the \ref MutexAction enumeration.
 * @param arg       the string
 * @return          the MutexAction being requested, or
 *                  kMutexActionInvalid if \p arg is not one
 *                  of the accepted terms.
 */
static
MutexAction
MutexActionParse(
    const char  *arg
)
{
    MutexAction action = kMutexActionLock;
    while ( action < kMutexActionInvalid ) {
        if ( strcasecmp(arg, MutexActionTokens[action]) == 0 ) break;
        action++;
    }
    return action;
}

/**
 * Stata output channel
 * The API can send strings of text back to Stata to print in the
 * shell/log file.  There are two distinct channels:  one for general
 * output and one specifically for errors.
 */
typedef enum {
    kMutexPrintfChannelInfo,    /*!< general info */
    kMutexPrintfChannelError    /*!< errors */
} MutexPrintfChannel;

/**
 * Formatted output conversion to a Stata channel
 * Akin to the printf() function, the \p fmt string includes tokens
 * for which printf() will substitute the value of variables passed
 * after the \fmt argument.
 *
 * The formatted output is limited to 1 KiB of space; the calls to
 * this function in the main function of the plugin are unlikely to
 * exceed that limit.
 * @param channel       the Stata output channel used to print the
 *                      formatted text
 * @param fmt           the printf() format string
 * @param ...           additional arguments that printf() will
 *                      substitute into the \p fmt string
 */
static
void
MutexPrintf(
    MutexPrintfChannel  channel,
    const char          *fmt,
    ...
)
{
    static char         sbuffer[1024];
    va_list             argv;
    
    va_start(argv, fmt);
    vsnprintf(sbuffer, sizeof(sbuffer), fmt, argv);
    va_end(argv);
    switch ( channel ) {
        case kMutexPrintfChannelInfo:
            SF_display(sbuffer);
            break;
        case kMutexPrintfChannelError:
            SF_error(sbuffer);
            break;
    }
}

/**
 * The Stata plugin entry point
 * The Stata `plugin call mutex, …` command calls this function
 * with all arguments after the comma passed in the \p argv
 * array of strings.  The function parses the first argument as
 * the action to be taken; for a "lock" command a second argument
 * (the lock file name) is mandatory.
 *
 * The lock_fd and lock_fname variables hold the opened file
 * descriptor and a copy of the lock file name across calls to
 * this function, so that an eventual "unlock" command will affect
 * the file that was opened and locked by the "lock" command.
 * @param argc      the number of arguments passed to this
 *                  function
 * @param argv      the array of arguments (as C strings)
 * @return          an integer indicative of success (0) or
 *                  error (non-zero)
 */
STDLL
stata_call(
    int                 argc,
    const char*         argv[]
)
{
    static int          lock_fd = -1;
    static const char   *lock_fname = NULL;
    
    ST_retcode          st_rc = 0;
    
    //
    // Calling scheme:
    //
    //     plugin call mutex, <action> {<filename>}
    //
    // where action is either "lock" or "unlock"
    //
    if ( argc < 1 ) {
        SF_error("Invalid use of mutex plugin\n");
        SF_error("Use:  plugin call mutex, (lock|unlock) {<filename>}\n");
        st_rc = -1;
    } else {
        switch ( MutexActionParse(argv[0]) ) {
            
            case kMutexActionLock: {
                if ( argc != 2 ) {
                    SF_error("Two arguments required:  plugin call mutex, lock <filename>\n");
                    st_rc = -1;
                }
                if ( lock_fd >= 0 ) {
                    MutexPrintf(kMutexPrintfChannelError,
                            "A lock has already been held on '%s'\n", lock_fname);
                    st_rc = -1;
                } else {
                    lock_fd = open(argv[1], O_CREAT | O_NOFOLLOW, S_IWUSR | S_IRUSR);
                    
                    if ( lock_fd >= 0 ) {
                        lock_fname = strdup(argv[1]);
                        if ( lock_fname ) {
                            int     rc;
                            time_t  ts, te;
                            
                            ts = time(NULL);
                            MutexPrintf(kMutexPrintfChannelInfo,
                                    "Acquiring lock on '%s'...\n", lock_fname);
                            rc = flock(lock_fd, LOCK_EX);
                            te = time(NULL);
                            if ( rc ) {
                                MutexPrintf(kMutexPrintfChannelError,
                                        "Failed to acquire lock on '%s' after %d second(s):  errno = %d\n",
                                        lock_fname, (int)(te - ts), errno);
                                st_rc = errno;      
                                close(lock_fd);
                                lock_fd = -1;
                                free((void*)lock_fname);
                                lock_fname = NULL;
                            } else {
                                MutexPrintf(kMutexPrintfChannelInfo,
                                        "Lock acquired on '%s' after %d second(s)",
                                        lock_fname, (int)(te - ts));
                                st_rc = 0;
                            }
                        } else {
                            SF_error("Failed to copy lock file name\n");
                            st_rc = ENOMEM;      
                            close(lock_fd);
                        }
                    } else {
                        MutexPrintf(kMutexPrintfChannelError,
                                "Failed to open lock file '%s':  errno = %d\n",
                                argv[1], errno);
                        st_rc = errno;
                    }
                }
                break;
            }
        
            case kMutexActionUnlock: {
                if ( lock_fd < 0 ) {
                    SF_error("Mutex unlock requested with no lock in place\n");
                    st_rc = -1;
                } else {
                    int     rc = flock(lock_fd, LOCK_UN);
                    
                    if ( rc != 0 ) {
                        MutexPrintf(kMutexPrintfChannelError, 
                                "Mutex unlock of '%s' failed with Unix error %d\n",
                                lock_fname, rc);
                        st_rc = -1;
                    } else {
                        MutexPrintf(kMutexPrintfChannelInfo,
                                "Mutex unlock of '%s' successful",
                                lock_fname);
                        st_rc = 0;
                    }
                    close(lock_fd);
                    lock_fd = -1;
                    free((void*)lock_fname);
                    lock_fname = NULL;
                    break;
                }
                break;
            }
        
            case kMutexActionInvalid: {
                MutexPrintf(kMutexPrintfChannelError,
                        "Invalid mutex action '%s':  valid actions are 'lock' and 'unlock'\n",
                        argv[0]);
                st_rc = -1;
                break;
            }
            
        }
    }
    return st_rc;
}
