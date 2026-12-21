/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 */

//----------------------------------------------------------------------------------------------------------------------

#include "memoria.h"

//----------------------------------------------------------------------------------------------------------------------

void CrearListaMemoria(ListaBloques *L) {
    L->head = NULL;
}

bool MemoriaisEmpty(ListaBloques L) {
    return L.head == NULL;
}

bool BloqueisEmpty(BloqueMemoria *M) {
    return M == NULL;
}

void insertarBloque(ListaBloques *L, void *addr, size_t tamano, time_t tiempo, TipoAsignacion Tipo, key_t key, char* fichero, int df) {
    BloqueMemoria *p;
    BloqueMemoria *nodo = (BloqueMemoria *) malloc(sizeof(BloqueMemoria));

    if (nodo == NULL) {
        perror("Error al asignar memoria");
        return;
    }
    nodo->next = NULL;
    nodo->direccion = addr;
    nodo->tamano = tamano;
    nodo->tiempo = tiempo;
    nodo->Tipo = Tipo;
    if (Tipo == SHARED_MEM)
        nodo->info_extra.clave = key;
    else if (Tipo == MMAP_FILE && fichero != NULL) {
        strncpy(nodo->info_extra.mmap_info.nombre_fichero, fichero, 255);
        nodo->info_extra.mmap_info.nombre_fichero[255] = '\0';
        nodo->info_extra.mmap_info.descriptor_fichero = df;
    }
    if (L->head == NULL)
        L->head = nodo;
    else {
        for (p = L->head; p->next != NULL; p = p->next);
        p->next = nodo;
    }
}

void *BuscarBloqueShared(ListaBloques L, key_t key, size_t *tamano) {
    BloqueMemoria *actual = L.head;

    while (actual != NULL) {
        if (actual->Tipo == SHARED_MEM && actual->info_extra.clave == key) {
            if (tamano != NULL)
                *tamano = actual->tamano;
            return actual->direccion;
        }
        actual = actual->next;
    }
    return NULL;
}

int EliminarBloquePorDireccion(ListaBloques *L, void *addr) {
    BloqueMemoria *actual = L->head;
    BloqueMemoria *previo = NULL;

    while (actual != NULL && actual->direccion != addr) {
        previo = actual;
        actual = actual->next;
    }
    if (actual == NULL) {
        //No encontrado
        return 0;
    }
   //Eliminar el nodo
    if (previo == NULL) {
        L->head = actual->next;
    }
    else {
        previo->next = actual->next;
    }
    free(actual);
    return 1;
}

void* BuscarBloquePorTamano(ListaBloques L, size_t tam) {
    BloqueMemoria *p;

    for (p = L.head; p != NULL && p->tamano != tam; p = p->next);
    if (p == NULL)
        return NULL;
    return p->direccion;
}

void* BuscarBloquePorClave(ListaBloques L, key_t clave) {
    BloqueMemoria *p;

    for (p = L.head; p != NULL; p = p->next)
        if (p->Tipo == SHARED_MEM && p->info_extra.clave == clave)
            return p->direccion;
    return NULL;
}

void* BuscarBloquePorFichero(ListaBloques L, char *fichero) {
    BloqueMemoria *p;

    for (p = L.head; p != NULL; p = p->next)
        if (p->Tipo == MMAP_FILE && strcmp(p->info_extra.mmap_info.nombre_fichero,fichero)==0)
            return p->direccion;
    return NULL;
}

void* BuscarBloquePorDireccion (ListaBloques L, void *addr) {
    BloqueMemoria *actual; // Asumo que BloqueMemoria es el tipo de nodo de la lista
    actual = L.head;

    // Recorremos la lista hasta que el puntero sea NULL (fin de la lista)
    while (actual != NULL) {
        // Comparamos la dirección del bloque actual con la dirección buscada
        if (actual->direccion == addr) {
            return actual; // ¡Bloque encontrado! Devolvemos el nodo.
        }
        actual = actual->next;
    }
    // Si el bucle termina sin encontrar el bloque, devolvemos NULL.
    return NULL;
}

//obtiene la representación en string del TipoAsignacion.
char *get_tipo_str(TipoAsignacion Tipo) {
    switch (Tipo) {
        case MALLOC_MEM: return "MALLOC";
        case SHARED_MEM: return "SHARED";
        case MMAP_FILE: return "MMAP";
        default: return "DESCONOCIDO";
    }
}

//Imprime la información de un bloque.
void imprimirBloque(BloqueMemoria *M) {
    if (BloqueisEmpty(M))
        return;
    char buffer[26];
    char *tipo_str = get_tipo_str(M->Tipo);

    strftime(buffer, 26, "%Y-%m-%d %H:%M:%S", localtime(&M->tiempo));
    printf("%18p | %-16zu | %-20s | %s",
           M->direccion, M->tamano, buffer, tipo_str);
    if (M->Tipo == SHARED_MEM) {
        printf(" (Clave: %d)", M->info_extra.clave); // %#lx imprime en hexadecimal
    } else if (M->Tipo == MMAP_FILE) {
        printf(" (Fichero: %s; Descriptor: %d)", M->info_extra.mmap_info.nombre_fichero, M->info_extra.mmap_info.descriptor_fichero);
    }
    printf("\n");
}

void listarBloques(ListaBloques L, TipoAsignacion Tipo) {
    int count = 0;
    BloqueMemoria *p;

    if (MemoriaisEmpty(L)) {
        printf("La lista esta vacia\n");
        return;
    }
    p = L.head;
    printf("\n--- LISTA DE BLOQUES DE MEMORIA (%s) ---\n",
           (Tipo == -1) ? "TODOS" : get_tipo_str(Tipo)); // Usar -1 como "Todos" si fuera necesario
    printf("%-18s | %-16s | %-20s | TIPO\n", "Dirección", "Tamaño (bytes)", "Asignado en");
    printf("----------------------------------------------------------------------------------\n");
    while (p != NULL) {
        // Si Tipo es "todos" o el tipo coincide
        if (Tipo == -1 || p->Tipo == Tipo) {
            imprimirBloque(p);
            count++;
        }
        p = p->next;
    }
    printf("----------------------------------------------------------------------------------\n");
    if (count == 0)
        printf("No se encontraron bloques del tipo: %s.\n", get_tipo_str(Tipo));
}

void LiberarMemoria(ListaBloques *L) {
    BloqueMemoria *p, *q;

    for (p = L->head; p != NULL; p = q) {
        q = p->next;
        if (p->Tipo == MALLOC_MEM)
            free(p->direccion);
        else if (p->Tipo == MMAP_FILE) {
            if (munmap(p->direccion, p->tamano) == -1)
                perror("munmap");
            close(p->info_extra.mmap_info.descriptor_fichero);
        }
        else {
            if (shmdt(p->direccion)==-1)
                perror("Error al desvincular memoria compartida");
        }
        free(p);
    }
    L->head = NULL;
}

size_t TamanoBloque(ListaBloques L, void *addr) {
    BloqueMemoria *p;

    for (p = L.head; p != NULL; p = p->next) {
        if (p->direccion == addr)
            return p->tamano;
    }
    return 0; //dirección no encontrada o lista vacía
}

int DescriptorBloque(ListaBloques L, void *addr) {
    BloqueMemoria *p;

    for (p = L.head; p != NULL; p = p->next)
        if (p->direccion == addr && p->Tipo == MMAP_FILE)
            return p->info_extra.mmap_info.descriptor_fichero;
    return -1;
}