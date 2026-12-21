/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 */

//----------------------------------------------------------------------------------------------------------------------

#include "procesos.h"

#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

//----------------------------------------------------------------------------------------------------------------------
/* Estructura para la tabla de señales */
struct SEN {
    char *nombre;
    int senal;
};

//las siguientes funciones nos permiten obtener el nombre de una senal a partir del número y viceversa
static struct SEN sigstrnum[]={
    {"HUP", SIGHUP},
    {"INT", SIGINT},
    {"QUIT", SIGQUIT},
    {"ILL", SIGILL},
    {"TRAP", SIGTRAP},
    {"ABRT", SIGABRT},
    {"IOT", SIGIOT},
    {"BUS", SIGBUS},
    {"FPE", SIGFPE},
    {"KILL", SIGKILL},
    {"USR1", SIGUSR1},
    {"SEGV", SIGSEGV},
    {"USR2", SIGUSR2},
    {"PIPE", SIGPIPE},
    {"ALRM", SIGALRM},
    {"TERM", SIGTERM},
    {"CHLD", SIGCHLD},
    {"CONT", SIGCONT},
    {"STOP", SIGSTOP},
    {"TSTP", SIGTSTP},
    {"TTIN", SIGTTIN},
    {"TTOU", SIGTTOU},
    {"URG", SIGURG},
    {"XCPU", SIGXCPU},
    {"XFSZ", SIGXFSZ},
    {"VTALRM", SIGVTALRM},
    {"PROF", SIGPROF},
    {"WINCH", SIGWINCH},
    {"IO", SIGIO},
    {"SYS", SIGSYS},
// senales que no hay en todas partes
    #ifdef SIGPOLL
    {"POLL", SIGPOLL},
    #endif
    #ifdef SIGPWR
    {"PWR", SIGPWR},
    #endif
    #ifdef SIGEMT
    {"EMT", SIGEMT},
    #endif
    #ifdef SIGINFO
    {"INFO", SIGINFO},
    #endif
    #ifdef SIGSTKFLT
    {"STKFLT", SIGSTKFLT},
    #endif
    #ifdef SIGCLD
    {"CLD", SIGCLD},
    #endif
    #ifdef SIGLOST
    {"LOST", SIGLOST},
    #endif
    #ifdef SIGCANCEL
    {"CANCEL", SIGCANCEL},
    #endif
    #ifdef SIGTHAW
    {"THAW", SIGTHAW},
    #endif
    #ifdef SIGFREEZE
    {"FREEZE", SIGFREEZE},
    #endif
    #ifdef SIGLWP
    {"LWP", SIGLWP},
    #endif
    #ifdef SIGWAITING
    {"WAITING", SIGWAITING},
    #endif
     {NULL,-1},
};//fin array sigstrnum

//devuelve el número de senal a partir del nombre
int ValorSenal(char * sen) {
    int i;
    for (i=0; sigstrnum[i].nombre!=NULL; i++)
        if (!strcmp(sen, sigstrnum[i].nombre))
            return sigstrnum[i].senal;
    return -1;
}

//devuelve el nombre senal a partir de la senal para sitios donde no hay 'sig2str'
char *NombreSenal(int sen) {
    int i;
    for (i=0; sigstrnum[i].nombre!=NULL; i++)
        if (sen==sigstrnum[i].senal)
            return sigstrnum[i].nombre;
    return ("SIGUNKNOWN");
}
//----------------------------------------------------------------------------------------------------------------------

void CrearListaProcesos(ListaProcesos *LP) {
    LP->head = NULL;
}

bool ListaProcesosIsEmpty(ListaProcesos LP) {
    return LP.head == NULL;
}

int InsertarProceso(ListaProcesos *LP, pid_t pid, char* comando) {
    NodoProceso *p;
    NodoProceso *nodo = malloc(sizeof(NodoProceso));
    if (nodo == NULL) {
        perror("Error al asignar memoria");
        return -1;
    }

    nodo->pid = pid;
    nodo->hora_lanzamiento = time(NULL);
    nodo->comando = strdup(comando);
    nodo->estado = ACTIVO;
    nodo->valor_retorno = 0;
    nodo->next = NULL;

    if (nodo->comando == NULL) {
        perror("Error al asignar memoria para el comando");
        free(nodo);
        return -1;
    }

    for (int i = 0; nodo->comando[i]!='\0'; i++ ) {
        if (nodo->comando[i] == '&') {
            nodo -> comando[i] = '\0';
            int j = i-1;
            while (j>=0 && nodo->comando[j] == ' ') {
                nodo->comando[j] = '\0';
                j--;
            }
            break;
        }
    }

    if (LP->head == NULL)
        LP->head = nodo;
    else {
        for (p = LP->head; p->next != NULL; p = p->next);
        p->next = nodo;
    }
    return 0;
}

