/*
 * ARM64 signal handling routines
 *
 * Copyright 2010-2013 André Hentschel
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

// Like signal_x86_64.c this only keeps the minimal signal handling on stack

#if defined(__aarch64__) && defined(__APPLE__)

#include "config.h"

#include <execinfo.h>
#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/ucontext.h>
#include <unistd.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "unix_private.h"
#include "wine/exception.h"

#define REG_sig(reg_name, context) ((context)->uc_mcontext->__ss.__ ## reg_name)
#define REGn_sig(reg_num, context) ((context)->uc_mcontext->__ss.__x[reg_num])

#define SP_sig(context)            REG_sig(sp, context)
#define PC_sig(context)            REG_sig(pc, context)
#define PSTATE_sig(context)        REG_sig(cpsr, context)
#define FP_sig(context)            REG_sig(fp, context)
#define LR_sig(context)            REG_sig(lr, context)

#define ESR_ELx_EC(esr)            (((DWORD64)(esr) >> 26) & 0x3f)
#define ESR_ELx_EC_IABT_LOW        0x20
#define ESR_ELx_EC_IABT_CUR        0x21
#define ESR_ELx_EC_PC_ALIGN        0x22
#define ESR_ELx_EC_FP_EXC64        0x2c
#define ESR_ELx_ISS_DABT_WNR       0x40
#define ESR_ELx_ISS_FP_IOF         0x01      /* invalid operation */
#define ESR_ELx_ISS_FP_DZF         0x02      /* divide by zero */
#define ESR_ELx_ISS_FP_OFF         0x04      /* overflow */
#define ESR_ELx_ISS_FP_UFF         0x08      /* underflow */
#define ESR_ELx_ISS_FP_IXF         0x10      /* inexact */
#define ESR_ELx_ISS_FP_IDF         0x80      /* input denormal */
#define ESR_ELx_ISS_FP_TFV         0x800000  /* the bits above are valid */

extern NTSTATUS virtual_handle_fault( struct thread_data *data, EXCEPTION_RECORD *rec, void *stack );

static DWORD64 get_fault_esr( const ucontext_t *sigcontext )
{
    return sigcontext->uc_mcontext->__es.__esr;
}

static void save_context( CONTEXT *context, const ucontext_t *sigcontext )
{
    context->ContextFlags = CONTEXT_FULL;
    memcpy( context->X, &REGn_sig( 0, sigcontext ), 29 * sizeof(context->X[0]) );
    context->Fp   = FP_sig(sigcontext);
    context->Lr   = LR_sig(sigcontext);
    context->Sp   = SP_sig(sigcontext);
    context->Pc   = PC_sig(sigcontext);
    context->Cpsr = PSTATE_sig(sigcontext);
    context->Fpcr = sigcontext->uc_mcontext->__ns.__fpcr;
    context->Fpsr = sigcontext->uc_mcontext->__ns.__fpsr;
    memcpy( context->V, sigcontext->uc_mcontext->__ns.__v, sizeof(context->V) );
}

static void restore_context( const CONTEXT *context, ucontext_t *sigcontext )
{
    memcpy( &REGn_sig( 0, sigcontext ), context->X, 29 * sizeof(context->X[0]) );
    FP_sig(sigcontext)     = context->Fp;
    LR_sig(sigcontext)     = context->Lr;
    SP_sig(sigcontext)     = context->Sp;
    PC_sig(sigcontext)     = context->Pc;
    PSTATE_sig(sigcontext) = context->Cpsr;
    sigcontext->uc_mcontext->__ns.__fpcr = context->Fpcr;
    sigcontext->uc_mcontext->__ns.__fpsr = context->Fpsr;
    memcpy( sigcontext->uc_mcontext->__ns.__v, context->V, sizeof(context->V) );
}

