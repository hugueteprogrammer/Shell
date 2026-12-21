/*
 * Autores: Hugo Fernández Hernández y Víctor Devesa Fernández
 */

//------------------------------------ INCLUDES ------------------------------------------------------------------------

#include "lista.h"
#include "historic.h"
#include "memoria.h"
#include "procesos.h"

#include <ctype.h>
#include <sys/utsname.h>
#include <dirent.h>
#include <pwd.h>
#include <grp.h>
#include <sys/wait.h>
#include <sys/resource.h>

#define TAMANO 8192
#define MAXVAR 1024

//----------------------------------------------------------------------------------------------------------------------

//Estructura de parámetros para mostrar directorios
//length: salida larga (long) o corta (short)
//hidden: mostrar ficheros ocultos o no
//recursive: 0 = norec, 1 = reca, 2 = recb
//linked:mostrar información de enlaces simbólicos
typedef struct {
    bool length;
    bool hidden;
    int recursive;
    bool linked;
}Estados;

extern char **environ;     /* Variable estándar de POSIX */
char **arg3_env;           /* Guardaremos aquí el 3er arg del main */
//------------------------------------ FUNCIONES DE AYUDA --------------------------------------------------------------

//Separa una cadena en tokens (argumentos). Retorna el número de argumentos detectados
int TrocearCadena(char * cadena, char * args[]){
    int i=1;
    if ((args[0]=strtok(cadena," \n\t"))==NULL)
        return 0;
    while ((args[i]=strtok(NULL," \n\t"))!=NULL)
        i++;
    return i;
}

//Utiliza la máscara S_IFMT (0170000) para aislar los bits de formato (tipo de archivo). Devuelve el carácter que representa el tipo de archivo según la convención 'ls -l'.
char LetraTF (mode_t m){
    switch (m&S_IFMT) { /*and bit a bit con los bits de formato,0170000 */
        case S_IFSOCK: return 's'; /*socket */
        case S_IFLNK: return 'l'; /*symbolic link*/
        case S_IFREG: return '-'; /* fichero normal*/
        case S_IFBLK: return 'b'; /*block device*/
        case S_IFDIR: return 'd'; /*directorio */
        case S_IFCHR: return 'c'; /*char device*/
        case S_IFIFO: return 'p'; /*pipe*/
        default: return '?'; /*desconocido, no deberia aparecer*/
    }
}

//Convierte el modo completo de un archivo (mode_t) a su representación alfanumérica de 11 caracteres, similar a la salida de 'ls -l'.
char * ConvierteModo2 (mode_t m){
    static char permisos[12];
    strcpy (permisos,"---------- ");

    permisos[0]=LetraTF(m);
    if (m&S_IRUSR) permisos[1]='r';    /*propietario*/
    if (m&S_IWUSR) permisos[2]='w';
    if (m&S_IXUSR) permisos[3]='x';
    if (m&S_IRGRP) permisos[4]='r';    /*grupo*/
    if (m&S_IWGRP) permisos[5]='w';
    if (m&S_IXGRP) permisos[6]='x';
    if (m&S_IROTH) permisos[7]='r';    /*resto*/
    if (m&S_IWOTH) permisos[8]='w';
    if (m&S_IXOTH) permisos[9]='x';
    if (m&S_ISUID) permisos[3]='s';    /*setuid, setgid y stickybit*/
    if (m&S_ISGID) permisos[6]='s';
    if (m&S_ISVTX) permisos[9]='t';

    return permisos;
}

//Rellena un bloque de memoria con un valor de byte constante.
void LlenarMemoria (void *p, size_t cont, unsigned char byte){
    unsigned char *arr=(unsigned char *) p;
    size_t i;

    for (i=0; i<cont;i++)
		arr[i]=byte;
}

//Crea o se adjunta a un segmento de memoria compartida (Shared Memory).
void * ObtenerMemoriaShmget (ListaBloques *B, key_t clave, size_t tam){
    void * p;
    int aux,id,flags=0777; /*los 9 bits menos significativos de los flags:permisos*/
    struct shmid_ds s;
    time_t tiempo = time(NULL);

    if (tam)     /*tam distito de 0 indica crear */
        flags=flags | IPC_CREAT | IPC_EXCL; /*cuando no es crear pasamos de tamano 0*/
    if (clave==IPC_PRIVATE){  /*no nos vale*/
        errno=EINVAL;
        return NULL;
    }
    if ((id=shmget(clave, tam, flags))==-1)
        return (NULL);
    if ((p=shmat(id,NULL,0))==(void*) -1){
        aux=errno;
        if (tam)
             shmctl(id,IPC_RMID,NULL);
        errno=aux;
        return NULL;
    }
    shmctl(id,IPC_STAT,&s); /* si no es crear, necesitamos el tamano, que es s.shm_segsz*/
    insertarBloque(B, p, s.shm_segsz, tiempo, 1, clave, NULL, -1);
    return p;
}

//Implementa el comando para crear un nuevo segmento de memoria compartida System V.
void do_SharedCreate (ListaBloques *B, char *tr[]){
    key_t cl;
    size_t tam;
    void *p;

    if (tr[0]==NULL || tr[1]==NULL) {
        listarBloques(*B,SHARED_MEM);
        return;
    }

    cl=(key_t)  strtoul(tr[0],NULL,10);
    tam=(size_t) strtoul(tr[1],NULL,10);

    if (tam==0) {
        printf ("No se asignan bloques de 0 bytes\n");
        return;
    }
    if ((p=ObtenerMemoriaShmget(B,cl,tam))!=NULL)
        printf ("Asignados %lu bytes en %p\n",(unsigned long) tam, p);
    else
        printf ("Imposible asignar memoria compartida clave %lu:%s\n",(unsigned long) cl,strerror(errno));
}

//Implementa el comando para adjuntar (conectar) a un segmento de memoria compartida System V ya existente.
void do_Shared (ListaBloques *B, char *tr[]){
    key_t cl;
    void *p;

    if (tr[0]==NULL) {
        listarBloques(*B,SHARED_MEM);
        return;
    }

    cl=(key_t) strtoul(tr[0],NULL,10);

    if ((p=ObtenerMemoriaShmget(B,cl,0))!=NULL)
        printf ("Asignada memoria compartida de clave %lu en %p\n",(unsigned long) cl, p);
    else
        printf ("Imposible asignar memoria compartida clave %lu:%s\n",(unsigned long) cl,strerror(errno));
}

//implementa el comando para liberar o desvincular un segmento de memoria compartida System V de la lista de bloques gestionada por el proceso y del propio espacio de direcciones del proceso.
void doSharedFree (ListaBloques *B, char *key){
    key_t cl;
    void *p;
    size_t tam;

    cl = (key_t) strtoul(key, NULL, 10);

    //llamamos a la funcion de la lista que devuelve la direccion donde está la memoria de clave cl
    // 1. Buscar la dirección (p) del bloque por su clave
    if ((p=BuscarBloqueShared(*B,cl, &tam))==NULL){
        printf ("No hay bloque de esa clave mapeado en el proceso\n");
        return;
    }
    // 2. Desvincular la memoria compartida del proceso (liberación del sistema)
    if (shmdt(p)==-1) {
        perror("Error al desvincular memoria compartida");
        return;
    }
    // 3. Eliminar el nodo de gestión por su dirección
    // Usamos EliminarBloquePorDireccion porque es la forma más limpia de eliminar
    // el nodo de gestión tras haber usado 'p' para la liberación del sistema.
    if (EliminarBloquePorDireccion(B,p)==0) /*elimino el nodo */
        printf ("Advertencia: Se desvinculó (shmdt) %p pero falló la eliminación del nodo de lista.\n", p);
    else
        printf ("Desvinculada (shmdt) memoria compartida en %p y nodo de gestión eliminado.\n", p);
}

//asigna la memoria de un fichero del sistema de archivos al espacio de direcciones del proceso utilizando la llamada al sistema mmap (Memory Mapping).
void *MapearFichero (tList *L, ListaBloques *B, char * fichero, int protection){
    int df, map=MAP_PRIVATE,modo=O_RDONLY;
    struct stat s;
    void *p;
    time_t tiempo = time(NULL);

    if (protection&PROT_WRITE)
        modo=O_RDWR;
    if (stat(fichero,&s)==-1 || (df=open(fichero, modo))==-1)
        return NULL;
    if ((p=mmap (NULL,s.st_size, protection,map,df,0))==MAP_FAILED)
        return NULL;

    insertarBloque(B, p, s.st_size, tiempo, MMAP_FILE, -1, fichero, df);
    AnadirAFicherosAbiertos(L, df, fichero, modo);
    return p;
}

//libera y desvincula un bloque de memoria que previamente fue mapeado a un fichero mediante
void DesmapearFichero(tList *L, ListaBloques *B, char *fichero) {
    void *p;
    size_t size;
    int df;

    if ((p = BuscarBloquePorFichero(*B,fichero))==NULL) {
        printf("Error: No existe ningun bloque de memeoria asociado al fichero %s", fichero);
        return;
    }
    if ((df = DescriptorBloque(*B,p))==-1) {
        printf("Error: No se pudo encontrar el descriptor del fichero %s", fichero);
        return;
    }
    if ((size = TamanoBloque(*B,p))==0) {
        printf("Error: No encontrado el tamaño del bloque asociado al fichero %s", fichero);
        return;
    }
    if (munmap(p,size) == -1) {
        perror("munmap");
        return;
    }
    EliminarBloquePorDireccion(B,p);
    EliminarDeFicherosAbiertos(L,df);
}

//Implementa el comando de mapeo de memoria de ficheros (mmap) a través de la interfaz de usuario.
//Permite al usuario especificar un archivo y los permisos deseados para el mapeo.
void do_Mmap(tList *L, ListaBloques *B, char *arg[]){
     char *perm;
     void *p;
     int protection=0;

     if (arg[0]==NULL) {
         listarBloques(*B,MMAP_FILE);
         return;
     }
     if ((perm=arg[1])!=NULL && strlen(perm)<4) {
         if (strchr(perm,'r')!=NULL) protection|=PROT_READ;
         if (strchr(perm,'w')!=NULL) protection|=PROT_WRITE;
         if (strchr(perm,'x')!=NULL) protection|=PROT_EXEC;
     }
     if ((p=MapearFichero(L,B,arg[0],protection))==NULL)
         perror ("Imposible mapear fichero");
     else
         printf ("fichero %s mapeado en %p\n", arg[0], p);
}

