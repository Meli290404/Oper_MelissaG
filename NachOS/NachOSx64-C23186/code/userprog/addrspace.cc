// addrspace.cc 
//	Routines to manage address spaces (executing user programs).
//
//	In order to run a user program, you must:
//
//	1. link with the -N -T 0 option 
//	2. run coff2noff to convert the object file to Nachos format
//		(Nachos object code format is essentially just a simpler
//		version of the UNIX executable object code format)
//	3. load the NOFF file into the Nachos file system
//		(if you haven't implemented the file system yet, you
//		don't need to do this last step)
//
// Copyright (c) 1992-1993 The Regents of the University of California.
// All rights reserved.  See copyright.h for copyright notice and limitation 
// of liability and disclaimer of warranty provisions.
//
// Copyright (c) -2026 Universidad de Costa Rica

#include "copyright.h"
#include "system.h"
#include "addrspace.h"
#include "noff.h"

//----------------------------------------------------------------------
// SwapHeader
// 	Do little endian to big endian conversion on the bytes in the 
//	object file header, in case the file was generated on a little
//	endian machine, and we're now running on a big endian machine.
//----------------------------------------------------------------------

static void 
SwapHeader (NoffHeader *noffH)
{
	noffH->noffMagic = WordToHost(noffH->noffMagic);
	noffH->code.size = WordToHost(noffH->code.size);
	noffH->code.virtualAddr = WordToHost(noffH->code.virtualAddr);
	noffH->code.inFileAddr = WordToHost(noffH->code.inFileAddr);
	noffH->initData.size = WordToHost(noffH->initData.size);
	noffH->initData.virtualAddr = WordToHost(noffH->initData.virtualAddr);
	noffH->initData.inFileAddr = WordToHost(noffH->initData.inFileAddr);
	noffH->uninitData.size = WordToHost(noffH->uninitData.size);
	noffH->uninitData.virtualAddr = WordToHost(noffH->uninitData.virtualAddr);
	noffH->uninitData.inFileAddr = WordToHost(noffH->uninitData.inFileAddr);
}

//----------------------------------------------------------------------
// AddrSpace::AddrSpace
// 	Create an address space to run a user program.
//	Load the program from a file "executable", and set everything
//	up so that we can start executing user instructions.
//
//	Assumes that the object code file is in NOFF format.
//
//	First, set up the translation from program memory to physical 
//	memory.  For now, this is really simple (1:1), since we are
//	only uniprogramming, and we have a single unsegmented page table
//
//	"executable" is the file containing the object code to load into memory
//----------------------------------------------------------------------

