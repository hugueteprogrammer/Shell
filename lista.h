/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 *
 * Este fichero de cabecera define la estructura de datos y las funciones auxiliares para gestionar la lista de ficheros
 * abiertos en la shell. Cada fichero abierto se guarda en un nodo con su descriptor, nombre y modo de apertura.
 */

#ifndef LISTA_H
#define LISTA_H

//----------------------------------------------------------------------------------------------------------------------

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>

#define MAXCADENA 4096
#define MAXNAME 256
#define MAXARGS 100

//----------------------------------------------------------------------------------------------------------------------

typedef struct {
    int descriptor;        // descriptor
    char nombre[MAXNAME];  // nombre del fichero o descripción
    int mode;              // flags con los que se abrió el fichero
} Fichero;

typedef struct tNode *tPosL;

struct tNode {
    Fichero data;
    tPosL next;
};

typedef tPosL tList;

//----------------------------------------------------------------------------------------------------------------------

//Inicializa una lista vacía
void CreateEmptyList(tList *l);
//Devuelve true si la lista está vacía
bool IsEmptyList(tList l);
//Recorre e imprime por pantalla todos los ficheros abiertos
void ListarFicherosAbiertos(tList l);
//Inserta un nuevo fichero abierto en la lista
bool AnadirAFicherosAbiertos(tList *l, int descriptor, char nombre[], int mode);
// Elimina un fichero de la lista a partir de su descriptor
void EliminarDeFicherosAbiertos(tList *l, int descriptor);
// Devuelve el nombre de un fichero dado su descriptor, o NULL si no existe
char *NombreFicheroDescriptor(tList l, int descriptor);
void LiberarListaFicheros(tList *l);

#endif