//implementa el comando para marcar un segmento de memoria compartida System V para su eliminación (destrucción).
void do_SharedDelkey (char *args[]){
    key_t clave;
    int id;
    char *key=args[0];

    if (key==NULL || (clave=(key_t) strtoul(key,NULL,10))==IPC_PRIVATE){
        printf ("      delkey necesita clave_valida\n");
        return;
    }
    if ((id=shmget(clave,0,0666))==-1){
        perror ("shmget: imposible obtener memoria compartida");
        return;
    }
    if (shmctl(id,IPC_RMID,NULL)==-1)
        perror ("shmctl: imposible eliminar memoria compartida\n");
}

//convierte una cadena de caracteres que representa una dirección de memoria hexadecimal en un puntero real
void * CadenatoPointer (char * s){
    void *p;
    sscanf(s,"%p",&p);
    if (p==NULL)
        errno=EFAULT;
    return p;
}

//implementa un comando para mostrar el mapa de memoria del proceso actual (la distribución de sus regiones de memoria código, datos, pila, montículo, mapeos de ficheros, etc.).
void Do_pmap (void) /*sin argumentos*/{
    pid_t pid;       /*hace el pmap (o equivalente) del proceso actual*/
    char elpid[32];
    char *argv[4]={"pmap",elpid,NULL};

    sprintf (elpid,"%d", (int) getpid());
    if ((pid=fork())==-1){
        perror ("Imposible crear proceso");
        return;
    }
    if (pid==0){
        if (execvp(argv[0],argv)==-1)
            perror("cannot execute pmap (linux, solaris)");

        argv[0]="procstat"; argv[1]="vm"; argv[2]=elpid; argv[3]=NULL;
        if (execvp(argv[0],argv)==-1)/*No hay pmap, probamos procstat FreeBSD */
            perror("cannot execute procstat (FreeBSD)");

        argv[0]="procmap",argv[1]=elpid;argv[2]=NULL;
        if (execvp(argv[0],argv)==-1)  /*probamos procmap OpenBSD*/
            perror("cannot execute procmap (OpenBSD)");

        argv[0]="vmmap"; argv[1]="-interleave"; argv[2]=elpid;argv[3]=NULL;
        if (execvp(argv[0],argv)==-1) /*probamos vmmap Mac-OS*/
            perror("cannot execute vmmap (Mac-OS)");
        exit(1);
    }
    waitpid (pid,NULL,0);
}

//busca una variable en el entorno que se le pasa como parámetro devuelve la posicion de la variable en el entorno, -1 si no existe
int BuscarVariable (char * var, char *e[]){
    int pos=0;
    char aux[MAXVAR];

    strcpy (aux,var);
    strcat (aux,"=");

    while (e[pos]!=NULL)
        if (!strncmp(e[pos],aux,strlen(aux)))
            return pos;
        else
            pos++;
    errno=ENOENT;   /*no hay tal variable*/
    return -1;
}

//Cambia una variable en el entorno que se le pasa como parámetro. Lo hace diréctamente sin usar putenv
int CambiarVariable(char * var, char * valor, char *e[]) {
    int pos;
    char *aux;

    if ((pos=BuscarVariable(var,e))==-1)
        return -1;

    if ((aux=(char *)malloc(strlen(var)+strlen(valor)+2))==NULL)
        return -1;
    strcpy(aux,var);
    strcat(aux,"=");
    strcat(aux,valor);
    e[pos]=aux;
    return pos;
}

//----------------------------------------------------------------------------------------------------------------------

//Gestiona el histórico de comandos
void historic(char *args[], tHistoric *h, tList *l, ListaBloques *L, ListaProcesos *LP, Estados *estado); //es necesario declarar esta funcion antes del procesarEntrada

//----------------------------------------- FUNCIONES DE COMANDOS ------------------------------------------------------

void showenv_environ(int mode) {
    if (mode==0)
        for (int i = 0; arg3_env[i] != NULL; i++)
            printf("%p->main arg3[%d]=(%p) %s\n",(void*)&arg3_env[i],i,(void*)arg3_env[i],arg3_env[i]);
    else
        for (int i = 0; environ[i] != NULL; i++)
            printf("%p->environ[%d]=(%p) %s\n",(void*)&environ[i],i,(void*)environ[i],environ[i]);
}

void showenv_addr() {
    printf("environ:   %p (almacenado en %p)\n", (void*)environ, (void*)&environ);
    printf("main arg3: %p (almacenado en %p)\n", (void*)arg3_env, (void*)&arg3_env);
}

void proc_showenv(char *args[]) {
    if (args[0]==NULL)
        showenv_environ(0);
    else if (strcmp(args[0], "-addr")==0)
        showenv_addr();
    else if ((strcmp(args[0], "-environ"))==0)
        showenv_environ(1);
    else
        printf("Uso: showenv [-environ|-addr]\n");
}

void proc_deljobs(ListaProcesos *LP, char *args) {
    if (args == NULL) {
        ImprimirListaProcesos(LP);
        return;
    }
    if (strcmp(args,"-term")==0)
        EliminarProceso(LP,0);
    else if (strcmp(args,"-sig")==0)
        EliminarProceso(LP,1);
    else {
        printf("Error: Argumento no valido para deljobs: %s\n", args);
        return;
    }
    ImprimirListaProcesos(LP);
}

void Cmd_uid(char *args[]) {
    uid_t real_uid, eff_uid;
    struct passwd *p_real, *p_eff;

    if (args[0] == NULL || strcmp(args[0], "-get") == 0 || args[1] == NULL) {
        real_uid = getuid();
        eff_uid = geteuid();

        p_real = getpwuid(real_uid);
        p_eff = getpwuid(eff_uid);

        printf("Credencial Real: %d, (%s)\n", real_uid, (p_real ? p_real->pw_name : "???"));
        printf("Credencial Efectiva: %d, (%s)\n", eff_uid, (p_eff ? p_eff->pw_name : "???"));
    }
    else if (strcmp(args[0], "-set") == 0) {
        uid_t new_uid;
        //Si hay flag -l, el siguiente argumento es un nombre de login
        if (strcmp(args[1], "-l") == 0) {
            if (args[2] == NULL) {
                printf("Falta el login name\n");
                return;
            }
            struct passwd *p = getpwnam(args[2]);
            if (p == NULL) {
                printf("Usuario no encontrado: %s\n", args[2]);
                return;
            }
            new_uid = p->pw_uid;
        }
        //Si no hay -l, es un ID numérico
        else {
            new_uid = atoi(args[1]);
        }
        //Cambiamos la credencial
        if (setuid(new_uid) == -1) {
            perror("Fallo al cambiar la credencial");
        }
    }
}

int BuscarIndiceEnv(char **env, char *var) {
    int i;
    char pat[MAXVAR];
    // Formato VAR= para asegurar coincidencia exacta del nombre
    snprintf(pat, MAXVAR, "%s=", var);

    for (i = 0; env[i] != NULL; i++) {
        // Usamos strncmp para ver si empieza por VAR=
        if (strncmp(env[i], pat, strlen(pat)) == 0) {
            return i;
        }
    }
    return -1;
}

void Cmd_envvar (char *args[]) {
    if (args[0] == NULL) {
        printf("Uso: envvar [-show | -change] ...\n");
        return;
    }

    if (strcmp(args[0], "-show") == 0) {
        if (args[1] == NULL) {
            printf("Falta el nombre de la variable\n");
            return;
        }
        char *varName = args[1];
        int pos;

        // 1. Acceso por arg3_env
        pos = BuscarIndiceEnv(arg3_env, varName);
        if (pos != -1)
            printf("Con arg3 main:\t%s (%p) @ %p\n", arg3_env[pos], arg3_env[pos], &arg3_env[pos]);
        else
            printf("Con arg3 main:\tNo encontrada\n");

        // 2. Acceso por environ
        pos = BuscarIndiceEnv(environ, varName);
        if (pos != -1)
            printf("Con environ:\t%s (%p) @ %p\n", environ[pos], environ[pos], &environ[pos]);
        else
            printf("Con environ:\tNo encontrada\n");

        // 3. Acceso por getenv
        char *valor = getenv(varName);
        if (valor != NULL)
            printf("Con getenv:\t%s (%p)\n", valor, valor);
        else
            printf("Con getenv:\tNo encontrada\n");
    }
    else if (strcmp(args[0], "-change") == 0) {
        if (args[1] == NULL || args[2] == NULL || args[3] == NULL) {
            printf("Uso: envvar -change [-a|-e|-p] var valor\n");
            return;
        }
        char *flag = args[1];
        char *var = args[2];
        char *val = args[3];

        // Malloc: long_var + long_val + 1(=) + 1(\0)
        char *new_str = malloc(strlen(var) + strlen(val) + 2);

        if (!new_str) {
            perror("malloc"); // Aquí sí es correcto perror (error de sistema)
            return;
        }

        // CORRECCIÓN IMPORTANTE: Sin espacios ni \n
        sprintf(new_str, "%s=%s", var, val);

        if (strcmp(flag, "-a") == 0) {
            int pos = BuscarIndiceEnv(arg3_env, var);
            if (pos == -1) {
                // Usamos printf, no perror, porque es un error lógico nuestro
                printf("Error: La variable no existe en arg3\n");
                free(new_str);
            }
            else {
                arg3_env[pos] = new_str;
            }
        }
        else if (strcmp(flag, "-e") == 0) {
            int pos = BuscarIndiceEnv(environ, var);
            if (pos == -1) {
                printf("Error: La variable no existe en environ\n");
                free(new_str);
            }
            else {
                environ[pos] = new_str;
            }
        }
        else if (strcmp(flag, "-p") == 0) {
            if (putenv(new_str) != 0) { // putenv devuelve distinto de 0 en error
                perror("putenv falló");
                free(new_str);
            }
            // NOTA: Si putenv tiene éxito, NO liberamos new_str.
            // putenv se apropia del puntero.
        }
        else {
            printf("Flag desconocido: %s. Use -a, -e o -p\n", flag);
            free(new_str);
        }
    }
    else {
        printf("Opción desconocida. Use -show o -change\n");
    }
}

void Cmd_fork (char *args[], ListaProcesos *LP){
    pid_t pid;

    if ((pid=fork())==0){
        LiberarListaProcesos(LP);
        printf ("ejecutando proceso %d\n", getpid());
    }
    else if (pid!=-1)
        waitpid (pid,NULL,0);
}