static void print_unhandled( int signal, const ucontext_t *sigcontext, const EXCEPTION_RECORD *rec )
{
    void *frames[64] = { (void *)PC_sig(sigcontext), (void *)LR_sig(sigcontext) };
    int count = 2;

    fprintf( stderr, "Unhandled signal %d at %p, address %p\n", signal, rec->ExceptionAddress,
             rec->NumberParameters == 2 ? (void *)rec->ExceptionInformation[1] : NULL );
    fflush( stderr );
    /* a call to a bad address leaves nothing to unwind but the link register */
    count += backtrace_from_fp( (void *)FP_sig(sigcontext), frames + count, ARRAY_SIZE(frames) - count );
    backtrace_symbols_fd( frames, count, STDERR_FILENO );
}

// Hacked for dows to be super rudimentary
static void setup_raise_exception( int signal, ucontext_t *sigcontext, EXCEPTION_RECORD *rec, CONTEXT *context )
{
    /* threads that are not registered in dows have no TEB, looking for frames there would fault again */
    BOOL has_teb = !!NtCurrentTeb();
    EXCEPTION_REGISTRATION_RECORD *er = has_teb ? __wine_get_frame() : NULL;

    while (er)
    {
        EXCEPTION_REGISTRATION_RECORD *dispatcher = er;

        switch (er->Handler( rec, er, context, &dispatcher ))
        {
        case ExceptionContinueExecution:
            restore_context( context, sigcontext );
            return;
        case ExceptionContinueSearch:
            er = er->Prev;
            break;
        default:
            abort();
        }
    }

    if (!has_teb) fprintf( stderr, "Thread is not registered in dows, dows_thread_init() was not called\n" );
    print_unhandled( signal, sigcontext, rec );

    /* nobody handles it: run the instruction again to crash where it happened */
    struct sigaction sig_act = { .sa_handler = SIG_DFL };
    sigaction( signal, &sig_act, NULL );
}

static DWORD get_access_fault( DWORD64 esr )
{
    switch (ESR_ELx_EC(esr))
    {
    case ESR_ELx_EC_IABT_LOW:
    case ESR_ELx_EC_IABT_CUR:
    case ESR_ELx_EC_PC_ALIGN:
        return EXCEPTION_EXECUTE_FAULT;
    default:
        return (esr & ESR_ELx_ISS_DABT_WNR) ? EXCEPTION_WRITE_FAULT : EXCEPTION_READ_FAULT;
    }
}

static DWORD get_fp_exception_code( DWORD64 esr )
{
    if (!(esr & ESR_ELx_ISS_FP_TFV)) return EXCEPTION_FLT_INVALID_OPERATION;
    if (esr & ESR_ELx_ISS_FP_IOF) return EXCEPTION_FLT_INVALID_OPERATION;
    if (esr & ESR_ELx_ISS_FP_DZF) return EXCEPTION_FLT_DIVIDE_BY_ZERO;
    /* inexact may come together with overflow and underflow, so it is checked after them */
    if (esr & ESR_ELx_ISS_FP_OFF) return EXCEPTION_FLT_OVERFLOW;
    if (esr & ESR_ELx_ISS_FP_UFF) return EXCEPTION_FLT_UNDERFLOW;
    if (esr & ESR_ELx_ISS_FP_IXF) return EXCEPTION_FLT_INEXACT_RESULT;
    if (esr & ESR_ELx_ISS_FP_IDF) return EXCEPTION_FLT_DENORMAL_OPERAND;
    return EXCEPTION_FLT_INVALID_OPERATION;
}

/**********************************************************************
 *		segv_handler
 *
 * Handler for SIGSEGV and SIGBUS. macOS uses the latter for protected pages.
 */
static void segv_handler( int signal, siginfo_t *siginfo, void *_sigcontext )
{
    ucontext_t *sigcontext = _sigcontext;
    EXCEPTION_RECORD rec = { .ExceptionAddress = (void *)PC_sig(sigcontext) };
    CONTEXT context;

    rec.NumberParameters = 2;
    rec.ExceptionInformation[0] = get_access_fault( get_fault_esr( sigcontext ));
    rec.ExceptionInformation[1] = (ULONG_PTR)siginfo->si_addr;
    if (!virtual_handle_fault( NULL, &rec, (void *)SP_sig(sigcontext) )) return;

    save_context( &context, sigcontext );
    setup_raise_exception( signal, sigcontext, &rec, &context );
}

