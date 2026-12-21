/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 *
 * Este archivo define la estructura de nodo para una lista dinámica enlazada simple que almacena información de cada
 * bloque de memoria asignado por los comandos de la shell, incluyendo su tipo, tamaño, dirección y tiempo de asignación.
 */

#ifndef MEMORIA_H
#define MEMORIA_H

//----------------------------------------------------------------------------------------------------------------------

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/ipc.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <unistd.h>

//----------------------------------------------------------------------------------------------------------------------

typedef enum {
    MALLOC_MEM,
    SHARED_MEM,
    MMAP_FILE,
}TipoAsignacion;

typedef struct BloqueMemoria {
    void *direccion;
    size_t tamano;
    time_t tiempo;
    TipoAsignacion Tipo;
    union {
        // Para SHARED_MEM:
        key_t clave;
        // Para MMAP_FILE:
        struct {
            char nombre_fichero[256]; // Nombre del archivo
            int descriptor_fichero;   // Descriptor de archivo
        } mmap_info;
    } info_extra;
    struct BloqueMemoria *next;
}BloqueMemoria;

typedef struct {
    BloqueMemoria *head;
}ListaBloques;

//----------------------------------------------------------------------------------------------------------------------

//Inicializa una lista (establece ListaBloques a NULL)
void CrearListaMemoria(ListaBloques *L);
//Comprueba si la lista de bloques esta vacia
bool MemoriaisEmpty(ListaBloques L);
//Comprueba si el bloque esta abierto
bool BloqueisEmpty(BloqueMemoria *M);
//inserta un elemento en el bloque con toda su información
void insertarBloque(ListaBloques *L, void *addr, size_t tamano, time_t tiempo, TipoAsignacion Tipo, key_t key, char* fichero, int df);
//Busca y elimina un bloque por su dirección.
int EliminarBloquePorDireccion(ListaBloques *L, void *addr);
//Libera toda la memoria utilizada por la lista de bloques.
void LiberarMemoria(ListaBloques *L);
//Imprime los bloques reservados del tipo que le pasemos (o la lista entera si pasamos -1)
void listarBloques(ListaBloques L, TipoAsignacion Tipo);
// Busca la dirección y el tamaño de un bloque SHARED_MEM por su clave.
void *BuscarBloqueShared(ListaBloques L, key_t key, size_t *tamano_out);
//Devuelve el primer bloque de tamaño tam encontrado
void* BuscarBloquePorTamano(ListaBloques L, size_t tam);
//Devuelve el primer bloque con clave key encontrado
void* BuscarBloquePorClave(ListaBloques L, key_t key);
//Devuelve el primer bloque asociado al fichero pasado como argumento
void* BuscarBloquePorFichero(ListaBloques L, char* fichero);
//Recorre la lista de bloques de memoria (ListaBloques) y devolverá el puntero al nodo BloqueMemoria cuyo campo de dirección coincida con la dirección buscada.
void* BuscarBloquePorDireccion (ListaBloques L, void *addr);
//Devuelve el tamaño del bloque con dirección addr (devuelve -1 si la función falla)
size_t TamanoBloque(ListaBloques L, void *addr);
//Devuelve el descriptor del fichero asociado a un bloque de memoria
int DescriptorBloque(ListaBloques L, void *addr);

#endif