AddrSpace::AddrSpace(OpenFile *executable)
{
    NoffHeader noffH;
    unsigned int i, size;

    executable->ReadAt((char *)&noffH, sizeof(noffH), 0);
    if ((noffH.noffMagic != NOFFMAGIC) && 
		(WordToHost(noffH.noffMagic) == NOFFMAGIC))
    	SwapHeader(&noffH);
    ASSERT(noffH.noffMagic == NOFFMAGIC);

// how big is address space?
    size = noffH.code.size + noffH.initData.size + noffH.uninitData.size 
			+ UserStackSize;	// we need to increase the size
						// to leave room for the stack
    numPages = divRoundUp(size, PageSize);
    size = numPages * PageSize;

    paginasPila = divRoundUp( UserStackSize, PageSize );
    usuarios = new int;
    *usuarios = 1;			// este hilo usa el codigo y los datos

    DEBUG('a', "Initializing address space, num pages %d, size %d\n", 
					numPages, size);

#ifdef VM
    // memoria virtual: no se carga ninguna pagina, todas empiezan invalidas
    // y se traen a memoria cuando el programa las usa por primera vez
    ejecutable = executable;
    codigoInicio = noffH.code.virtualAddr;
    codigoTamano = noffH.code.size;
    codigoArchivo = noffH.code.inFileAddr;
    datosInicio = noffH.initData.virtualAddr;
    datosTamano = noffH.initData.size;
    datosArchivo = noffH.initData.inFileAddr;

    this->pageTable = new TranslationEntry[numPages];
    tablaCompartida = pageTable;
    for (i = 0; i < numPages; i++) {
	pageTable[i].virtualPage = i;
	pageTable[i].physicalPage = -1;
	pageTable[i].valid = false;		// todavia no esta en memoria
	pageTable[i].use = false;
	pageTable[i].dirty = false;
	pageTable[i].readOnly = false;
	pageTable[i].posicionSwap = -1;		// todavia no tiene copia en el swap
    }
#else
    // revisar que haya suficientes marcos libres para todo el programa
    ASSERT( numPages <= (unsigned int) machine->mapaMemoria->NumClear() );

    // tabla de paginas: cada pagina virtual recibe un marco libre del bitmap
    this->pageTable = new TranslationEntry[numPages];
    for (i = 0; i < numPages; i++) {
	pageTable[i].virtualPage = i;
	pageTable[i].physicalPage = machine->mapaMemoria->Find();	// busca un marco libre y lo marca ocupado
	pageTable[i].valid = true;
	pageTable[i].use = false;
	pageTable[i].dirty = false;
	pageTable[i].readOnly = false;

	// limpiar el marco para que los datos no inicializados y la pila empiecen en cero
	bzero( &machine->mainMemory[ pageTable[i].physicalPage * PageSize ], PageSize );

	DEBUG( 'v', "pagina virtual %d -> marco %d\n", i, pageTable[i].physicalPage );
    }

    // copiar el codigo y los datos inicializados pagina por pagina
    if (noffH.code.size > 0) {
        DEBUG('a', "Initializing code segment, at 0x%x, size %d\n", 
			noffH.code.virtualAddr, noffH.code.size);
        cargarSegmento( executable, noffH.code.virtualAddr, noffH.code.size, noffH.code.inFileAddr );
    }
    if (noffH.initData.size > 0) {
        DEBUG('a', "Initializing data segment, at 0x%x, size %d\n", 
			noffH.initData.virtualAddr, noffH.initData.size);
        cargarSegmento( executable, noffH.initData.virtualAddr, noffH.initData.size, noffH.initData.inFileAddr );
    }
#endif
}

//----------------------------------------------------------------------
// AddrSpace::cargarSegmento
// 	copia un segmento del ejecutable a memoria, un pedazo de pagina a la vez,
//	porque las paginas virtuales seguidas pueden estar en marcos separados
//----------------------------------------------------------------------

void AddrSpace::cargarSegmento( OpenFile * archivo, int direccionVirtual, int tamano, int posicionArchivo )
{
    while ( tamano > 0 ) {
        int pagina = direccionVirtual / PageSize;
        int desplazamiento = direccionVirtual % PageSize;
        int cantidad = PageSize - desplazamiento;	// lo que falta para terminar esta pagina

        if ( cantidad > tamano ) {
            cantidad = tamano;
        }

        int direccionFisica = pageTable[ pagina ].physicalPage * PageSize + desplazamiento;
        archivo->ReadAt( &machine->mainMemory[ direccionFisica ], cantidad, posicionArchivo );

        direccionVirtual += cantidad;
        posicionArchivo += cantidad;
        tamano -= cantidad;
    }
}

//----------------------------------------------------------------------
// AddrSpace::AddrSpace
// 	espacio de direcciones para un hilo creado con fork:
//	las paginas de codigo y datos apuntan a los mismos marcos del padre
//	y solo las paginas de la pila reciben marcos nuevos
//----------------------------------------------------------------------