/**********************************************************************
 *		ill_handler
 *
 * Handler for SIGILL. macOS also uses it for floating point traps.
 */
static void ill_handler( int signal, siginfo_t *siginfo, void *_sigcontext )
{
    ucontext_t *sigcontext = _sigcontext;
    EXCEPTION_RECORD rec = { .ExceptionCode = EXCEPTION_ILLEGAL_INSTRUCTION,
                             .ExceptionAddress = (void *)PC_sig(sigcontext) };
    DWORD64 esr = get_fault_esr( sigcontext );
    CONTEXT context;

    if (ESR_ELx_EC(esr) == ESR_ELx_EC_FP_EXC64) rec.ExceptionCode = get_fp_exception_code( esr );

    save_context( &context, sigcontext );
    setup_raise_exception( signal, sigcontext, &rec, &context );
}

/**********************************************************************
 *		fpe_handler
 *
 * Handler for SIGFPE.
 */
static void fpe_handler( int signal, siginfo_t *siginfo, void *_sigcontext )
{
    ucontext_t *sigcontext = _sigcontext;
    EXCEPTION_RECORD rec = { .ExceptionAddress = (void *)PC_sig(sigcontext) };
    CONTEXT context;

    switch (siginfo->si_code)
    {
    case FPE_FLTSUB: rec.ExceptionCode = EXCEPTION_ARRAY_BOUNDS_EXCEEDED; break;
    case FPE_INTDIV: rec.ExceptionCode = EXCEPTION_INT_DIVIDE_BY_ZERO; break;
    case FPE_INTOVF: rec.ExceptionCode = EXCEPTION_INT_OVERFLOW; break;
    case FPE_FLTDIV: rec.ExceptionCode = EXCEPTION_FLT_DIVIDE_BY_ZERO; break;
    case FPE_FLTOVF: rec.ExceptionCode = EXCEPTION_FLT_OVERFLOW; break;
    case FPE_FLTUND: rec.ExceptionCode = EXCEPTION_FLT_UNDERFLOW; break;
    case FPE_FLTRES: rec.ExceptionCode = EXCEPTION_FLT_INEXACT_RESULT; break;
    default:         rec.ExceptionCode = EXCEPTION_FLT_INVALID_OPERATION; break;
    }

    save_context( &context, sigcontext );
    setup_raise_exception( signal, sigcontext, &rec, &context );
}

/**********************************************************************
 *		signal_init_process
 */
void signal_init_process( TEB *teb )
{
    struct sigaction sig_act;

    sigemptyset( &sig_act.sa_mask );
    sigaddset( &sig_act.sa_mask, SIGALRM );
    sigaddset( &sig_act.sa_mask, SIGIO );
    sigaddset( &sig_act.sa_mask, SIGINT );
    sigaddset( &sig_act.sa_mask, SIGHUP );
    sigaddset( &sig_act.sa_mask, SIGQUIT );
    sigaddset( &sig_act.sa_mask, SIGUSR1 );
    sigaddset( &sig_act.sa_mask, SIGUSR2 );
    sigaddset( &sig_act.sa_mask, SIGCHLD );
    sig_act.sa_flags = SA_SIGINFO | SA_RESTART;

    sig_act.sa_sigaction = fpe_handler;
    if (sigaction( SIGFPE, &sig_act, NULL ) == -1) goto error;
    /* exception filters write to PAGE_EXECUTE_READWRITE memory, that faults to swap W and X */
    sig_act.sa_flags |= SA_NODEFER;
    sig_act.sa_sigaction = segv_handler;
    if (sigaction( SIGSEGV, &sig_act, NULL ) == -1) goto error;
    if (sigaction( SIGBUS, &sig_act, NULL ) == -1) goto error;
    sig_act.sa_flags &= ~SA_NODEFER;
    sig_act.sa_sigaction = ill_handler;
    if (sigaction( SIGILL, &sig_act, NULL ) == -1) goto error;

    return;

 error:
    perror("sigaction");
    exit(1);
}

#endif  /* __aarch64__ && __APPLE__ */
