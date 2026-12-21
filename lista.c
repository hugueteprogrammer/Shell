/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 */


//----------------------------------------------------------------------------------------------------------------------

#include "lista.h"

//----------------------------------------------------------------------------------------------------------------------

void CreateEmptyList(tList * l) {
    *l = NULL;
}

bool IsEmptyList(tList l) {
    return (l == NULL);
}

void ListarFicherosAbiertos(tList l) {
    tPosL actual;
    for (int i = 0; i<20; i++) {
        int encontrado = 0;
        actual = l;
        while (actual != NULL) {
            if (actual->data.descriptor == i) {
                char modo[MAXNAME] = "";
                struct stat st;
                //Si son directorios o sus duplicados
                //Usamos fstat() porque necesitamos obtener información del descriptor abierto directamente, no del nombre del archivo.
                //Esto nos ayuda a detectar correctamente directorios o duplicados,
                //ya que un descriptor duplicado (dup/dup2) puede no tener un nombre válido
                //en el sistema de archivos, pero sigue apuntando al mismo objeto.
                if ((fstat(actual->data.descriptor, &st) == 0 && S_ISDIR(st.st_mode)) || strncmp(actual->data.nombre, "(/", 9) == 0) {
                    //La función lseek es una llamada al sistema que permite cambiar la posición del puntero de lectura/escritura de un descriptor de archivo abierto.
                    //Se utiliza para el acceso aleatorio a archivos, moviendo el puntero a una posición específica para leer o escribir datos en cualquier parte de un archivo.
                    off_t offset = lseek(actual->data.descriptor, 0, SEEK_CUR);
                    if (offset == -1) {
                        offset=0;
                    }
                    printf("descriptor: %d, offset: (%ld) -> %s\n", actual->data.descriptor, offset, actual->data.nombre);
                    encontrado = 1;
                    break;
                }
                //modos de acceso (solo uno posible)
                switch (actual->data.mode & O_ACCMODE) {
                    case O_RDONLY: strcat(modo, "O_RDONLY "); break;
                    case O_WRONLY: strcat(modo, "O_WRONLY "); break;
                    case O_RDWR:   strcat(modo, "O_RDWR "); break;
                    default: ;
                }
                //modos combinables (puede haber más de uno y puede ir acompañado de uno de los modos de acceso)
                if (actual->data.mode & O_CREAT)  strcat(modo, "O_CREAT ");
                if (actual->data.mode & O_EXCL)   strcat(modo, "O_EXCL ");
                if (actual->data.mode & O_APPEND) strcat(modo, "O_APPEND ");
                if (actual->data.mode & O_TRUNC)  strcat(modo, "O_TRUNC ");
                //Si son los primeros descriptores reservados
                if ((actual->data.descriptor <= 2 && i <= 2) || strncmp(actual->data.nombre, "dup 1", 5)==0 || strncmp(actual->data.nombre, "dup 2", 5)==0 || strncmp(actual->data.nombre, "dup 0", 5)==0) {
                    printf("descriptor: %d, offset: ( ) -> %s %s\n", actual->data.descriptor, actual->data.nombre, modo);
                    encontrado = 1;
                    break;
                }
                //Resto de casos
                //Obtenemos el offset real
                //La función lseek es una llamada al sistema que permite cambiar la posición del puntero de lectura/escritura de un descriptor de archivo abierto.
                //Se utiliza para el acceso aleatorio a archivos, moviendo el puntero a una posición específica para leer o escribir datos en cualquier parte de un archivo.
                off_t offset = lseek(actual->data.descriptor, 0, SEEK_CUR);
                if (offset == -1) {
                    offset=0;
                }
                printf("descriptor: %d, offset: (%ld) -> %s %s\n", actual->data.descriptor, offset, actual->data.nombre, modo);
                encontrado = 1;
            }
            actual = actual->next;
        }
        //si está vacío
        if (!encontrado) {
            printf("descriptor: %d, offset: ( ) -> no usado\n", i);
        }
    }
}

bool AnadirAFicherosAbiertos(tList *l, int descriptor, char nombre[], int mode) {
    tPosL q;
    q = malloc(sizeof(struct tNode));
    if (q == NULL) {
        return false;
    }
    else {
        q -> data.descriptor = descriptor;
        q -> data.mode = mode;
        strcpy(q->data.nombre, nombre);
        q -> next = NULL;
        if (IsEmptyList(*l)) //si la lista está vacía, el nuevo elemento es el primero
            *l = q;
        else { //resto de casos
            tPosL first = *l; //se guarda la primera posición para recorrer la lista y meter el elemento en la última posicion
            while (first->next != NULL) {
                first = first->next;
            }
            first->next = q;
        }
    }
    return true;
}

void EliminarDeFicherosAbiertos(tList *l, int descriptor) {
    tPosL actual = *l, prev = NULL;
    while (actual != NULL && actual->data.descriptor != descriptor) { //se mueven los elementos de la lista hasta encontrar el elemento pedido
        prev = actual;
        actual = actual -> next;
    }
    if (actual == NULL) { //no existe
        printf("No se encontró el descriptor %d en la lista\n", descriptor);
    }
    else {
        if (prev == NULL) { //el nodo que se tiene que eliminar es el primero
            *l = actual -> next;
        }
        else { //resto de casos *l = actual -> next;
            prev -> next = actual -> next;
        }
        free(actual);
        printf("Descriptor %d eliminado\n", descriptor);
    }
}

char * NombreFicheroDescriptor(tList l, int descriptor) {
    tPosL actual = l;
    while (actual != NULL) {
        if (actual->data.descriptor == descriptor) {
            return actual->data.nombre;
        }
        actual = actual->next;
    }
    return NULL;
}

void LiberarListaFicheros(tList *l) {
    tPosL p = *l;
    tPosL q;

    while (p != NULL) {
        q = p;
        p = p -> next;

        free(q);
    }
    *l = NULL;
}