//Ejecuta un programa sin crear proceso nuevo. Soporta @pri
void Cmd_exec (char *args[]) {
    int i = 0, j;
    int prio;

    if (args[0] == NULL)
        return;

    while (args[i] != NULL) {
        //Comprobar si empieza por @
        if (args[i][0] == '@') {
            //Encontrado un cambio de prioridad
            prio = atoi(args[i]+1); //Saltamos el @ para convertir el número

            //setpriority. 0 indica el proceso actual
            if (setpriority(PRIO_PROCESS, 0, prio)==-1) {
                perror("No se pudo cambiar la prioridad");
            }

            //Eliminar el argumento @pri del array para no pasarselo al programa
            for (j = i; args[j] != NULL; j++) {
                args[j] = args[j+1];
            }
            //No incrementamos 'i' porque ahora args[i] es el siguiente elemento
            continue;
        }
        i++;
    }
    //Ejecutar el programa
    //Pasamos &args[0] porque execvp espera el array empezando por el nombre del comando
    execvp(args[0], &args[0]);
    //Si llegamos aquí, execvp falló
    perror("Fallo en execvp");
    //No hacemos exit, volvemos al prompt de la shell
}

//Asigna dinámicamente un bloque de memoria usando la función estándar malloc(3)
void MallocReservar(ListaBloques *B, size_t size) {
    if (size == 0) {
        printf("No se asignan bloques de 0 bytes\n");
        return;
    }
    time_t tiempo = time(NULL);
    void *mem = malloc(size);
    if (mem == NULL) {
        perror("malloc");
        return;
    }
    insertarBloque(B, mem, size, tiempo, MALLOC_MEM, -1, NULL, -1);
    printf("Asignados %lu bytes en %p\n", size, mem);
}

//Libera un bloque de memoria previamente asignado con malloc.
void MallocLiberar(ListaBloques *B, size_t size) {
    void *mem = BuscarBloquePorTamano(*B,size);
    if (mem == NULL) {
        printf("Error: no existen bloque de tamaño %lu en la lista\n", size);
        return;
    }
    EliminarBloquePorDireccion(B,mem);
    free(mem);
}

//Implementa la interfaz de comando 'malloc'.
void proc_malloc(ListaBloques *B, char *args[]) {
    if (args[0] == NULL) // malloc
        listarBloques(*B,MALLOC_MEM);

    else if (strcmp(args[0], "-free") == 0) { //malloc -free n
        if (args[1] == NULL)
            listarBloques(*B,MALLOC_MEM);
        else
            MallocLiberar(B,atoll(args[1]));
    }
    else //malloc -n
        MallocReservar(B,atoll(args[0]));
}

//Implementa la interfaz de comando 'mmap' y sus subcomandos.
void proc_mmap(tList *L, ListaBloques *B, char *args[]) {
    if (args[0] != NULL && strcmp(args[0], "-free") == 0) { //mmap -free n
        if (args[1] == NULL)
            listarBloques(*B,MMAP_FILE);
        else
            DesmapearFichero(L,B, args[1]);
    }
    else //mmap sin argumentos o mmap fich perm
        do_Mmap(L,B,args);
}

//Implementa la interfaz de comandos de Memoria Compartida System V.
void proc_shared(ListaBloques *B, char *args[]) {
    if (args[0] == NULL) //shared
        listarBloques(*B,SHARED_MEM);
    else if (strcmp(args[0], "-free") == 0) {
        //shared -free
        if (args[1] != NULL)
            doSharedFree(B, args[1]);
        else
            listarBloques(*B,SHARED_MEM);
    }
    else if (strcmp(args[0], "-delkey") == 0) //shared -delkey
        do_SharedDelkey(&args[1]);
    else if (strcmp(args[0], "-create") == 0) //shared -create
        do_SharedCreate(B, &args[1]);
    else  //shared cl
        do_Shared(B, &args[0]);
}

//Esta función rellena la memoria. Se basa en la función LlenarMemoria que ya está definida
void Cmd_Memfill (char *args[]) {
    void *p;
    size_t cont;
    unsigned char ch;

    if (args[0] == NULL || args[1] == NULL || args[2] == NULL){
        return;
    }
    p = CadenatoPointer(args[0]);
    if (p == NULL) {
        perror("Dirección inválida");
        return;
    }
    cont = atoi(args[1]);

    if (strcmp(args[2], "\\n") == 0) ch = '\n';
    else if (strcmp(args[2], "\\t") == 0) ch = '\t';
    else if (strcmp(args[2], "\\r") == 0) ch = '\r';
    else ch = (unsigned char) args[2][0];

    LlenarMemoria(p, cont, ch);

    printf("Rellenados %zu bytes en %p con el carácter '%c' (0x%02x)\n", cont, p, ch, (unsigned int)ch);
}

//Esta función vuelca el contenido de la memoria, mostrando hex y caracteres, con manejo especial de caracteres no imprimibles.
void Cmd_Memdump (char *args[]) {
    unsigned char *p;
    size_t cont, i;
    int length = 16;

    if (args[0] == NULL || args[1] == NULL){
        return;
    }
    p = CadenatoPointer(args[0]);
    if (p == NULL) {
        perror("Dirección inváilda");
        return;
    }
    cont = atoi(args[1]);
    for (i = 0; i < cont; i++) {
        if (i % length == 0) {
            printf("%p ", p+i);
        }
        printf("%02x ", p[i]);

        if ((i+1) % length == 0 || i == cont - 1) {
            size_t j;
            size_t start = (i / length) * length;
            size_t end = i;

            // Rellenar espacios si la última línea es corta
            if (i == cont - 1 && (i + 1) % length != 0) {
                // Relleno de espacios para el formato hex
                for (j = 0; j < length - (cont % length); j++) {
                    printf("   ");
                }
            }

            printf("   ");

            // Imprimir caracteres
            for (j = start; j <= end; j++) {
                unsigned char c = p[j];

                if (c == '\n') printf("\\n"); // Newline
                else if (c == '\t') printf("\\t"); // Tabs
                else if (c == '\r') printf("\\r"); // Carriage returns
                else if (isprint(c)) printf("%c", c); // Caracteres imprimibles
                else printf(" "); // Caracteres no imprimibles (como blanks)
            }
            printf("\n");
        }
    }
}

//----------------------------------------------------------------------------------------------------------------------
// DECLARACIONES GLOBALES PARA 'mem -vars' y 'mem -funcs'
// Se utilizan en Cmd_Mem_Vars y Cmd_Mem_Funcs para demostrar la organización de la memoria
// del proceso. Sus direcciones residirán en diferentes secciones del proceso:
// - .data (Inicializadas): var_global_init_x, var_static_init_x
// - .bss (No Inicializadas): var_global_ni_x, var_static_ni_x
// - .text (Funciones): func_prog_x
//----------------------------------------------------------------------------------------------------------------------

// Variables Globales (Externas) Inicializadas (Sección .data)
int var_global_init_1 = 1;
int var_global_init_2 = 2;
int var_global_init_3 = 3;

// Variables Globales (Externas) NO Inicializadas (Sección .bss)
int var_global_ni_1;
int var_global_ni_2;
int var_global_ni_3;

// Variables Estáticas Inicializadas (Sección .data)
static int var_static_init_1 = 4;
static int var_static_init_2 = 5;
static int var_static_init_3 = 6;

// Variables Estáticas NO Inicializadas (Sección .bss)
static int var_static_ni_1;
static int var_static_ni_2;
static int var_static_ni_3;

// Funciones de Programa (Pueden ser cualquiera)
void func_prog_1() {}
void func_prog_2() {}
void func_prog_3() {}

//----------------------------------------------------------------------------------------------------------------------

//Muestra las direcciones de memoria de diferentes tipos de variables.
void Cmd_Mem_Vars(){
    // Variables Locales (Automáticas) (residen en la Pila/Stack)
    int var_local_1, var_local_2, var_local_3;
    printf("Variables locales\t%p,\t%p,\t%p\n", (void *)&var_local_1, (void *)&var_local_2, (void *)&var_local_3);
    printf("Variables globales\t%p,\t%p,\t%p\n", (void *)&var_global_init_1, (void *)&var_global_init_2, (void *)&var_global_init_3);
    printf("Var (N.I.) globales\t%p,\t%p,\t%p\n", (void *)&var_global_ni_1, (void *)&var_global_ni_2, (void *)&var_global_ni_3);
    printf("Variables estaticas\t%p,\t%p,\t%p\n", (void *)&var_static_init_1, (void *)&var_static_init_2, (void *)&var_static_init_3);
    printf("Var (N.I.) estaticas\t%p,\t%p,\t%p\n", (void *)&var_static_ni_1, (void *)&var_static_ni_2, (void *)&var_static_ni_3);
}

//Muestra las direcciones de memoria de varias funciones.
void Cmd_Mem_Funcs(){
    // Funciones del programa
    printf("Funciones programa\t%p,\t%p,\t%p\n", (void *)func_prog_1, (void *)func_prog_2, (void *)func_prog_3);
    // Funciones de librería (Ejemplos típicos)
    // El orden de las direcciones depende de la carga del sistema y la plataforma
    printf("Funciones libreria\t%p,\t%p,\t%p\n", (void *)malloc, (void *)printf, (void *)shmget);
}

//Muestra la lista completa de todos los bloques de memoria gestionados por el programa.
void Cmd_Mem_Blocks(ListaBloques L){
    // Obtener el PID actual (el proceso de la shell)
    pid_t pid = getpid();

    printf("******Lista de bloques asignados para el proceso %d\n", (int)pid);
    //Hacemos las llamadas a los tres tipos para listarlos (MALLOC_MEM (0), SHARED_MEM (1) y MMAP_FILE (2))
    listarBloques(L, 0);
    listarBloques(L, 1);
    listarBloques(L, 2);
}

//Ejecuta el comando de mapeo de memoria externa.
void Cmd_Mem_Pmap(){
    Do_pmap();
}

//Ejecuta y agrupa todos los comandos de diagnóstico de memoria.
void Cmd_Mem_All(ListaBloques L){
    // Imprimir variables
    Cmd_Mem_Vars();
    printf("=======================================================\n");
    // Imprimir funciones
    Cmd_Mem_Funcs();
    printf("=======================================================\n");
    // Imprimir bloques asignados
    Cmd_Mem_Blocks(L);
    printf("=======================================================\n");
}