AddrSpace::AddrSpace( AddrSpace * padre )
{
    numPages = padre->numPages;
    paginasPila = padre->paginasPila;

    // revisar que haya marcos libres para la pila del hijo
    ASSERT( paginasPila <= (unsigned int) machine->mapaMemoria->NumClear() );

    // el hijo se suma a los usuarios del codigo y los datos
    usuarios = padre->usuarios;
    (*usuarios)++;

    pageTable = new TranslationEntry[ numPages ];

#ifdef VM
    // el hijo usa las mismas entradas de codigo y datos que el padre,
    // asi cuando uno carga una pagina el otro tambien la ve en memoria
    tablaCompartida = padre->tablaCompartida;
    ejecutable = padre->ejecutable;
    codigoInicio = padre->codigoInicio;
    codigoTamano = padre->codigoTamano;
    codigoArchivo = padre->codigoArchivo;
    datosInicio = padre->datosInicio;
    datosTamano = padre->datosTamano;
    datosArchivo = padre->datosArchivo;

    // pila propia, tambien empieza fuera de memoria
    for ( unsigned int i = 0; i < numPages; i++ ) {
        pageTable[i].virtualPage = i;
        pageTable[i].physicalPage = -1;
        pageTable[i].valid = false;
        pageTable[i].use = false;
        pageTable[i].dirty = false;
        pageTable[i].readOnly = false;
        pageTable[i].posicionSwap = -1;
    }
#else
    unsigned int paginasCompartidas = numPages - paginasPila;
    
    // revisar que haya marcos libres para la pila del hijo
    ASSERT( paginasPila <= (unsigned int) machine->mapaMemoria->NumClear() );

    // codigo y datos: mismos marcos que el padre
    for ( unsigned int i = 0; i < paginasCompartidas; i++ ) {
        pageTable[i] = padre->pageTable[i];
        DEBUG( 'v', "hijo: pagina virtual %d -> marco %d compartido\n", i, pageTable[i].physicalPage );
    }

    // pila: marcos nuevos y limpios
    for ( unsigned int i = paginasCompartidas; i < numPages; i++ ) {
        pageTable[i].virtualPage = i;
        pageTable[i].physicalPage = machine->mapaMemoria->Find();
        pageTable[i].valid = true;
        pageTable[i].use = false;
        pageTable[i].dirty = false;
        pageTable[i].readOnly = false;
        bzero( &machine->mainMemory[ pageTable[i].physicalPage * PageSize ], PageSize );
        DEBUG( 'v', "hijo: pagina virtual %d -> marco %d de pila\n", i, pageTable[i].physicalPage );
    }
#endif
}

//----------------------------------------------------------------------
// AddrSpace::paginasNecesarias
// 	lee el encabezado del ejecutable y calcula cuantas paginas ocuparia,
//	sirve para revisar si hay memoria antes de crear el espacio
//----------------------------------------------------------------------

unsigned int AddrSpace::paginasNecesarias( OpenFile * ejecutable )
{
    NoffHeader noffH;
    unsigned int size;

    ejecutable->ReadAt((char *)&noffH, sizeof(noffH), 0);
    if ((noffH.noffMagic != NOFFMAGIC) && 
		(WordToHost(noffH.noffMagic) == NOFFMAGIC))
    	SwapHeader(&noffH);

    size = noffH.code.size + noffH.initData.size + noffH.uninitData.size + UserStackSize;
    return divRoundUp( size, PageSize );
}

//----------------------------------------------------------------------
// AddrSpace::~AddrSpace
// 	Dealloate an address space.  
//----------------------------------------------------------------------

AddrSpace::~AddrSpace()
{
   unsigned int paginasCompartidas = numPages - paginasPila;

#ifdef VM
   // la pila es solo de este hilo
   for ( unsigned int i = paginasCompartidas; i < numPages; i++ ) {
      liberarPagina( entrada( i ) );
   }

   // el codigo, los datos y el ejecutable se liberan cuando ya ningun hilo los usa
   (*usuarios)--;
   if ( *usuarios == 0 ) {
      for ( unsigned int i = 0; i < paginasCompartidas; i++ ) {
         liberarPagina( &tablaCompartida[ i ] );
      }
      delete usuarios;
      delete ejecutable;
      if ( tablaCompartida != pageTable ) {
         delete [] tablaCompartida;
      }
      delete [] pageTable;
   } else if ( tablaCompartida != pageTable ) {
      delete [] pageTable;	// la tabla del primer hilo se queda mientras sus hijos la usen
   }
#else

   // la pila es solo de este hilo, sus marcos siempre se devuelven
   for ( unsigned int i = paginasCompartidas; i < numPages; i++ ) {
      machine->mapaMemoria->Clear( pageTable[i].physicalPage );
   }

   // el codigo y los datos se devuelven solo cuando ya ningun hilo los usa
   (*usuarios)--;
   if ( *usuarios == 0 ) {
      for ( unsigned int i = 0; i < paginasCompartidas; i++ ) {
         machine->mapaMemoria->Clear( pageTable[i].physicalPage );
      }
      delete usuarios;
   }

   delete [] this->pageTable;
#endif
}

