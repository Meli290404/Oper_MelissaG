// system.h 
//	All global variables used in Nachos are defined here.
//
// Copyright (c) 1992-1993 The Regents of the University of California.
// All rights reserved.  See copyright.h for copyright notice and limitation 
// of liability and disclaimer of warranty provisions.
//
// Copyright (c) -2026 Universidad de Costa Rica

#ifndef SYSTEM_H
#define SYSTEM_H

#include "copyright.h"
#include "utility.h"
#include "thread.h"
#include "scheduler.h"
#include "interrupt.h"
#include "stats.h"
#include "timer.h"

// Initialization and cleanup routines
extern void Initialize(int argc, char **argv); 	// Initialization,
						// called before anything else
extern void Cleanup();				// Cleanup, called when
						// Nachos is done.

extern Thread *currentThread;			// the thread holding the CPU
extern Thread *threadToBeDestroyed;  		// the thread that just finished
extern Scheduler *scheduler;			// the ready list
extern Interrupt *interrupt;			// interrupt status
extern Statistics *stats;			// performance metrics
extern Timer *timer;				// the hardware alarm clock

#ifdef USER_PROGRAM
#include "machine.h"
extern Machine* machine;	// user program memory and registers
#endif

#ifdef FILESYS_NEEDED 		// FILESYS or FILESYS_STUB 
#include "filesys.h"
extern FileSystem  *fileSystem;
#endif

#ifdef VM
#include "bitmap.h"
#include "translate.h"

// el swap es un archivo de linux dividido en paginas, la regla es 2x la memoria
// pero nunca menos de 64 paginas, porque con 4 marcos no alcanzaria
#define PAGINAS_SWAP ( 2 * NumPhysPages > 64 ? 2 * NumPhysPages : 64 )

extern OpenFile * archivoSwap;		// archivo donde se guardan las paginas sacadas de memoria
extern BitMap * mapaSwap;		// paginas del swap ocupadas
extern int maximaPosicionSwap;		// pagina del swap mas alta que se ha usado

// tabla de paginas invertida: para cada marco, la entrada de la tabla de paginas
// del proceso que lo ocupa, sirve para actualizar a la victima cuando se reemplaza
extern TranslationEntry * tablaInvertida[ NumPhysPages ];
#endif

#ifdef FILESYS
#include "synchdisk.h"
extern SynchDisk   *synchDisk;
#endif

#ifdef NETWORK
#include "post.h"
extern PostOffice* postOffice;
#endif

#endif // SYSTEM_H
