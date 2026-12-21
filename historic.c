/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 */


//----------------------------------------------------------------------------------------------------------------------

#include "historic.h"

//----------------------------------------------------------------------------------------------------------------------

void CrearHistorica(tHistoric *h) {
    h->lastPos = -1; //lista vacia
}

bool HistoricaVacia(tHistoric *h) {
    return h->lastPos == -1;
}

void AnadirComando(char *comando, tHistoric *h) {
    if (h->lastPos == MAX-1)
        printf("Error: Lista historica de comandos llena\n");
    else {
        comando[strcspn(comando, "\n")] = '\0'; //Se cambia el salto de línea por fin de cadena para que sea más sencillo imprir el historial
        if (HistoricaVacia(h)) {//Lista vacia
            h->historico[0] = strdup(comando);
            h->lastPos = 0;
        }
        else {
            h->historico[h->lastPos + 1] = strdup(comando);
            h->lastPos++;
        }
    }
}

void EliminarComandos(tHistoric *h) {//Para la función historic -clear
    for (int i = h->lastPos; i >= 0; i--)
        free(h->historico[i]);
    h->lastPos = -1;
}

char *GetComando(tHistoric *h, int pos) {
    if (pos > h->lastPos || h->lastPos < 0)
        return NULL;
    else
        return h->historico[pos];
}

void ImprimirComandos(tHistoric *h) {
    for (int i = 0; i <= h->lastPos; i++) {
        printf("%d. %s\n", i, GetComando(h, i));
    }
}

void ImprimirLastComandos(tHistoric *h, int n) {
    int inicio = h->lastPos - n + 1;
    if (inicio < 0)
        inicio = 0;

    for (int i = inicio; i <= h->lastPos; i++) {
        printf("%d. %s\n", i, GetComando(h, i));
    }
}

void LiberarHistorica(tHistoric *h) {
    int i;
    for (i = 0; i <= h->lastPos; i++) {
        free(h->historico[i]);
        h->historico[i] = NULL;
    }
    h->lastPos = -1;
}