//Esta función busca el bloque por la dirección addr, identifica su tipo y llama a la función de liberación del sistema correspondiente (free, shmdt, o munmap) antes de eliminar el nodo de gestión de la lista.
void Cmd_free(ListaBloques *L, char *args[]) {
    void *addr;
    BloqueMemoria *B;

    if (args[0] == NULL) {
        Cmd_Mem_Blocks(*L);
        return;
    }
    addr = CadenatoPointer(args[0]);
    if (addr == NULL) {
        perror("Dirección inválida");
        return;
    }
    if ((B = BuscarBloquePorDireccion(*L, addr))==NULL) {
        printf ("Error: No se encontró ningún bloque gestionado en la dirección %p\n", addr);
        return;
    }
    switch (B->Tipo) {
        case MALLOC_MEM:
            printf("Liberado bloque MALLOC en %p.\n", addr);
            free(addr);
            break;

        case SHARED_MEM:
            if (shmdt(addr) == -1) { // Desvincula memoria compartida [cite: 23, 37]
                perror("Error al desvincular SHM (shmdt)");
                return;
            }
            printf("Desvinculado bloque SHARED en %p (Clave: %#lx).\n", addr, (long)B->info_extra.clave);
            break;
        case MMAP_FILE:
            if (munmap(addr, B->tamano) == -1) { // Desmapea el archivo [cite: 30, 37]
                perror("Error al desmapear MMAP (munmap)");
                return;
            }
            printf("Desmapeado archivo '%s' en %p.\n", B->info_extra.mmap_info.nombre_fichero, addr);
            break;
        default:
            printf("Error: Tipo de bloque desconocido.\n");
            return;
    }
    if (EliminarBloquePorDireccion(L, addr) == 0) {
        printf ("Advertencia: Falló la eliminación del nodo de gestión para %p.\n", addr);
    }
}

//Lee el contenido de un fichero y lo almacena en una dirección de memoria.
ssize_t LeerFichero(char *f, void *p, size_t cont){
    struct stat s;
    ssize_t  n;
    int df,aux;

    if (stat (f,&s)==-1 || (df=open(f,O_RDONLY))==-1)
        return -1;
    if (cont==-1)   /* si pasamos -1 como bytes a leer lo leemos entero*/
        cont=s.st_size;
    if ((n=read(df,p,cont))==-1){
        aux=errno;
        close(df);
        errno=aux;
        return -1;
    }
    close (df);
    return n;
}

//Implementa el comando 'readfile' (lectura de fichero).
void Cmd_ReadFile(char *args[]){
    void *p;
    size_t cont=-1;  /*si no pasamos tamano se lee entero */
    ssize_t n;
    if (args[0]==NULL || args[1]==NULL){
        printf ("faltan parametros\n");
        return;
    }
    p=CadenatoPointer(args[1]);  /*convertimos de cadena a puntero*/
    if (args[2]!=NULL)
        cont=(size_t) atoll(args[2]);

    if ((n=LeerFichero(args[0],p,cont))==-1)
        perror ("Imposible leer fichero");
    else
        printf ("leidos %lld bytes de %s en %p\n",(long long) n,args[0],p);
}

//Escribe contenido de una dirección de memoria a un fichero.
ssize_t EscribirFichero(char *f, void *p, size_t cont) {
    ssize_t  n;
    int df,aux;

    if ((df = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) == -1)
        return -1;

    if (cont==-1) {  /* si pasamos -1 como bytes a leer lo leemos entero*/
        close(df);
        return 0;
    }

    if ((n=write(df,p,cont))==-1){
        aux=errno;
        close(df);
        errno=aux;
        return -1;
    }
    close (df);
    return n;
}

//Implementa el comando 'writefile' (escritura a fichero).
void Cmd_WriteFile(char *args[]) {
    void *p;
    size_t cont;  /*si no pasamos tamano se lee entero */
    ssize_t n;
    if (args[0]==NULL || args[1]==NULL){
        printf ("faltan parametros\n");
        return;
    }
    p=CadenatoPointer(args[1]);  /*convertimos de cadena a puntero*/
    if (args[2]!=NULL)
        cont=(size_t) atoll(args[2]);
    else {
        printf("Error: writefile necesita un tamaño (bytes) para saber cuánto volcar de memoria.\n");
        return;
    }

    if ((n = EscribirFichero(args[0], p, cont)) == -1)
        perror ("Imposible escribir fichero");
    else
        printf ("Escritos %lld bytes de %p en %s\n", (long long) n, p, args[0]);
}

//Implementa el comando 'read' para leer de un descriptor de fichero (df).
void Cmd_Read(char *args[]) {
    void *p;
    size_t cont;
    ssize_t n;
    int df;

    if (args[0]==NULL || args[1]==NULL || args[2]==NULL){
        printf ("faltan parametros\n");
        return;
    }
    df = atoi(args[0]);
    p=CadenatoPointer(args[1]);

    if (p==NULL) {
        perror("Error en la dirección de memoria");
        return;
    }
    cont = atoi(args[2]);

    if ((n=read(df, p, cont))==-1)
        perror("Imposible leer el descriptor");
    else
        printf ("Leídos %lld bytes de df %d en %p\n",(long long) n, df, p);
}

//Implementa el comando 'write' para escribir a un descriptor de fichero (df).
void Cmd_Write(char *args[]) {
    void *p;
    size_t cont;
    ssize_t n;
    int df;

    if (args[0]==NULL || args[1]==NULL || args[2]==NULL){
        printf ("faltan parametros\n");
        return;
    }
    df = atoi(args[0]);
    p=CadenatoPointer(args[1]);

    if (p==NULL) {
        perror("Error en la dirección de memoria");
        return;
    }
    cont = atoi(args[2]);

    if ((n=write(df, p, cont))==-1)
        perror("Imposible escribir a descriptor");
    else
        printf ("Escritos %lld bytes de %p en df %d\n",(long long) n, p, df);
}

//Función recursiva de diagnóstico.
void Recursiva(int n){
    char automatico[TAMANO];
    static char estatico[TAMANO];

    printf ("parametro:%3d(%p) array %p, arr estatico %p\n",n,&n,automatico, estatico);

    if (n>0)
        Recursiva(n-1);
}

//Implementa el comando 'recurse'.
void Cmd_Recurse(char *args[]) {
    int n;

    if (*args == NULL) {
        printf ("faltan parametros\n");
        return;
    }

    n = atoi(args[0]);

    if (n<0) {
        perror("El número debe ser positivo. \n");
    }

    printf("Iniciando recursión con n = %d... \n", n);
    Recursiva(n);
}

//imprime el directorio actual de trabajo
void getcurrentdirectory() {
    char cwd[MAX];
    //La función getcwd() se usa para obtener la ruta del directorio de trabajo actual del programa.
    //Necesita una cadena de caracteres (buffer) y su tamaño máximo para almacenar la ruta.
    //Si la operación es exitosa, devuelve un puntero al buffer con la ruta; si falla, devuelve un puntero nulo
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        printf("%s\n", cwd);
    }
    else {
        perror("getcwd error");
    }
}

//crea un fichero de nombre "nam"
void create(char *args[]) {
    int fd;

    if (args[0] == NULL) {
        getcurrentdirectory();
        return;
    }
    if (strcmp(args[0], "-f")==0) { //create -f
        if (args[1]==NULL)
            getcurrentdirectory();
        else {
            //La función open() es una llamada al sistema que se utiliza para abrir archivos y devuelve un descriptor de archivo (un entero).
            //Si tiene éxito, o -1 en caso de error.
            fd = open(args[1], O_WRONLY | O_CREAT | O_EXCL, 0644);
            if (fd == -1) {
                if (errno == EEXIST)
                    printf("Error: El archivo %s ya existe\n", args[1]);
                else
                    printf("Error al crear el archivo\n");
            }
            else {
                //La función close se utiliza para cerrar archivos.
                //La función trabaja con descriptores de archivo (números enteros) y se usa para "desasignar" ese descriptor para su reutilización.
                close(fd);
            }
        }
    }
    else { //create
        //La función mkdir() crea un nuevo directorio.
        //La función mkdir() toma como argumentos la ruta del directorio a crear y sus permisos.
        //Si la creación es exitosa, devuelve 0; si falla, devuelve -1
        if (mkdir(args[0], 0755) == -1) {
            if (errno == EEXIST)
                printf("Error: El directorio %s ya existe\n", args[0]);
            else
                printf("Error al crear el directorio\n");
        }
    }
}

//Borra ficheros y/o directorios vacíos, con nombre n1, n2...
void erase(char *args[]) {
    if (args [0] == NULL) {
        getcurrentdirectory();
        return;
    }
    for (int i=0; args[i]!=NULL; i++) {
        struct stat st;

        //1. Comprobación de error con lstat (Salida temprana / continue)
        // Si lstat falla, mostramos el error y pasamos al siguiente argumento.
        if (lstat(args[i], &st) == -1) { //lstat
            perror("ERROR");
            continue;
        }
        int result; // Variable para almacenar el resultado de la operación de borrado
        char *type_name; // Variable para almacenar el tipo de elemento (Archivo/Directorio)

        // 2. Determinación del tipo y llamada a la función de borrado
        if (S_ISDIR(st.st_mode)) {
            //Es un directorio
            result = rmdir(args[i]);
            type_name = "Directorio";
        }
        else {//es un archivo (o cualquier otra cosa que se pueda borrar con remove)
            //remove() funciona para archivos regulares, enlaces simbólicos, etc.
            result = remove(args[i]);
            type_name = "Archivo";
        }

        //3. Manejo del resultado
        if (result == -1) {
            printf("Error al eliminar %s '%s' (no vacío o error de permisos)\n", type_name, args[i]);
        }
        else {
            printf("%s removido: %s\n", type_name, args[i]);
        }
    }
}