//----------------------------------------------------------------------
// AddrSpace::InitRegisters
// 	Set the initial values for the user-level register set.
//
// 	We write these directly into the "machine" registers, so
//	that we can immediately jump to user code.  Note that these
//	will be saved/restored into the currentThread->userRegisters
//	when this thread is context switched out.
//----------------------------------------------------------------------

void
AddrSpace::InitRegisters()
{
    int i;

    for (i = 0; i < NumTotalRegs; i++)
	machine->WriteRegister(i, 0);

    // Initial program counter -- must be location of "Start"
    machine->WriteRegister(PCReg, 0);	

    // Need to also tell MIPS where next instruction is, because
    // of branch delay possibility
    machine->WriteRegister(NextPCReg, 4);

   // Set the stack register to the end of the address space, where we
   // allocated the stack; but subtract off a bit, to make sure we don't
   // accidentally reference off the end!
    machine->WriteRegister(StackReg, numPages * PageSize - 16);
    DEBUG('a', "Initializing stack register to %d\n", numPages * PageSize - 16);
}

//----------------------------------------------------------------------
// AddrSpace::SaveState
// 	On a context switch, save any machine state, specific
//	to this address space, that needs saving.
//
//	For now, nothing!
//----------------------------------------------------------------------

void AddrSpace::SaveState() 
{
#ifdef USE_TLB
    // la tlb tiene los bits use y dirty mas recientes, se copian a la tabla de paginas
    // y se invalida porque el proximo hilo puede ser de otro proceso
    for ( int i = 0; i < TLBSize; i++ ) {
        if ( machine->tlb[ i ].valid ) {
            TranslationEntry * pagina = entrada( machine->tlb[ i ].virtualPage );
            if ( pagina->valid && pagina->physicalPage == machine->tlb[ i ].physicalPage ) {
                pagina->dirty = pagina->dirty || machine->tlb[ i ].dirty;
                pagina->use = pagina->use || machine->tlb[ i ].use;
            }
            machine->tlb[ i ].valid = false;
        }
    }
#endif
}

//----------------------------------------------------------------------
// AddrSpace::RestoreState
// 	On a context switch, restore the machine state so that
//	this address space can run.
//
//      For now, tell the machine where to find the page table.
//----------------------------------------------------------------------

void AddrSpace::RestoreState() 
{
#ifdef USE_TLB
    // con tlb la maquina no usa la tabla de paginas, la tlb empieza vacia
    // y se llena con las faltas de pagina de este hilo
    machine->pageTable = NULL;
    for ( int i = 0; i < TLBSize; i++ ) {
        machine->tlb[ i ].valid = false;
    }
#else
    machine->pageTable = pageTable;
    machine->pageTableSize = numPages;
#endif
}


#ifdef VM
//----------------------------------------------------------------------
// AddrSpace::entrada
// 	las paginas de codigo y datos estan en la tabla compartida con los hilos de fork,
//	las de la pila en la tabla propia del hilo
//----------------------------------------------------------------------

TranslationEntry * AddrSpace::entrada( unsigned int pagina )
{
    if ( pagina < numPages - paginasPila ) {
        return &tablaCompartida[ pagina ];
    }
    return &pageTable[ pagina ];
}

//----------------------------------------------------------------------
// AddrSpace::atenderFallo
// 	se llama con una pagefaultexception, la pagina puede no estar en memoria
//	o estar en memoria y solo faltar en la tlb
//----------------------------------------------------------------------

