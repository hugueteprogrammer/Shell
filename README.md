# 💻 Unix Shell en C

Intérprete de comandos (shell) desarrollado en **C** sobre entorno **Linux/POSIX**. Permite ejecutar programas externos en primer y segundo plano, gestionar descriptores de archivo, inspeccionar y manipular la memoria del proceso y controlar variables de entorno y credenciales.

---

## Características principales

### Sistema de archivos y descriptores
- Navegación y consulta del directorio de trabajo (`chdir`, `getcwd`).
- Creación y borrado de ficheros y directorios, incluyendo borrado recursivo (`create`, `erase`, `delrec`).
- Listado configurable de directorios con soporte para formato largo/corto, enlaces simbólicos, archivos ocultos y recursividad (`dir`, `setdirparams`, `getdirparams`).
- Gestión manual de la tabla de ficheros abiertos y posicionamiento del offset (`open`, `close`, `dup`, `listopen`, `lseek`, `writestr`).

### Gestión e inspección de memoria
- Reserva y liberación de bloques dinámicos (`malloc`, `free`).
- Mapeo de ficheros en memoria (`mmap`, `mmap -free`).
- Creación, conexión y desvinculación de segmentos de memoria compartida System V (`shared -create`, `shared`, `shared -free`, `shared -delkey`).
- Volcado hexadecimal y rellenado de memoria (`memdump`, `memfill`).
- Diagnóstico del mapa de memoria del proceso: direcciones de variables (`.data`, `.bss`, stack), funciones, bloques asignados y `pmap` (`mem -vars`, `mem -funcs`, `mem -blocks`, `mem -all`, `mem -pmap`, `recurse`).
- Lectura y escritura directa entre memoria y ficheros o descriptores (`readfile`, `writefile`, `read`, `write`).

### Procesos, señales y entorno
- Ejecución de comandos externos en primer plano y segundo plano (`&`) con cambio de prioridad (`@pri`).
- Seguimiento de procesos en segundo plano con actualización de estado mediante `waitpid` (`ACTIVO`, `TERMINADO`, `DETENIDO`, `SENALADO`) y limpieza selectiva (`jobs`, `deljobs -term`, `deljobs -sig`).
- Llamadas directas a `fork` y `exec`.
- Consulta y modificación de credenciales de usuario (`uid -get`, `uid -set`) y variables de entorno a través de `envp`, `environ` y `putenv` (`showenv`, `envvar`).

### Historial y utilidades
- Historial de comandos con consulta, repetición por índice, filtrado de los últimos N comandos, conteo y borrado (`historic`, `historic N`, `historic -N`, `historic -count`, `historic -clear`).
- Información del sistema y fecha/hora (`infosys`, `date`, `hour`, `getpid`, `help`).

---

## 📂 Estructura del proyecto

```text
.
├── shell.c        # Bucle principal, parser de comandos y lógica de ejecución
├── historic.c/h   # Estructura y funciones del historial de comandos
├── lista.c/h      # Lista enlazada de ficheros abiertos y descriptores
├── memoria.c/h    # Lista enlazada de bloques de memoria (malloc, mmap, shared)
├── procesos.c/h   # Gestión de procesos en segundo plano y tabla de señales
└── Makefile       # Reglas de compilación
```

---

## 🚀 Instalación y ejecución

### Requisitos

- Sistema operativo **Linux / POSIX**

- Compilador **GCC**

- **Make**

### Compilación y ejecución

1. Clona el repositorio y entra en la carpeta del proyecto:

   ```bash

   git clone https://github.com/hugueteprogrammer/Shell.git

   cd Shell

   ```

2. Compila el proyecto con `make`:

   ```bash

   make

   ```

3. Ejecuta la shell:

   ```bash

   ./shell

   ```

   *(También puedes compilar y ejecutar en un solo paso con `make run`.)*

4. Para limpiar los archivos compilados (`.o` y ejecutable):

   ```bash

   make clean

   ```

---

## 💻 Uso básico

Una vez dentro de la shell verás el prompt `# `.

- **Ver todos los comandos disponibles:**

  ```text

  # help

  ```

- **Ver la ayuda detallada de un comando concreto:**

  ```text

  # help mmap

  # help jobs

  ```

- **Ejecutar comandos externos** (en primer plano, segundo plano con `&` o cambiando prioridad con `@pri`):

  ```text

  # ls -la

  # sleep 10 &

  # sleep 5 @10 &

  # jobs

  ```

- **Salir de la shell:**

  ```text

  # exit

  ```

  *(También funciona con `quit`, `bye` o pulsando `Ctrl+D`.)*