/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 *
 * Este fichero de cabecera define la estructura de datos y las funciones para implementar el historial de comandos que
 * entran en la Shell
 */

#ifndef P0_HISTORIC_H
#define P0_HISTORIC_H

//----------------------------------------------------------------------------------------------------------------------

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX 4096

//----------------------------------------------------------------------------------------------------------------------

typedef int tPosH;
typedef struct {
    char *historico[MAX];
    tPosH lastPos;
}tHistoric;

//----------------------------------------------------------------------------------------------------------------------

//Inicializa la estructura del histórico dejándola vacía
void CrearHistorica(tHistoric *h);
//Añade un nuevo comando al histórico
void AnadirComando(char *comando, tHistoric *h);
//Elimina todos los comandos guardados en el histórico
void EliminarComandos(tHistoric *h);
//Devuelve el comando almacenado en la posición N (o NULL si no existe)
char *GetComando(tHistoric *h, int N);
//devuelve true si el histórico está vacío
bool HistoricaVacia(tHistoric *h);
void ImprimirComandos(tHistoric *h);
void LiberarHistorica(tHistoric *h);
void ImprimirLastComandos(tHistoric *h, int inicio);

#endif