bool AddrSpace::atenderFallo( int direccion )
{
    unsigned int numero = (unsigned int) direccion / PageSize;

    // la direccion no pertenece al programa
    if ( numero >= numPages ) {
        printf( "Error: %s uso la direccion %d, fuera de sus %d paginas\n",
                currentThread->getName(), direccion, numPages );
        return false;
    }

    // sin interrupciones nadie mas cambia la memoria, el swap o la tlb mientras tanto
    IntStatus anterior = interrupt->SetLevel( IntOff );

    TranslationEntry * pagina = entrada( numero );
    if ( ! pagina->valid ) {		// la pagina no esta en memoria
        cargarPagina( pagina );
    }
    actualizarTLB( pagina );

    interrupt->SetLevel( anterior );
    return true;
}

//----------------------------------------------------------------------
// AddrSpace::cargarPagina
// 	busca un marco libre o saca a una victima, y trae la pagina:
//	del swap si tiene una copia ahi, si no del ejecutable, o en ceros
//	para datos no inicializados y pila
//----------------------------------------------------------------------

void AddrSpace::cargarPagina( TranslationEntry * pagina )
{
    stats->numPageFaults++;

    int marco = machine->mapaMemoria->Find();
    if ( marco == -1 ) {		// la memoria esta llena
        marco = liberarMarco();
    }

    char * destino = &machine->mainMemory[ marco * PageSize ];
    if ( pagina->posicionSwap != -1 ) {
        archivoSwap->ReadAt( destino, PageSize, pagina->posicionSwap * PageSize );
        stats->numDiskReads++;
        DEBUG( 'v', "pagina %d sale del swap %d al marco %d\n", pagina->virtualPage, pagina->posicionSwap, marco );
    } else {
        bzero( destino, PageSize );
        copiarDelEjecutable( pagina->virtualPage, destino );
        DEBUG( 'v', "pagina %d sale del ejecutable al marco %d\n", pagina->virtualPage, marco );
    }

    pagina->physicalPage = marco;
    pagina->valid = true;
    pagina->use = false;
    pagina->dirty = false;		// la copia del swap o del ejecutable esta al dia

    tablaInvertida[ marco ] = pagina;
    machine->contadorAccesos++;
    machine->usoMarco[ marco ] = machine->contadorAccesos;
}

//----------------------------------------------------------------------
// AddrSpace::copiarDelEjecutable
// 	una pagina puede tener codigo, datos inicializados, ambos o ninguno,
//	se copia solo la parte de cada segmento que cae dentro de la pagina
//----------------------------------------------------------------------

void AddrSpace::copiarDelEjecutable( int pagina, char * destino )
{
    int inicioPagina = pagina * PageSize;
    int finPagina = inicioPagina + PageSize;
    int inicios[ 2 ] = { codigoInicio, datosInicio };
    int tamanos[ 2 ] = { codigoTamano, datosTamano };
    int archivo[ 2 ] = { codigoArchivo, datosArchivo };

    for ( int s = 0; s < 2; s++ ) {
        int inicio = inicios[ s ] > inicioPagina ? inicios[ s ] : inicioPagina;
        int fin = inicios[ s ] + tamanos[ s ] < finPagina ? inicios[ s ] + tamanos[ s ] : finPagina;

        if ( tamanos[ s ] > 0 && inicio < fin ) {
            ejecutable->ReadAt( destino + ( inicio - inicioPagina ), fin - inicio,
                                archivo[ s ] + ( inicio - inicios[ s ] ) );
        }
    }
}

//----------------------------------------------------------------------
// AddrSpace::liberarMarco
// 	la victima es el marco usado hace mas tiempo, lru por registros,
//	si esta sucia se guarda en el swap, si esta limpia su copia en el swap
//	o en el ejecutable sigue sirviendo
//----------------------------------------------------------------------

