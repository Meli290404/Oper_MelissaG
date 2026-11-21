# Proyecto 3: Memoria virtual de NachOS

**Melissa Garita Ch. — C23186**

## Notas sobre lo que se modificó

- **Versión `vm`:** todo lo nuevo está dentro de `#ifdef VM` / `#ifdef USE_TLB`, la versión de `userprog` del proyecto 2 no cambia.
- **Memoria:** con `VM`, `NumPhysPages` es 32, sin `VM` sigue en 128.
- **AddrSpace:** todas las páginas empiezan inválidas y se cargan cuando el programa las usa: del swap si tienen copia ahí, si no del ejecutable, y en ceros si son de datos no inicializados o de pila. El ejecutable queda abierto mientras el proceso existe.
- **Fork:** el hijo comparte las entradas de código y datos con el padre y tiene una pila propia.
- **SaveState y RestoreState:** pasan los bits `dirty` y `use` de la TLB a la tabla de páginas y vacían la TLB en cada cambio de contexto.
- **Excepción:** `PageFaultException` toma la dirección de `BadVAddrReg`, carga la página si no está en memoria y la pone en la TLB. Si la dirección no es del programa, lo termina con `Exit(-1)`.
- **LRU por registros** para los marcos y la TLB: `Translate` guarda un contador en cada acceso y la víctima es la del valor menor.
- **Tabla de páginas invertida:** para cada marco, la entrada de la tabla de páginas que lo ocupa.
- **Swap:** archivo `SWAP` con la regla 2x, mínimo 64 páginas, y un BitMap de posiciones. Solo las páginas sucias van al swap, el código nunca. El archivo se borra al terminar.
- **Concurrencia:** las interrupciones se apagan mientras se atiende una falta de página.
- **Estadísticas:** se cuentan aparte las páginas que no estaban en memoria y el total de `PageFaultException`, y al final se imprime un resumen con las lecturas y escrituras del swap.
- **Llamados al sistema:** las lecturas y escrituras del kernel en la memoria del usuario se reintentan cuando falta la página. Con `VM` también se aceptan los números de llamado sin `SC_User`, porque los `.lab` del profesor se compilaron así.
- **Programas del profesor:** `halt.2.lab`, `sort.lab`, `matmult5.lab` y `matmult20.lab` están en `test` como `halt2`, `sort`, `matmult5` y `matmult20`.

Archivos modificados: `machine/translate.h`, `machine/translate.cc`, `machine/machine.h`, `machine/machine.cc`, `machine/stats.h`, `machine/stats.cc`, `threads/system.h`, `threads/system.cc`, `userprog/addrspace.h`, `userprog/addrspace.cc`, `userprog/exception.cc`, `userprog/progtest.cc`.

## Compilación

```bash
cd code/vm
make depend
make
cp nachos nachos.1
```

## Ejecución

Todo se corre desde `code/vm`.

```bash
./nachos -x ../test/halt2
./nachos -x ../test/matmult5
./nachos -x ../test/matmult20
./nachos -x ../test/sort
```

**Shell** (se sale con `Ctrl+C`):
```bash
./nachos -x ../test/shell
--../test/sort
--../test/halt
```
```bash
./nachos -x ../test/shell
--../test/todos
```

**Con 4 marcos:** cambiar `NumPhysPages` de 32 a 4 en `machine/machine.h`, en el bloque `#ifdef VM`, y luego:
```bash
make
./nachos -x ../test/sort
./nachos -x ../test/matmult20
```

Para ver qué páginas entran y salen de memoria:
```bash
./nachos -d v -x ../test/halt2
```