//Funcion recursiva para borrar los ficheros que esten dentro de un directorio para dejar este vacío y poder borrarlo también
void borrardirectorio(char args[]) {
    //la variable está declarada como un struct stat y es donde se guardará la información del archivo/directorio
    //obtenida con stat(), como su tipo (fichero o carpeta), permisos y tamaño
    struct stat st;
    DIR *dir;
    struct dirent *entry;
    char fullpath[PATH_MAX];

    //Salida si falla lstat
    if (lstat(args, &st) == -1) {
        perror("ERROR");
        return;
    }

    if (S_ISREG(st.st_mode) || S_ISLNK(st.st_mode)) { //si es un fichero regular o enlace
        remove(args);
        printf("Fichero removido: %s\n", args);
        return;
    }

    if (S_ISDIR(st.st_mode)) { //si es un directorio entrar en el directorio y borrar los archivos
        dir = opendir(args);
        if (!dir) {
            perror("Error al abrir directorio");
            return; //si falla opendir
        }
        while ((entry = readdir(dir)) != NULL) {
            //ignorar directorios especiales
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            //construir la ruta completa y llamada recursiva
            snprintf(fullpath, sizeof(fullpath), "%s/%s", args, entry->d_name);
            borrardirectorio(fullpath);
        }
        closedir(dir);
        if (rmdir(args) == -1) {
            perror("Error al eliminar el directorio"); //no vacío o no se puede borrar
        }
        else {
            printf("Directorio removido: %s\n", args);
        }
    }
}

//Borra ficheros y/o directorios no vacíos (recursivamente), con nombre n1, n2...
void delrec(char *args[]) {
    if (*args == NULL) {
        getcurrentdirectory();
    }
    else {
        for (int i=0; args[i]!=NULL; i++) {
            borrardirectorio(args[i]);
        }
    }
}

//posiciona el offset de un fichero abierto
void cmd_lseek(char *args[]) {
    if (args[0] == NULL || args[1] == NULL || args[2] == NULL) {
        printf("Uso: lseek [df] [off] [ref] \n");
    }
    else {
        int df = atoi(args[0]);
        off_t off = atoi(args[1]);
        int reference = 0;

        if (strcmp(args[2], "SEEK_SET") == 0) {
            reference = SEEK_SET;
        }
        else if (strcmp(args[2], "SEEK_CUR") == 0) {
            reference = SEEK_CUR;
        }
        else if (strcmp(args[2], "SEEK_END") == 0) {
            reference = SEEK_END;
        }
        else {
            printf("Referencia no válida\n");
        }
        //La función lseek es una llamada al sistema que permite cambiar la posición del puntero de lectura/escritura de un descriptor de archivo abierto.
        //Se utiliza para el acceso aleatorio a archivos, moviendo el puntero a una posición específica para leer o escribir datos en cualquier parte de un archivo.
        off_t pos = lseek(df, off, reference); //si la referencia no es válida, siempre será 0 - error
        if (pos == -1) {
            perror("Error en lseek");
        }
        else {
            printf("Nueva posición: %ld\n", pos);
        }
    }
}

//escribe el string "str" en el fichero abierto con descriptor "df"
void cmd_writestr(char *args[]) {
    if (args[0] == NULL || args[1] == NULL) {
        printf("Uso: writestr [df] [str]\n");
    }
    else {
        int df = atoi(args[0]);
        size_t total_len = 0;
        int i = 1;
        // Primero, calculamos la longitud total de todos los argumentos de texto,
        // incluyendo los espacios que necesitamos añadir entre ellos.
        while (args[i] != NULL) {
            // Añadir la longitud de la palabra
            total_len += strlen(args[i]);
            // Añadir el espacio que va DESPUÉS de la palabra (excepto el último)
            if (args[i+1] != NULL) {
                total_len += 1; // Un espacio
            }
            i++;
        }
        // Añadir 1 para el carácter nulo de terminación ('\0')
        total_len += 1;
        // Asignar memoria para la cadena completa
        char *full_str = malloc(total_len);
        if (full_str == NULL) {
            perror("Error al asignar memoria");
            return;
        }
        // Asegurar que la cadena comienza vacía
        full_str[0] = '\0';
        // 3. Concatenar todos los argumentos en una sola cadena
        i = 1;
        while (args[i] != NULL) {
            // Concatenar la palabra actual
            strcat(full_str, args[i]);

            // Si no es la última palabra, añadir un espacio
            if (args[i+1] != NULL) {
                strcat(full_str, " ");
            }
            i++;
        }
        // 4. Escribir la cadena completa
        // La longitud a escribir es la longitud de la cadena concatenada, sin incluir el '\0'
        ssize_t size = write(df, full_str, strlen(full_str));
        if (size == -1) {
            perror("Error en write");
        }
        else {
            printf("Escritos %zd bytes (cadena: '%s').\n", size, full_str);
        }
        // 5. Liberar la memoria
        free(full_str);
    }
}

//Muestra la información detallada de un fichero o enlace.
void listar_fich(char *fich, struct dirent *entrada, bool length, bool link, bool hidden) {
    struct stat info;
    char lastmod_time[32];
    struct tm *t;
    ssize_t longitud;
    char linktarget[PATH_MAX];

    if (lstat(fich, &info) == -1) {
        perror(fich);
        return;
    }
    if (entrada == NULL) { //diferenciamos llamadas de dir a llamadas de dir -d
        if ((strcmp(fich, ".") != 0) && (strcmp(fich, "..") != 0)) //Para poder listar el directorio actual y el directorio padre
            if (fich[0] == '.' && hidden == false)
                return;
    }
    else {
        if ((strcmp(entrada->d_name, ".") != 0) && (strcmp(entrada->d_name, "..") != 0)) //Para poder listar el directorio actual y el directorio padre
            if (entrada->d_name[0] == '.' && hidden == false)
                return;
    }
    if (!length) //short
        printf("%10ld  %s", info.st_size, entrada == NULL ? fich : entrada -> d_name);
    else { //long
        t = localtime(&info.st_mtime);
        strftime(lastmod_time, sizeof(lastmod_time), "%Y/%m/%d-%H:%M", t);
        printf("%s  %lu  (%lu)  %s  %s  %s  %10ld  %s", lastmod_time, info.st_nlink, info.st_ino, getpwuid(info.st_uid) -> pw_name, getgrgid(info.st_gid) -> gr_name,
                                                            ConvierteModo2(info.st_mode), info.st_size, entrada == NULL ? fich : entrada -> d_name);
    }
    if (S_ISLNK(info.st_mode) && link) {
        /*readlink lee el destino del enlace simbólico y lo guarda en linktarget,
        además devuelve la longitud del línk simbólico (-1 si ocurre un error)*/
        longitud = readlink(fich, linktarget, sizeof(linktarget)-1);
        if (longitud != -1) {
            /*Ponemos sizeof(linktarget)-1 para dejar espacio para '\0' porque
             por defecto readlink no lo pone (not null terminated)*/
            linktarget[longitud] = '\0';
            printf("  -> %s", linktarget);
        }
        else {
            perror("Error leyendo el link simbolico");
        }
    }
    printf("\n");
}

//Esta función lista todas las entradas de un directorio
void listar_subdir(DIR *dirp, Estados *estado, char *padre) {
    struct dirent *entrada;
    char path[PATH_MAX];
    printf("************%s\n", padre);
    /*Read dir nos va devolviendo un puntero a cada entrada dentro del directorio y una vez
      lo recorre entero nos devuelve NULL*/
    while ((entrada = readdir(dirp)) != NULL) {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0)
            continue;
        if (entrada -> d_name[0] == '.' && estado -> hidden == false)
            continue;
        /*construímos el path completo de la entrada que queremos listar, ya que la necesitamos para
         pasarsela como argumento a lstat*/
        snprintf(path, sizeof(path), "%s/%s", padre, entrada->d_name);
        listar_fich(path, entrada, estado -> length, estado -> linked, estado -> hidden);
    }
}

//Comprueba si una ruta dada corresponde a un directorio.
bool EsDirectorio(char *d) {
    struct stat info;
    if (lstat(d, &info) == -1)
        return false;
    return S_ISDIR(info.st_mode);
}

//Controla el listado de un directorio, incluyendo la navegación recursiva.
void listar_dir(char *dir, Estados *estado) {
    DIR *dirp;
    struct dirent *entrada;
    char path[PATH_MAX];

    if ((dirp = opendir(dir)) == NULL){
        perror(dir);
        return;
    }
    /*Si tenemos reca o norec empezamos listando las entradas del directorio que
    se pasa como argumento a la función listar_dir*/
    if (estado -> recursive == 1 || estado -> recursive == 0) {
        listar_subdir(dirp, estado, dir);
        if (estado -> recursive == 0){
            closedir(dirp);
            return; //Si tenemos norec ya hemos terminado, no necesitamos entrar en los subdirectorios
        }
        rewinddir(dirp); //Devolvemos el puntero a la primera entrada del directorio para volver a listar
    }
    /*Si estamos con reca o recb debemos listar los contenidos de todos los subdirectorios de dir*/
    while ((entrada = readdir(dirp)) != NULL) {
        if (strcmp(entrada -> d_name, ".") == 0 || strcmp(entrada -> d_name, "..") == 0)
            continue;
        if (entrada -> d_name[0] == '.' && estado -> hidden == false)
            continue;
        snprintf(path, sizeof(path), "%s/%s", dir, entrada -> d_name);
        if (EsDirectorio(path))
            listar_dir(path, estado);
    }
    rewinddir(dirp);
    /*Si tenemos recb el contenido del directorio que se pasa como argumento a dir -d al final*/
    if (estado -> recursive == 2) {
        listar_subdir(dirp, estado, dir);
    }
    closedir(dirp);
}

//procesamos los argumentos que se le pasan a la función dir
void proc_dir(char *args[], Estados *estado) {
    int i = 0, dir = 0;
    if (args[0] == NULL) //dir sin argumetos
        return;
    if (strcmp(args[0], "-d") == 0)
        i = dir = 1;
    for (; args[i] != NULL; i++) {
        if (dir == 1 && EsDirectorio(args[i])) {
            listar_dir(args[i], estado);
        }
        else
            listar_fich(args[i], NULL, estado->length, estado->linked, estado->hidden);
    }
}

//muestra el estado actual de los parámetros de directorio
void getdirparams(Estados *estado) {
    if (estado->length) {
        printf("Formato: long\n");
    }
    else {
        printf("Formato: short\n");
    }
    if (estado->linked) {
        printf("Links: link\n");
    }
    else {
        printf("Links: nolink\n");
    }
    if (estado->hidden) {
        printf("Hidden: hid\n");
    }
    else {
        printf("Hidden: nohid\n");
    }
    if (estado->recursive == 0) {
        printf("Recursive: norec\n");
    }
    else if (estado->recursive == 1) {
        printf("Recursión: reca\n");
    }
    else if (estado->recursive == 2) {
        printf("Recursión: recb\n");
    }
}

