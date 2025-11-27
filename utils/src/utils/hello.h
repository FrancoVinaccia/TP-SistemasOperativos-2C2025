#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <stdlib.h>
#include <stdio.h>
#include <../commons/log.h>
#include <../commons/string.h>
#include <../commons/config.h>
#include <../commons/crypto.h>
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
#include <unistd.h>

#define GREEN   "\x1b[32m" // Éxito
#define BLUE    "\x1b[34m" // Info (A veces oscuro en fondo negro)
#define MAGENTA "\x1b[35m" // Debug / Trazas
#define CYAN    "\x1b[36m" // Debug / Datos

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/

extern char* IPS_PATH;

// Estructuras
typedef struct {
    t_log *log;
    int fd;
    char *server_name; 
} t_procesar_conexion_args;

typedef enum {
    HANDSHAKE_MASTER,
    HANDSHAKE_QUERY,
    HANDSHAKE_STORAGE,
    HANDSHAKE_WORKER,
    QUERY,
    LECTURA,
    FIN_QUERY,
    ERROR_QUERY,
    INST_CREATE,
    INST_TRUNCATE,
    INST_WRITE,
    INST_READ,
    INST_TAG,
    INST_COMMIT,
    INST_FLUSH,
    INST_DELETE,
    INST_END,
    INTERRUPCION,
    INT_QUERY,
    SOLICITUD_PAGINA
} op_code;

typedef struct {
	int size;
	void* stream;
} t_buffer;

typedef struct {
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;

typedef enum {
    READY,
    EXEC,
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
uint32_t recibir_id(int socket);
void enviar_respuesta(int, t_log*, op_code, int);
void enviar_string(int, char*, op_code);
char* recibir_string(int);
t_list* string_to_array(char**);

#endif //UTILS_HELLO_H_
