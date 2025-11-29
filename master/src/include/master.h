#ifndef MASTER_H_
#define MASTER_H_

extern t_log* LOGGER_MASTER;
extern t_config* CONFIG_MASTER;

extern uint32_t contador_qids;

extern char* PUERTO_ESCUCHA_WORKER;
extern char* PUERTO_ESCUCHA_QUERY;
extern char* ALGORITMO_PLANIFICACION;
extern int TIEMPO_AGING;
extern char* LOG_LEVEL;
extern char* IP_MASTER;

extern int socket_server_query;
extern int socket_server_worker;

extern pthread_t hilo_server_query;
extern pthread_t hilo_server_worker;

extern bool master_terminado;
extern bool inicio_master;

extern t_list* cola_ready;
extern t_list* cola_exec;
extern t_list* lista_queries;
extern t_list* lista_workers;

extern pthread_mutex_t mutex_qid;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_lista_queries;
extern pthread_mutex_t mutex_lista_workers;
extern pthread_mutex_t mutex_interrupcion;

extern sem_t sem_interrupcion;
extern sem_t sem_inicio;

typedef struct {
    char* query;
    int prioridad;
} t_handshake_query;

typedef struct {
    int id;
    int socket;
    bool libre;
    uint32_t qid_ejecutando;
	pthread_mutex_t mutex_worker;
} t_worker;

typedef struct {
	uint32_t qid;
    int socket;
    int prioridad;
	int pc;
	t_estado estado;
	char* path;
    pthread_mutex_t mutex_query;
    int cant_ejecuciones_actual;
} t_query;

typedef struct {
    uint32_t qid;
    int pc;
} t_query_desalojada;

typedef struct {
    char* contenido;
	uint32_t qid;
    char* file;
    char* tag;
} t_lectura;

typedef struct {
    uint32_t qid;
} t_temporizador;

void inicializar_config(char*);
void iniciar_master();
void iniciar_conexiones();
void* escuchar_query();
void* escuchar_worker();
int server_escuchar(char*, int);
void* procesar_conexion_query(void*);
void* procesar_conexion_worker(void*);
uint32_t asignar_qid();
void intentar_mover_a_execute();
void m_w(t_worker*);
void destruir_lectura(t_lectura*);
void destruir_semaforos_y_mutexes();
void limpiar_y_destruir_listas();
void limpiar_y_destruir_colas();
void terminar_master();

#endif /* MASTER_H_ */