//configura parámetros de directorio según argumento recibido
void setdirparams(char *args[], Estados *estado) {
    if (*args == NULL) {
        getdirparams(estado);
        return;
    }
    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "long")==0) {
            estado->length = true;
        }
        else if (strcmp(args[i], "short")==0) {
            estado->length = false;
        }
        else if (strcmp(args[i], "link")==0) {
            estado->linked = true;
        }
        else if (strcmp(args[i], "nolink")==0) {
            estado->linked = false;
        }
        else if (strcmp(args[i], "norec")==0) {
            estado->recursive = 0;
        }
        else if (strcmp(args[i], "reca")==0) {
            estado->recursive = 1;
        }
        else if (strcmp(args[i], "recb")==0) {
            estado->recursive = 2;
        }
        else if (strcmp(args[i], "hid")==0) {
            estado->hidden = true;
        }
        else if (strcmp(args[i], "nohid")==0) {
            estado->hidden = false;
        }
    }
}

//Muestra información de los autores del programa
void authors(char * args[]) {
    if (*args == NULL) {
        printf(" Nombre: Hugo Fernández Hernández | Login: hugo.fernandez.hernandez@udc.es\n");
        printf(" Nombre: Víctor Devesa Fernández | Login: v.devesa@udc.es\n");
    }
    else if (strcmp(*args, "-l") == 0) {
        printf(" hugo.fernandez.hernandez@udc.es\n v.devesa@udc.es\n");
    }
    else if (strcmp(*args, "-n") == 0) {
        printf(" Hugo Fernández Hernández\n Víctor Devesa Fernández\n");
    }
    else {
        printf("Argumento no reconocido: %s\n", *args);
    }
}

//Imprime el PID del proceso actual o el del padre
void pid(char *args[]) {
    if (*args == NULL) {
        pid_t pid = getpid(); //obtiene el PID del proceso actual
        printf("PID del proceso actual: %d\n", pid);
    }
    else if (strcmp(*args, "-p") == 0) {
        pid_t parent_pid = getppid(); //obtiene el PID del padre
        printf("PID del proceso padre: %d\n", parent_pid);
    }
    else {
        printf("argumento no valido");
    }
}

//Cambia el directorio de trabajo actual
void changedir(char *args[]) {
    char buff[MAX];
    if (args[0]==NULL)
        printf("%s\n",getcwd(buff,MAXARGS));
    else{
        //La función chdir() se usa para cambiar el directorio de trabajo actual de un proceso a uno especificado por una ruta de directorio.
        //Devuelve 0 si tiene éxito o -1 si falla,
        if (chdir(args[0])==-1)
            perror ("Imposible cambiar de directorio");
    }
}

//Muestra fecha y hora actual o solo una de las dos
void date(char * args[]){
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char buffer[100];
    if (args[0] == NULL) {
        strftime(buffer, sizeof(buffer), "%d/%m/%Y %H:%M:%S", tm);
        printf("Fecha y hora: %s\n", buffer);
    }
    else if (strcmp(args[0], "-t") == 0) {
        strftime(buffer, sizeof(buffer), "%H:%M:%S", tm);
        printf("Hora: %s\n", buffer);
    }
    else if (strcmp(args[0], "-d") == 0) {
        strftime(buffer, sizeof(buffer), "%d/%m/%Y", tm);
        printf("Fecha: %s\n", buffer);
    }
    else {
        printf("argumento no válido\n");
    }
}

//Muestra la hora actual
void hour() {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char buffer[100];
    strftime(buffer, sizeof(buffer), "%H:%M:%S", tm);
    printf("Hora: %s\n", buffer);
}

//Muestra la información del sistema
void infosys() {
    //La struct utsname es una estructura definida en el archivo de cabecera <sys/utsname.h> que se utiliza para almacenar información del sistema operativo.
    struct utsname uts;

    //La función uname() usa la estructura utsname para recopilar y devolver los datos del SO.
    if (uname(&uts) == -1) {
        perror("Error al llamar a uname");
    }
    printf("Nombre del sistema: %s\n", uts.sysname);
    printf("Nombre del host: %s\n", uts.nodename);
    printf("Release del kernel: %s\n", uts.release);
    printf("Versión del kernel: %s\n", uts.version);
    printf("Máquina (arquitectura): %s\n", uts.machine);
}

//Muestra ayuda sobre todos los comandos disponibles
void help(char *args[]) {
    printf(
        "\n==================== COMANDOS DISPONIBLES ====================\n"
        "Usa 'help <comando>' para ver el detalle de cada uno.\n\n"

        "[GENERAL Y SISTEMA]\n"
        "  authors [-l|-n]              getpid [-p]           infosys\n"
        "  date [-d|-t]                 hour                  help [cmd]\n"
        "  historic [N|-N|-count|-clear]\n"
        "  exit | quit | bye\n\n"

        "[ARCHIVOS Y DIRECTORIOS]\n"
        "  chdir [dir]                  getcwd                create [-f] [nam]\n"
        "  dir [-d] [n1 n2 ...]         erase [n1 n2 ...]     delrec [n1 n2 ...]\n"
        "  getdirparams\n"
        "  setdirparams [long|short] [link|nolink] [hid|nohid] [reca|recb|norec]\n\n"

        "[DESCRIPTORES DE ARCHIVO]\n"
        "  open [file] [mode]           close [df]            dup [df]\n"
        "  listopen                     lseek [df] [off] [ref]\n"
        "  writestr [df] [str]\n\n"

        "[MEMORIA]\n"
        "  malloc [-free] [n]           free [addr]           recurse [n]\n"
        "  mmap [fich perm | -free fich]\n"
        "  shared [-create cl n | cl | -free cl | -delkey cl]\n"
        "  mem [-funcs|-vars|-blocks|-all|-pmap]\n"
        "  memfill [addr] [cont] [ch]   memdump [addr] [cont]\n"
        "  readfile [file] [addr] [cont]  writefile [file] [addr] [cont]\n"
        "  read [df] [addr] [cont]        write [df] [addr] [cont]\n\n"

        "[PROCESOS Y ENTORNO]\n"
        "  uid [-get | -set [-l] id]    showenv [-environ|-addr]\n"
        "  envvar [-show v | -change [-a|-e|-p] v val]\n"
        "  fork                         exec [progspec]\n"
        "  jobs                         deljobs [-term|-sig]\n"
        "==============================================================\n\n"
    );
}

