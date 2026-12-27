/* Copyright (c) 2019-2026 hors<horsicq@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#ifndef XSCRIPTDEBUG_H
#define XSCRIPTDEBUG_H

/* Debugger of the signature scripts for QJSEngine. A plain C interface: the window that drives
 * it (DialogDIEScriptDebugger) uses nothing but these functions.
 *
 * Everything happens on the thread that runs the scripts. When a script has to stop, pPaused is
 * called; the script goes on as soon as pPaused returns, the way the last command says. Values,
 * frames and expressions are available only inside pPaused. Texts are UTF-8.
 *
 * Any thread may send XSCRIPTDEBUG_COMMAND_PAUSE and XSCRIPTDEBUG_COMMAND_STOP and use the
 * breakpoint functions, so a window on another thread stays alive whatever the script does. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct XSCRIPTDEBUG XSCRIPTDEBUG;

typedef enum XSCRIPTDEBUG_REASON {
    XSCRIPTDEBUG_REASON_NONE = 0,
    XSCRIPTDEBUG_REASON_PAUSE,      /* XSCRIPTDEBUG_COMMAND_PAUSE */
    XSCRIPTDEBUG_REASON_STEP,       /* A step has ended or the line of "run to" is reached */
    XSCRIPTDEBUG_REASON_BREAKPOINT, /* See xscriptdebug_breakpoint_hit() */
    XSCRIPTDEBUG_REASON_STATEMENT,  /* The line after a "debugger" statement */
    XSCRIPTDEBUG_REASON_EXCEPTION,  /* See xscriptdebug_exception_text() */
    XSCRIPTDEBUG_REASON_NEW_SCRIPT  /* The first line of a script */
} XSCRIPTDEBUG_REASON;

typedef enum XSCRIPTDEBUG_COMMAND {
    XSCRIPTDEBUG_COMMAND_CONTINUE = 0,
    XSCRIPTDEBUG_COMMAND_STEP_INTO,
    XSCRIPTDEBUG_COMMAND_STEP_OVER,
    XSCRIPTDEBUG_COMMAND_STEP_OUT,
    XSCRIPTDEBUG_COMMAND_NEXT_SCRIPT, /* Runs to the first line of the next script */
    XSCRIPTDEBUG_COMMAND_PAUSE,       /* Stops at the next line */
    XSCRIPTDEBUG_COMMAND_STOP         /* Ends the scripts; "try" cannot catch it */
} XSCRIPTDEBUG_COMMAND;

typedef enum XSCRIPTDEBUG_SCOPE {
    XSCRIPTDEBUG_SCOPE_LOCAL = 0, /* "this" and the variables of the function and its blocks */
    XSCRIPTDEBUG_SCOPE_CLOSURE,   /* Variables of the enclosing functions */
    XSCRIPTDEBUG_SCOPE_GLOBAL     /* What the scripts have added to the global object */
} XSCRIPTDEBUG_SCOPE;

typedef struct XSCRIPTDEBUG_CALLBACKS {
    size_t nSize; /* sizeof(XSCRIPTDEBUG_CALLBACKS) */
    void *pUser;
    void (*pPaused)(XSCRIPTDEBUG *pDebug, void *pUser);              /* Returns to let the script go on */
    void (*pIdle)(XSCRIPTDEBUG *pDebug, void *pUser);                /* Now and then while the scripts run */
    void (*pScript)(XSCRIPTDEBUG *pDebug, int nScript, void *pUser); /* A script is about to be evaluated */
} XSCRIPTDEBUG_CALLBACKS;

typedef struct XSCRIPTDEBUG_FRAME {
    const char *pScript;   /* Valid until the script goes on */
    const char *pFunction; /* Empty for the code outside of functions */
    int nLine;             /* From 1 */
} XSCRIPTDEBUG_FRAME;

typedef struct XSCRIPTDEBUG_VALUE {
    const char *pName;
    const char *pType; /* undefined, null, boolean, number, string, function, array, object, error */
    const char *pText;
    int nHandle; /* For xscriptdebug_children(), 0: has none */
} XSCRIPTDEBUG_VALUE;

typedef struct XSCRIPTDEBUG_VALUES {
    int nCount;
    int bTruncated; /* There were more */
    XSCRIPTDEBUG_VALUE *pValues;
} XSCRIPTDEBUG_VALUES;

typedef struct XSCRIPTDEBUG_BREAKPOINT {
    int nId;
    const char *pScript;    /* Valid until the breakpoint is changed */
    const char *pCondition; /* Empty: always */
    int nLine;
    int bEnabled;
    int nIgnoreCount; /* How many more times to pass it */
    int nHits;
} XSCRIPTDEBUG_BREAKPOINT;

