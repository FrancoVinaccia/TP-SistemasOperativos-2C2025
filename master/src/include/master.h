#ifndef MASTER_H_
#define MASTER_H_

extern t_log* LOGGER_MASTER;
extern t_config* CONFIG_MASTER;

extern char* PUERTO_ESCUCHA_WORKER;
extern char* PUERTO_ESCUCHA_QUERY;
extern char* ALGORITMO_PLANIFICACION;
extern int TIEMPO_AGING;
extern char* LOG_LEVEL;
extern char* IP_MASTER;

extern int socket_server_query;
extern int socket_server_worker;
extern int socket_query;
extern int socket_worker;

extern pthread_t hilo_server_query;
extern pthread_t hilo_server_worker;

extern bool master_terminado;

typedef struct {
    char* query;
    int prioridad;
} t_handshake_query;

void inicializar_config(char*);
void iniciar_master();
void iniciar_conexiones();
void* escuchar_query();
void* escuchar_worker();
int server_escuchar(char*, int);
void* procesar_conexion_query(void*);
void* procesar_conexion_worker(void*);

#endif /* MASTER_H_ */