//Muestra ayuda sobre el comand pedido
void helpcommands(char * args[]) {
    printf("HELP\n");
    if (strcmp(*args, "authors") == 0) {
        printf("authors: prints the names and logins of the program authors\n"
            "\tauthors -l: prints only the logins\n"
            "\tauthors -n: prints only the names\n");
    }
    else if (strcmp(*args, "getpid") == 0) {
        printf("getpid: prints the process id\n"
               "\tgetpid -p: prints the process id of the shell's parent process\n");
    }
    else if (strcmp(*args, "chdir") == 0) {
        printf("chdir [dir]: Changes the current working directory of the shell to dir. When invoked without arguments it prints the current working directory\n");
    }
    else if (strcmp(*args, "getcwd") == 0) {
        printf("getcwd: Prints the current working directory of the shell's current directory\n");
    }
    else if (strcmp(*args, "date") == 0) {
        printf("date: prints the current date in format DD/MM/YYYY and the current time in the format hh:mm:ss\n"
            "\tdate -d: prints the current date in the format DD/MM/YYYY\n"
            "\tdate -t: prints the current time in the formart hh:mm:ss\n");
    }
    else if (strcmp(*args, "hour") == 0) {
        printf("hour: prints the current time in the formart hh:mm:ss\n");
    }
    else if (strcmp(*args, "historic") == 0) {
        printf("historic: prints all the comands that have been input with theirorder number\n"
               "\thistoric N: repeats command number N\n"
               "\thistoric -N: prints only the last N commands\n"
               "\thistoric -count: prints the number of commands in the historic list\n"
               "\thistoric -clear: clear the list of commands\n");
    }
    else if (strcmp(*args, "open") == 0) {
        printf("open: opens a file and adds it and eliminates the item from the list\n");
    }
    else if (strcmp(*args, "close") == 0) {
        printf("close: closes the file\n");
    }
    else if (strcmp(*args, "dup") == 0) {
        printf("dup: duplicates the file descriptor\n");
    }
    else if (strcmp(*args, "listopen") == 0) {
        printf("listopen: lists the shell open files\n");
    }
    else if (strcmp(*args, "infosys") == 0) {
        printf("infosys: prints information on the machine running the shell\n");
    }
    else if (strcmp(*args, "create") == 0) {
        if (args[1] == NULL) {
            printf("create: Creates a new file\n");
        }
        else if (strcmp(args[1], "-f") == 0) {
            printf("create: Creates a new file with the given name\n");
        }
    }
    else if (strcmp(*args, "setdirparams") == 0) {
        printf("setdirparams:\n"
            "\tlong|short: stablishes parameters for listing with dir: long or short format\n"
            "\tlink|nolink: stablishes parameters for listing with dir: list (or not) symbolic link destination\n"
            "\thid|nohid: stablishes parameters for listing with dir: list or omit hidden files\n"
            "\treca|recb|norec: stablishes parameters for listing with dir: recurse directories (after), recurse directories (before) o do not recurse\n");
    }
    else if (strcmp(*args, "getdirparams") == 0) {
        printf("getdirparams: shows de value of the parameters for listing with dir\n");
    }
    else if (strcmp(*args, "dir") == 0) {
        printf("dir [n1,n2,n3...]: shows information for files/dirs n1, n2, n3...\n");
    }
    else if (strcmp(*args, "dir -d") == 0) {
        printf("dir -d: the same as dir, but in the case en of the names n1, n2 ...is a directory, ITS CONTENTS are listed. B\n");
    }
    else if (strcmp(*args, "erase") == 0) {
        printf("erase [n1,n2,n3...]: deletes files and/or empty directories, named n1, n2...\n");
    }
    else if (strcmp(*args, "delrec") == 0) {
        printf("delrec [n1,n2,n3...]: deletes files and/or non empty directories (recursively) named n1, n2...\n");
    }
    else if (strcmp(*args, "lseek") == 0) {
        printf("lseek [df, off, ref]: positions the offset in an open file\n");
    }
    else if (strcmp(*args, "writestr") == 0) {
        printf("writestr [df, str]: Write the string str in the open file with descriptor df\n");
    }
    else if (strcmp(*args, "malloc") == 0) {
        if (args[1] == NULL) {
            printf("malloc: Lists the blocks allocated with the malloc command\n");
        }
        else if (strcmp(args[1], "-free") == 0) {
            printf("malloc -free [n]: Deallocates a block of malloc memory of size n (provided it has been previously allocated with allocate). Updates the list of memory blocks. If there is more than one block of size n allocated, deallocates ONE of them\n");
        }
        else{
            printf("malloc [n]: Allocates a block of malloc memory of size n bytes. Updates the list ofmemory blocks\n");
        }
    }
    else if (strcmp(*args, "mmap") == 0) {
        if (args[1] == NULL) {
            printf("mmap: Lists the blocks allocated with the mmap command\n");
        }
        else if (strcmp(args[1], "-free") == 0) {
            printf("mmap -free [fich]: Unmaps file fich from memory (provided it has been previously mapped).Updates the list of memory blocks. If fich has been mapped several times, it unmaps ONE of them\n");
        }
        else{
            printf("mmap [fich, perm]: Maps the file fich to memory with permissions perm. (perm is in the format rwx, ---). Updates the list of memory blocks\n");
        }
    }
    else if (strcmp(*args, "shared") == 0) {
        if (args[1] == NULL) {
            printf("shared: Lists the blocks allocated with the shared command\n");
        }
        else if (strcmp(args[1], "-free") == 0) {
            printf("shared -free [cl]: Detaches a block of shared memory of key cl (provided it has been previously allocated). Updates the list of memory blocks\n");
        }
        else if (strcmp(args[1], "-create") == 0) {
            printf("shared: -create [cl, n]: Creates a block of shared memory with key cl and size n and attaches it to the process address space.Updates the list of memory blocks\n");
        }
        else if (strcmp(args[1], "delkey") == 0) {
            printf("shared -delkey [cl]: Removes de memory block of key cl from the system. IT DOES NOT DETACH THE SHARED MEMORY WITH THAT KEY SHOULD IT BE ATTACHED\n");
        }
        else{
            printf("shared [cl]: Attaches a block of shared memory with key cl to the process address space (the block must be already created but not necessarily attached to the process space). Updates the list of memory blocks\n");
        }
    }
    else if (strcmp(*args, "free")==0) {
        printf("free [addr]: Deallocates the block with address addr. (if it is a malloc block, it frees it; if it is a shared memory block, it detaches it….). Updates the list of memory blocks\n");
    }
    else if (strcmp(*args, "memfill")==0) {
        printf("memfill [addr, cont, ch]: Fills the memory with character ch, starting at address addr, for cont bytes\n");
    }
    else if (strcmp(*args, "memdump")==0) {
        printf("memdump [addr, cont]: Dumps the contents of cont bytes of memory at address addr to the screen. Dumps hex codes, and for printable characters the associated character.\n"
        "Newline, tabs, carriage returns, should be printed as in C:/n, /t and /r. Non printable characters should be printed as blanks (to maintain correspondence with hex codes)\n");
    }
    else if (strcmp(*args, "mem")==0) {
        if (args[1]==NULL) {
            return;
        }
        if (strcmp(args[1], "-funcs") == 0) {
            printf("mem -funcs: Prints the addresses of 3 program functions and 3 library functions\n");
        }
        else if (strcmp(args[1], "-vars") == 0) {
            printf("mem -vars: Prints the addresses of 3 external, 3 external initialized, 3 static, 3 static initialized and 3 automatic variables\n");
        }
        else if (strcmp(args[1], "-blocks") == 0) {
            printf("mem -blocks: Prints the list of allocated blocks (with malloc, shared and pmap)\n");
        }
        else if (strcmp(args[1], "-all") == 0) {
            printf("mem -all: Prints all of the above (-funcs, -vars and -blocks)\n");
        }
        else if (strcmp(args[1], "-pmap") == 0) {
            printf("mem -pmap: Shows the output of the command pmap for the shell process (vmmap en macos)\n");
        }
    }
    else if (strcmp(*args, "readfile") == 0) {
        printf("readfile [file, addr, cont]: Reads cont bytes of a file into memory address addr\n");
    }
    else if (strcmp(*args, "writefile") == 0) {
        printf("writefile [file, addr, cont]: Writes to a file cont bytes starting at memory address addr\n");
    }
    else if (strcmp(*args, "read") == 0) {
        printf("read [df, addr, cont]: The same as readfile but we use a (already opened) file descriptor\n");
    }
    else if (strcmp(*args, "write") == 0) {
        printf("write [df, addr, cont]: The same as writefile but we use a (already opened) file descriptor\n");
    }
    else if (strcmp(*args, "recurse") == 0) {
        printf("recurse [n]: Executes the recursive function n times. This funcion has an automatic array of size 1024, a static array of size 1024 and prints the addresses of both arrays and its parameter (as well as the number of recursion) before calling itself\n");
    }
    else if (strcmp(*args, "uid")==0) {
        if (args[1]==NULL) {
            return;
        }
        if (strcmp(args[1], "-get") == 0) {
            printf("uid -get: Views the process's credentials (real and efective)\n");
        }
        else if (strcmp(args[1], "-set") == 0) {
            printf("uid -set [-l] id: Set the process efective credential (-l for login). id is the uid or the loginname if -l is specified\n");
        }
    }
    else if (strcmp(*args, "envvar")==0) {
        if (args[1]==NULL) {
            return;
        }
        if (strcmp(args[1], "-show") == 0) {
            printf("envvar -show v1: Shows the value and address of environment variable v1. The variable should be accessed by three three differentways: by main() third argument, by environ and by using library function getenv\n");
        }
        else if (strcmp(args[1], "-change") == 0) {
            printf("envvar -change [-a|-e|-p] v val: Changes the value of an environment variable.\n"
                   "\t-a: access is through main's third arg\n"
                   "\t-e: access is through environ\n"
                   "\t-p: putenv is used. Note that if the variable does not exist, putenv will atomatically create a new variable.\n");
        }
    }
    else if (strcmp(*args, "showenv")==0) {
        printf("showenv: Shows the process environment accesing through main's third arg\n");
        if (args[1]==NULL) {
            return;
        }
        if (strcmp(args[1], "-environ") == 0) {
            printf("\tshowenv -environ: accesses through external var char **environ\n");
        }
        else if (strcmp(args[1], "-addr") == 0) {
            printf("\tshowenv -addr: shows the value (as pointer) of environ and mains third arg, as well as the addresses where they are stored\n");
        }
    }
    else if (strcmp(*args, "fork") == 0) {
        printf("fork: The shell does the fork system call and waits for its child to end\n");
    }
    else if (strcmp(*args, "exec") == 0) {
        printf("exec [progspec]: executes, without creating a new process, the program described by progspec.\n");
    }
    else if (strcmp(*args, "jobs") == 0) {
        printf("jobs :Lists background processes\n");
    }
    else if (strcmp(*args, "deljobs") == 0) {
        printf("deljobs: deletes background processes fron the list\n");
        if (args[1]==NULL) {
            return;
        }
        if (strcmp(args[1], "-term") == 0) {
            printf("deljobs -term: deletes those who terminated normally\n");
        }
        else if (strcmp(args[1], "-sig") == 0) {
            printf("deljobs -sig: deletes those who terminated by a signal\n");
        }
    }
    else if (strcmp(*args, "exit") == 0) {
        printf("exit: ends the shell\n");
    }
    else if (strcmp(*args, "quit") == 0) {
        printf("quit: ends the shell\n");
    }
    else if (strcmp(*args, "bye") == 0) {
        printf("bye: ends the shell\n");
    }
    else {
        printf("unknown command\n");
    }
}

//Abre un fichero con los modos indicados y lo añade a la lista de ficheros abiertos
void Cmd_open (tList *l, char * tr[]) {
    int i,descriptor, mode=0;

    if (tr[0]==NULL) { //no hay parametro
        ListarFicherosAbiertos(*l);
        return;
    }
    for (i=1; tr[i]!=NULL; i++)
        if (!strcmp(tr[i],"cr")) mode|=O_CREAT;
        else if (!strcmp(tr[i],"ex")) mode|=O_EXCL;
        else if (!strcmp(tr[i],"ro")) mode|=O_RDONLY;
        else if (!strcmp(tr[i],"wo")) mode|=O_WRONLY;
        else if (!strcmp(tr[i],"rw")) mode|=O_RDWR;
        else if (!strcmp(tr[i],"ap")) mode|=O_APPEND;
        else if (!strcmp(tr[i],"tr")) mode|=O_TRUNC;
        else break;
    //La función open() es una llamada al sistema que se utiliza para abrir archivos y devuelve un descriptor de archivo (un entero).
    //Si tiene éxito, o -1 en caso de error.
    if ((descriptor=open(tr[0],mode,0777))==-1)
        perror ("Imposible abrir fichero");
    else{
        if (AnadirAFicherosAbiertos (l, descriptor, tr[0], mode))
            printf ("Anadida entrada a la tabla ficheros abiertos\n");
        else {
            perror ("Imposible abrir fichero");
        }
    }
}

//Cierra un descriptor de fichero
void Cmd_close(tList *l, char *tr[]){
    int descriptor;
    if (tr[0]==NULL || (descriptor=atoi(tr[0]))<0) { //no hay parametro o el descriptor es menor que 0
        ListarFicherosAbiertos(*l);
        return;
    }
    //La función close se utiliza para cerrar archivos.
    //La función trabaja con descriptores de archivo (números enteros) y se usa para "desasignar" ese descriptor para su reutilización.
    if (close(descriptor)==-1)
        perror("Imposible cerrar descriptor");
    else
        EliminarDeFicherosAbiertos(l, descriptor);
}