/* Whether this program was built with what the debugger needs. Without it all calls do nothing. */
int xscriptdebug_is_available(void);

XSCRIPTDEBUG *xscriptdebug_create(const XSCRIPTDEBUG_CALLBACKS *pCallbacks);
void xscriptdebug_free(XSCRIPTDEBUG *pDebug);

/* pEngine: a QJSEngine that has not run any script yet. Detach before it is destroyed. */
int xscriptdebug_attach(XSCRIPTDEBUG *pDebug, void *pEngine);
void xscriptdebug_detach(XSCRIPTDEBUG *pDebug);

void xscriptdebug_command(XSCRIPTDEBUG *pDebug, XSCRIPTDEBUG_COMMAND command);
void xscriptdebug_run_to(XSCRIPTDEBUG *pDebug, const char *pScript, int nLine);
void xscriptdebug_set_pause_on_exception(XSCRIPTDEBUG *pDebug, int bPause);
int xscriptdebug_is_paused(const XSCRIPTDEBUG *pDebug);
int xscriptdebug_is_stopped(const XSCRIPTDEBUG *pDebug); /* After XSCRIPTDEBUG_COMMAND_STOP */
XSCRIPTDEBUG_REASON xscriptdebug_reason(const XSCRIPTDEBUG *pDebug);
const char *xscriptdebug_exception_text(const XSCRIPTDEBUG *pDebug);

/* Scripts in the order of their first use. The pointers are valid until the next script. */
int xscriptdebug_script_count(const XSCRIPTDEBUG *pDebug);
const char *xscriptdebug_script_name(const XSCRIPTDEBUG *pDebug, int nScript);
const char *xscriptdebug_script_text(const XSCRIPTDEBUG *pDebug, int nScript);

/* Breakpoints may be set before the script is known. Returns the id, 0 on error. */
int xscriptdebug_breakpoint_add(XSCRIPTDEBUG *pDebug, const char *pScript, int nLine);
int xscriptdebug_breakpoint_remove(XSCRIPTDEBUG *pDebug, int nId);
void xscriptdebug_breakpoint_clear(XSCRIPTDEBUG *pDebug);
int xscriptdebug_breakpoint_count(const XSCRIPTDEBUG *pDebug);
int xscriptdebug_breakpoint_get(const XSCRIPTDEBUG *pDebug, int nIndex, XSCRIPTDEBUG_BREAKPOINT *pBreakpoint);
int xscriptdebug_breakpoint_find(const XSCRIPTDEBUG *pDebug, const char *pScript, int nLine);
int xscriptdebug_breakpoint_set_enabled(XSCRIPTDEBUG *pDebug, int nId, int bEnabled);
int xscriptdebug_breakpoint_set_condition(XSCRIPTDEBUG *pDebug, int nId, const char *pCondition);
int xscriptdebug_breakpoint_set_ignore_count(XSCRIPTDEBUG *pDebug, int nId, int nCount);
int xscriptdebug_breakpoint_hit(const XSCRIPTDEBUG *pDebug);

/* Frame 0 is the current one. */
int xscriptdebug_frame_count(XSCRIPTDEBUG *pDebug);
int xscriptdebug_frame_get(XSCRIPTDEBUG *pDebug, int nFrame, XSCRIPTDEBUG_FRAME *pFrame);

/* Release the results with xscriptdebug_values_free(). */
XSCRIPTDEBUG_VALUES *xscriptdebug_variables(XSCRIPTDEBUG *pDebug, int nFrame, XSCRIPTDEBUG_SCOPE scope);
XSCRIPTDEBUG_VALUES *xscriptdebug_children(XSCRIPTDEBUG *pDebug, int nHandle);
/* One value: the result of the expression in this frame; its name is the expression and its type
 * is "error" when it has thrown an exception. An assignment changes the variable. */
XSCRIPTDEBUG_VALUES *xscriptdebug_evaluate(XSCRIPTDEBUG *pDebug, int nFrame, const char *pExpression);
void xscriptdebug_values_free(XSCRIPTDEBUG_VALUES *pValues);

#ifdef __cplusplus
}

class QJSEngine;
class QString;

/* For XScriptCache: tells the debugger of the engine, if any, about a script. */
void XScriptDebug_scriptEvaluated(QJSEngine *pEngine, const QString &sText, const QString &sFileName);
#endif

#endif /* XSCRIPTDEBUG_H */