void ActualizarEstado(NodoProceso *p) {
    int wstatus;
    pid_t res;

    //Si el proceso ya ha terminado entonces no tenemos que actualizar nada (daría error waitpid porque ya no existe para el S.O.)
    if (p->estado == TERMINADO || p->estado == SENALADO)
        return;

    res = waitpid(p->pid, &wstatus, WNOHANG | WUNTRACED | WCONTINUED);
    if (res == -1) { //Error (el proceso ya no existe o no es accesible)
        p -> estado = TERMINADO;
        p -> valor_retorno = -1;
    }
    else if (res == p->pid) { //Ha habido un cambio en el estado
        if (WIFEXITED(wstatus)) { //El proceso terminó con normalidad
            p -> estado = TERMINADO;
            p -> valor_retorno = WEXITSTATUS(wstatus);
        }
        else if (WIFSIGNALED(wstatus)) { //El proceso murió por una señal (Ctrl+C, Kill, SegFault...)
            p->estado = SENALADO;
            p->valor_retorno = WTERMSIG(wstatus);
        }
        else if (WIFSTOPPED(wstatus)) { //El proceso fue detenido (Ctrl+Z)
            p->estado = DETENIDO;
            p->valor_retorno =  WSTOPSIG(wstatus);
        }
        else if (WIFCONTINUED(wstatus)) { //El proceso ha sido reanudado
            p -> estado = ACTIVO;
            p->valor_retorno = 0; //El valor de retorno deja de ser relevante
        }
    }
    //Si no se cumplen ninguno de los if (res == 0) es que el estado del proceso no ha cambiado
}

void ImprimirListaProcesos(ListaProcesos *LP) {
    NodoProceso *p;
    struct passwd *info_usuario;
    struct tm *info_tiempo;
    char buffer_tiempo[20];
    int prioridad;
    char *nombre_senal;

    if (ListaProcesosIsEmpty(*LP)) {
        printf("La lista de procesos está vacía\n");
        return;
    }
    for (p = LP->head; p != NULL; p = p->next ) {
        ActualizarEstado(p);
        info_usuario = getpwuid(getuid());
        prioridad = getpriority(PRIO_PROCESS, p->pid); //Devuelve -1 si es un proceso muerto
        info_tiempo = localtime(&p->hora_lanzamiento);
        strftime(buffer_tiempo, sizeof(buffer_tiempo), "%Y/%m/%d %H:%M:%S", info_tiempo);

        printf("%d %s p=%d %s ", p->pid, info_usuario->pw_name, prioridad, buffer_tiempo);

        switch (p->estado) {
            case ACTIVO:
                printf("ACTIVO (000) %s\n", p->comando);
                break;

            case TERMINADO:
                printf("TERMINADO (%03d) %s\n", p->valor_retorno, p->comando);
                break;

            case SENALADO:
                nombre_senal = NombreSenal(p->valor_retorno);
                printf("SENALADO (%s) %s\n", nombre_senal, p->comando);
                break;

            case DETENIDO:
                nombre_senal = NombreSenal(p->valor_retorno);
                printf("DETENIDO (%s) %s\n", nombre_senal, p->comando);
                break;
        }
    }
}

void EliminarProceso(ListaProcesos *LP, int modo) {
    NodoProceso *p, *q, *prev;
    prev = NULL;

    for (p = LP -> head; p != NULL; p = q) {
        ActualizarEstado(p);
        q = p -> next;
        if ((p->estado == TERMINADO && modo == 0) || (p->estado == SENALADO && modo == 1)) {
            if (prev == NULL)
                LP -> head = p -> next;
            else
                prev -> next = p -> next;
            free(p->comando);
            free(p);
        }
        else
            prev = p;
    }
}

void LiberarListaProcesos(ListaProcesos *LP) {
    NodoProceso *p, *q;

    for (p = LP->head; p != NULL; p = q) {
        q = p -> next;
        free(p->comando);
        free(p);
    }
    LP -> head = NULL;
}