int AddrSpace::liberarMarco()
{
    int victima = 0;

    for ( int marco = 1; marco < NumPhysPages; marco++ ) {
        if ( machine->usoMarco[ marco ] < machine->usoMarco[ victima ] ) {
            victima = marco;
        }
    }

    TranslationEntry * pagina = tablaInvertida[ victima ];
    ASSERT( pagina != NULL );

    // si la pagina esta en la tlb, ahi esta su bit dirty mas reciente
    for ( int i = 0; i < TLBSize; i++ ) {
        if ( machine->tlb[ i ].valid && machine->tlb[ i ].physicalPage == victima ) {
            pagina->dirty = pagina->dirty || machine->tlb[ i ].dirty;
            machine->tlb[ i ].valid = false;
        }
    }

    if ( pagina->dirty ) {
        if ( pagina->posicionSwap == -1 ) {	// primera vez que va al swap
            pagina->posicionSwap = mapaSwap->Find();
            if ( pagina->posicionSwap == -1 ) {
                printf( "Error: el swap de %d paginas esta lleno\n", PAGINAS_SWAP );
                ASSERT( false );
            }
            if ( pagina->posicionSwap > maximaPosicionSwap ) {
                maximaPosicionSwap = pagina->posicionSwap;
            }
        }
        archivoSwap->WriteAt( &machine->mainMemory[ victima * PageSize ], PageSize, pagina->posicionSwap * PageSize );
        stats->numDiskWrites++;
        DEBUG( 'v', "pagina %d del marco %d va al swap %d\n", pagina->virtualPage, victima, pagina->posicionSwap );
    }

    // la victima queda fuera de memoria en la tabla de paginas de su proceso
    pagina->valid = false;
    pagina->physicalPage = -1;
    tablaInvertida[ victima ] = NULL;

    return victima;
}

//----------------------------------------------------------------------
// AddrSpace::actualizarTLB
// 	usa una entrada libre de la tlb o reemplaza la usada hace mas tiempo
//----------------------------------------------------------------------

void AddrSpace::actualizarTLB( TranslationEntry * pagina )
{
    int ranura = -1;

    for ( int i = 0; i < TLBSize && ranura == -1; i++ ) {
        if ( ! machine->tlb[ i ].valid ) {
            ranura = i;
        }
    }

    if ( ranura == -1 ) {
        ranura = 0;
        for ( int i = 1; i < TLBSize; i++ ) {
            if ( machine->usoTLB[ i ] < machine->usoTLB[ ranura ] ) {
                ranura = i;
            }
        }

        // antes de reemplazarla, su bit dirty pasa a la tabla de paginas
        TranslationEntry * vieja = entrada( machine->tlb[ ranura ].virtualPage );
        vieja->dirty = vieja->dirty || machine->tlb[ ranura ].dirty;
        vieja->use = vieja->use || machine->tlb[ ranura ].use;
    }

    machine->tlb[ ranura ].virtualPage = pagina->virtualPage;
    machine->tlb[ ranura ].physicalPage = pagina->physicalPage;
    machine->tlb[ ranura ].valid = true;
    machine->tlb[ ranura ].readOnly = pagina->readOnly;
    machine->tlb[ ranura ].use = false;
    machine->tlb[ ranura ].dirty = pagina->dirty;

    machine->contadorAccesos++;
    machine->usoTLB[ ranura ] = machine->contadorAccesos;
}

//----------------------------------------------------------------------
// AddrSpace::liberarPagina
// 	cuando el proceso termina, su marco y su posicion del swap quedan libres
//----------------------------------------------------------------------

void AddrSpace::liberarPagina( TranslationEntry * pagina )
{
    if ( pagina->valid ) {
        for ( int i = 0; i < TLBSize; i++ ) {
            if ( machine->tlb[ i ].valid && machine->tlb[ i ].physicalPage == pagina->physicalPage ) {
                machine->tlb[ i ].valid = false;
            }
        }
        machine->mapaMemoria->Clear( pagina->physicalPage );
        tablaInvertida[ pagina->physicalPage ] = NULL;
        pagina->valid = false;
    }

    if ( pagina->posicionSwap != -1 ) {
        mapaSwap->Clear( pagina->posicionSwap );
        pagina->posicionSwap = -1;
    }
}
#endif