//Duplica un descriptor de fichero ya abierto, lo añade a la lista y lo muestra
void Cmd_dup (tList *l, char * tr[]) {
    int descriptor, duplicado = 0;
    char aux[MAXNAME];
    char * p;

    if (tr[0]==NULL || (descriptor=atoi(tr[0]))<0) { //no hay parametro o el descriptor es menor qu
        ListarFicherosAbiertos(*l);
        return;
    }
    p = NombreFicheroDescriptor(*l, descriptor);
    if (p == NULL) {
        printf("Error: Descriptor %d not found in the list\n", descriptor);
        return;
    }
    if ((duplicado = dup(descriptor)) == -1) {
        perror("Imposible duplicar descriptor");
    } else {
        sprintf(aux,"dup %d (%s)", descriptor, p);
        //Pass the address of the list to the add function
        if (AnadirAFicherosAbiertos(l, duplicado, aux, fcntl(duplicado, F_GETFL)))
            printf("Se ha duplicado el descriptor %d a %d\n", descriptor, duplicado);
        else {
            perror("Imposible duplicar descriptor");
        }
    }
}

//----------------------------------------------------------------------------------------------------------------------

// Ejecuta un programa externo. Soporta ejecución en segundo plano con '&'
// Hemos añadido los parámetros 'cadena' (para guardar el nombre) y 'LP' (la lista)

void setPrioridad(char *args[]) {
    int prioridad;

    for (int i = 0; args[i] != NULL; i++) {
        if (args[i][0] == '@') {
            prioridad = atoi(args[i]+1);
            if (setpriority(PRIO_PROCESS, 0, prioridad) == -1)
                perror("Imposible cambiar la prioridad");
            args[i] = NULL;
            return;
        }
    }
}

bool segundoPlano(char *args[]) {
    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i],"&") == 0) {
            args[i] = NULL;
            return true;
        }
    }
    return false;
}

void Cmd_EjecutarExterno(char *args[], char *comando, ListaProcesos *LP) {
    pid_t pid;
    bool background = segundoPlano(args);

    if (args[0] == NULL) {
        printf("No ejecutado: comando no permitido\n");
        return;
    }

    //Crear un proceso hijo
    pid = fork();

    if (pid == -1) {
        // Error al intentar crear el proceso
        perror("Error en fork");
    }
    else if (pid == 0) {
        // --- CÓDIGO DEL HIJO ---
        setPrioridad(args);
        execvp(args[0], args);

        // Si llegamos aquí, execvp falló
        perror("Error al ejecutar comando");
        exit(EXIT_FAILURE); // Matamos al hijo
    }
    else {
        // --- CÓDIGO DEL PADRE ---
        if (background) {
            printf("Proceso %d ejecutándose en segundo plano\n", pid);
            //Insertamos en la lista de procesos
            InsertarProceso(LP, pid, comando);
        }
        else {
            // Esperamos a que el hijo termine antes de volver a mostrar el prompt "#"
            waitpid(pid, NULL, 0);
        }
    }
}

// Procesa una línea de entrada de usuario. Devuelve true si se pide salir (quit/exit/bye) para terminar el proceso o false en el resto de casos.
bool procesarEntrada(Estados *estado, tHistoric *h, tList *l, ListaBloques *L, ListaProcesos *LP, char * cadena){
    char *args[MAXARGS];
    char *comando = strdup(cadena); //copia del comando original para pasarlo a la lista historica de comandos
    int nargs = TrocearCadena(cadena, args);
    if (nargs == 0) { //no hay comando
        free(comando);
        return false;
    }
    else {
        AnadirComando(comando, h); //Lo añadimos al historico ahora que hemos comprobado que no es un salto de linea
        if (strcmp(args[0], "open") == 0)
            Cmd_open(l, &args[1]);
        else if (strcmp(args[0], "close") == 0)
            Cmd_close(l, &args[1]);
        else if (strcmp(args[0], "dup") == 0)
            Cmd_dup(l, &args[1]);
        else if (strcmp(args[0], "listopen") == 0)
            ListarFicherosAbiertos(*l);
        else if (strcmp(args[0], "authors") == 0)
            authors(&args[1]);
        else if (strcmp(args[0], "getpid") == 0)
            pid(&args[1]);
        else if (strcmp(args[0], "date") == 0)
            date(&args[1]);
        else if (strcmp(args[0], "hour") == 0)
            hour();
        else if (strcmp(args[0], "chdir") == 0)
            changedir(&args[1]);
        else if (strcmp(args[0], "getcwd") == 0)
            getcurrentdirectory();
        else if (strcmp(args[0], "infosys") == 0)
            infosys();
        else if (strcmp(args[0], "help") == 0) {
            if (args[1]==NULL)
                help(&args[1]);
            else
                helpcommands(&args[1]);
        }
        else if (strcmp(args[0], "historic") == 0)
            historic(&args[1], h, l, L, LP, estado);
        else if (strcmp(args[0], "setdirparams") == 0)
            setdirparams(&args[1], estado);
        else if (strcmp(args[0], "getdirparams") == 0)
            getdirparams(estado);
        else if (strcmp(args[0], "erase")==0)
            erase(&args[1]);
        else if (strcmp(args[0], "delrec") == 0)
            delrec(&args[1]);
        else if (strcmp(args[0], "create") == 0)
            create(&args[1]);
        else if (strcmp(args[0], "lseek") == 0)
            cmd_lseek(&args[1]);
        else if (strcmp(args[0], "writestr") == 0)
            cmd_writestr(&args[1]);
        else if (strcmp(args[0], "dir") == 0)
            proc_dir(&args[1], estado);
        else if (strcmp(args[0], "free") == 0) {
            Cmd_free(L, &args[1]);
        }
        else if (strcmp(args[0], "memfill") == 0) {
            Cmd_Memfill(&args[1]);
        }
        else if (strcmp(args[0], "memdump") == 0) {
            Cmd_Memdump(&args[1]);
        }
        else if (strcmp(args[0], "mem") == 0) {
            if (args[1]==NULL || strcmp(args[1], "-all") == 0)
                Cmd_Mem_All(*L);
            else if (strcmp(args[1], "-blocks") == 0)
                Cmd_Mem_Blocks(*L);
            else if (strcmp(args[1], "-funcs") == 0)
                Cmd_Mem_Funcs();
            else if (strcmp(args[1], "-vars") == 0)
                Cmd_Mem_Vars();
            else if (strcmp(args[1], "-pmap") == 0)
                Cmd_Mem_Pmap();
            else
                printf("Comando no reconocido: %s\n", args[1]);
        }
        else if (strcmp(args[0], "malloc") == 0)
            proc_malloc(L,&args[1]);
        else if (strcmp(args[0], "mmap") == 0)
            proc_mmap(l,L,&args[1]);
        else if (strcmp(args[0], "shared") == 0)
            proc_shared(L,&args[1]);
        else if (strcmp(args[0], "readfile") == 0)
            Cmd_ReadFile(&args[1]);
        else if (strcmp(args[0], "writefile") == 0)
            Cmd_WriteFile(&args[1]);
        else if (strcmp(args[0], "read") == 0)
            Cmd_Read(&args[1]);
        else if (strcmp(args[0], "write") == 0)
            Cmd_Write(&args[1]);
        else if (strcmp(args[0], "recurse") == 0)
            Cmd_Recurse(&args[1]);
        else if (strcmp(args[0], "uid") == 0)
            Cmd_uid(&args[1]);
        else if (strcmp(*args, "envvar") == 0)
            Cmd_envvar(&args[1]);
        else if (strcmp(args[0], "showenv") == 0)
            proc_showenv(&args[1]);
        else if (strcmp(args[0], "fork") == 0)
            Cmd_fork(&args[1],LP);
        else if (strcmp(args[0], "exec") == 0)
            Cmd_exec(&args[1]);
        else if (strcmp(args[0], "jobs") == 0)
            ImprimirListaProcesos(LP);
        else if (strcmp(args[0], "deljobs") == 0)
            proc_deljobs(LP,args[1]);
        else if (strcmp(args[0], "quit") == 0 || strcmp(args[0], "exit") == 0 || strcmp(args[0], "bye") == 0) {
            free(comando);
            return true; // salir
        }
        else
            Cmd_EjecutarExterno(&args[0], comando, LP);
    }
    free(comando);
    return false;
}

//Gestiona el histórico de comandos
void historic(char * args[], tHistoric *h, tList *l, ListaBloques *L, ListaProcesos *LP, Estados *estado) {
    char * finptr;
    int num;
    if (*args == NULL) {
        ImprimirComandos(h);
        return;
    }
    num = (int) strtol(*args, &finptr, 10); //finptr apunta al primer caracter que no ha podido convertirse en int
    if (*finptr == '\0') { //si finptr apunta a \0 significa que se ha podido convertir el string exitosamente
        if ((*args)[0] == '-' && abs(num) <= h -> lastPos)//historic -n
            ImprimirLastComandos(h,abs(num));
        else if (num <= h -> lastPos && num >= 0)//historic n
            procesarEntrada(estado, h,l, L, LP,GetComando(h,num));
        else
            printf("Error: No existe la posicion %d en el historial de comandos\n", abs(num));
        return;
    }
    if (strcmp(*args, "-count") == 0)
        printf ("Hay %d comandos guardados en el historial de comandos\n", h->lastPos+1);
    else if (strcmp(*args, "-clear") == 0)
        EliminarComandos(h);
    else
        printf("Error: Argumento no reconocido: %s\n", *args);
}

int main(int argc, char *argv[], char *envp[]) {
    arg3_env = envp;
    tList l;
    tHistoric h;
    ListaBloques L;
    ListaProcesos LP;
    Estados estado= {false, false, 0, false}; //se inicializa la estructura de estados
    CrearHistorica(&h); //tambien la lista de historicos
    CreateEmptyList(&l); //y la lista de ficheros abiertos
    CrearListaMemoria(&L);
    CrearListaProcesos(&LP);
    AnadirAFicherosAbiertos(&l, 0, "entrada estandar", O_RDWR); //se añaden los descriptores reservados
    AnadirAFicherosAbiertos(&l, 1, "salida estandar", O_RDWR);
    AnadirAFicherosAbiertos(&l, 2, "error estandar", O_RDWR);
    bool terminado = false;
    char cadena[MAXCADENA];
    printf("help [command] for extra information about the commands on this shell\nquit, bye or exit for leaving this shell\n\n");
    while (!terminado) {
        printf("# ");
        if (fgets(cadena, MAXCADENA, stdin) == NULL) {
            printf("\n");
            break;
        }
        terminado = procesarEntrada(&estado, &h, &l, &L, &LP, cadena);
    }
    LiberarMemoria(&L);
    LiberarHistorica(&h);
    LiberarListaFicheros(&l);
    LiberarListaProcesos(&LP);
    return 0;
}