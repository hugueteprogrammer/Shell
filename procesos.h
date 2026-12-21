/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 *
 * Este fichero define la interfaz para la gestión de procesos en segundo plano (background). Implementa una lista
 * enlazada (ListaProcesos) que almacena el PID, estado y comando de cada proceso lanzado, permitiendo su seguimiento,
 * actualización de estado (waitpid) y eliminación una vez terminados
 */

#ifndef P0_PROCESOS_H
#define P0_PROCESOS_H

//----------------------------------------------------------------------------------------------------------------------

#include <sys/types.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <pwd.h>
#include <sys/resource.h>
#include <time.h>

//----------------------------------------------------------------------------------------------------------------------

typedef enum {
    ACTIVO,
    TERMINADO,
    DETENIDO,
    SENALADO
} tEstado;

typedef struct NodoProceso {
    pid_t pid;
    time_t hora_lanzamiento;
    char *comando;
    tEstado estado;
    int valor_retorno;

    struct NodoProceso *next;
} NodoProceso;

typedef struct {
    NodoProceso *head;
} ListaProcesos;

//----------------------------------------------------------------------------------------------------------------------

void CrearListaProcesos(ListaProcesos *LP);
bool ListaProcesosIsEmpty(ListaProcesos LP);

//Esta función solo se llama cuando lanzamos un proceso en segundo plano (usando &)
int InsertarProceso(ListaProcesos *LP, pid_t pid, char* comando);
//Dependiendo del modo borraremos los procesos terminados normalmente (-term, modo = 0), los terminados con señales (-sig, modo = 1)
void EliminarProceso(ListaProcesos *LP, int modo);
void ImprimirListaProcesos(ListaProcesos *LP);
void ActualizarEstado(NodoProceso *p);
void LiberarListaProcesos(ListaProcesos *LP);

#endif //P0_PROCESOS_H