// addrspace.h 
//	Data structures to keep track of executing user programs 
//	(address spaces).
//
//	For now, we don't keep any information about address spaces.
//	The user level CPU state is saved and restored in the thread
//	executing the user program (see thread.h).
//
// Copyright (c) 1992-1993 The Regents of the University of California.
// All rights reserved.  See copyright.h for copyright notice and limitation 
// of liability and disclaimer of warranty provisions.
//
// Copyright (c) -2026 Universidad de Costa Rica

#ifndef ADDRSPACE_H
#define ADDRSPACE_H

#include "copyright.h"
#include "filesys.h"

#define UserStackSize		1280 	// increase this as necessary!

class AddrSpace {
  public:
    AddrSpace(OpenFile *executable);	// Create an address space,
					// initializing it with the program
					// stored in the file "executable"
    AddrSpace( AddrSpace * padre );	// espacio para un hilo creado con fork, comparte codigo y datos con el padre
    ~AddrSpace();			// De-allocate an address space

    static unsigned int paginasNecesarias( OpenFile * ejecutable );	// paginas que ocuparia el programa
    unsigned int paginasDePila() { return paginasPila; }		// paginas que necesita cada hilo nuevo

    void InitRegisters();		// Initialize user-level CPU registers,
					// before jumping to user code

    void SaveState();			// Save/restore address space-specific
    void RestoreState();		// info on a context switch 
#ifdef VM
    bool atenderFallo( int direccion );	// resuelve una pagefaultexception, falso si la direccion no es del proceso
#endif

  private:
    void cargarSegmento( OpenFile * archivo, int direccionVirtual, int tamano, int posicionArchivo );
    TranslationEntry *pageTable;	// Assume linear page table translation
					// for now!
    unsigned int numPages;		// Number of pages in the virtual 
					// address space
    unsigned int paginasPila;		// las ultimas paginas de la tabla son la pila propia de este hilo
    int * usuarios;			// cuantos hilos comparten el codigo y los datos, compartido entre padre e hijos
#ifdef VM
    TranslationEntry * entrada( unsigned int pagina );	// entrada de la tabla de paginas de esa pagina virtual
    void cargarPagina( TranslationEntry * pagina );	// trae la pagina a un marco desde el swap o el ejecutable
    void copiarDelEjecutable( int pagina, char * destino );	// copia la parte de codigo y datos inicializados de la pagina
    int liberarMarco();					// saca de memoria a la victima de lru y devuelve su marco
    void actualizarTLB( TranslationEntry * pagina );	// pone la pagina en la tlb reemplazando por lru
    void liberarPagina( TranslationEntry * pagina );	// devuelve el marco y la posicion del swap de una pagina

    TranslationEntry * tablaCompartida;	// entradas de codigo y datos, las comparten los hilos de fork
    OpenFile * ejecutable;		// queda abierto para cargar las paginas cuando hacen falta
    int codigoInicio, codigoTamano, codigoArchivo;	// segmento de codigo del ejecutable
    int datosInicio, datosTamano, datosArchivo;	// segmento de datos inicializados del ejecutable
#endif
};

#endif // ADDRSPACE_H
