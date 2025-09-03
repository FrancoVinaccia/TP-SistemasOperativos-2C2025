#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <stdlib.h>
#include <stdio.h>
#include <../commons/log.h>
#include <../commons/string.h>
#include <../commons/config.h>
#include <readline/readline.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <../commons/collections/list.h>
#include <assert.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <dirent.h>
#include <errno.h>
#include <sys/time.h>
#include <math.h>

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

// Estructuras
typedef struct {
    t_log *log;
    int fd;
    char *server_name; 
} t_procesar_conexion_args;

typedef enum {
    HANDSHAKE_KERNEL,
    HANDSHAKE_DISPATCH,
    HANDSHAKE_INTERRUPT,
    HANDSHAKE_MEMORIA,
    HANDSHAKE_CPU,
    HANDSHAKE_IO,
    KERNEL_TERMINADO,
    PETICION_IO,
    RESPUESTA_IO,
    FIN_IO,
    SOLICITUD_PROCESO,
    RESPUESTA_PROCESO,
    FIN_PROCESO,
    SOLICITUD_INSTRUCCION,
    INSTRUCCION,
    PROCESO,
    MEMORY_DUMP,
    SYSCALL_INIT_PROC,
    SYSCALL_IO,
    SYSCALL_MEMORY_DUMP,
    SYSCALL_EXIT_PROC,
    RESPUESTA_LIBERAR_ESPACIO,
    RESPUESTA_DUMP_MEMORY,
    DEVOLVER_CONTROL_KERNEL,
    PROCESO_SUS_BLOCKED,
    INT_DESALOJO,
    RTA_DESALOJO,
    SOLICITUD_MARCO,
    SOLICITUD_CONTENIDO,
    TLB_A_ACTUALIZAR,
    WRITE_MEM,
    RTA_MARCO,
    RTA_CONTENIDO,
    LIMPIAR_PROCESO
} op_code;

typedef enum {
    NOOP,
    WRITE,
    READ,
    GOTO,
    IO,
    INIT_PROC,
    DUMP_MEMORY,
    INST_EXIT,
    ERROR_INSTRUCCION
} instrucciones;

typedef struct {
	int size;
	void* stream;
} t_buffer;

typedef struct {
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;

typedef enum {
    SC,
    NEW,
    READY,
    EXEC,
    BLOCKED,
    SUSP_READY,
    SUSP_BLOCKED,
    EXIT
} t_estado;

char* estado_a_string(t_estado);

// Funciones Conexiones
int iniciar_servidor(char*, t_log* , char* , char* );
int esperar_cliente(int, t_log*);
void iterator(char*);
t_log *iniciar_logger(char*, char*);
t_config *iniciar_config(char*, char*);
int crear_conexion(char*, char*);

// Funciones Envio y Recibo de Paquetes
void enviar_handshake(int, op_code);
void crear_buffer(t_paquete *);
t_paquete *crear_paquete_con_codigo_de_operacion(op_code);
void eliminar_paquete(t_paquete*);
t_paquete* recibir_paquete(int);
int enviar_paquete(t_paquete *, int);
int recibir_entero(int);
uint32_t recibir_pid(int);
void enviar_respuesta(int, t_log*, op_code, int);
void enviar_limpieza_proceso(int, uint32_t);

#endif //UTILS_HELLO_H_
