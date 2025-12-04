#ifndef WORKER_H_
#define WORKER_H_

extern t_log* LOGGER_WORKER;
extern t_config* CONFIG_WORKER;

extern char* IP_MASTER;
extern char* PUERTO_MASTER;
extern char* IP_STORAGE;
extern char* PUERTO_STORAGE;
extern int TAM_MEMORIA;
extern int RETARDO_MEMORIA;
extern char* ALGORITMO_REEMPLAZO;
extern char* PATH_SCRIPTS;
extern char* LOG_LEVEL;

extern int socket_master;
extern int socket_storage;

extern pthread_t hilo_com_master;
extern pthread_t hilo_com_storage;

extern pthread_mutex_t mutex_interrupcion;
extern pthread_mutex_t mutex_rta;
extern pthread_mutex_t mutex_persistencia;
extern pthread_mutex_t mutex_instante;

extern sem_t sem_respuesta;
extern sem_t sem_inicio;

extern char* respuesta_contenido;
extern bool inicio_worker;
extern int respuesta_memoria;
extern int paginas_a_persistir; 
extern int id;
extern bool hay_interrupcion;

typedef struct {
    uint32_t id;
    char* path;
    int pc;
} t_query; //Similar a PCB

typedef struct {
    char* nombre;
    char* file;
    char* tag;
    char* param1; //puede ser null
    char* param2; //puede ser null
} t_instruccion;

typedef struct {
    char* file;
    char* tag;
    int ultimo_acceso;   // Para algoritmo LRU
    int bit_uso;                // Para algoritmo CLOCK-M
    int bit_modificado;         // Para algoritmo CLOCK-M
} t_frame;

typedef struct {
    char* file;
    char* tag;
    int ultima_pagina;
    t_list* paginas; // Lista de t_entrada_tabla_pag
} t_tabla_pagina;

typedef struct {
    int nro_pagina;
    int nro_frame;
} t_entrada_tabla_pag;

typedef enum {
    CREATE,
    TRUNCATE,
    READ,
    WRITE,
    FLUSH,
    COMMIT,
    TAG, 
    DELETE,
    END,
    ERR
} t_inst;

void inicializar_config(char* );
void iniciar_worker();
void iniciar_conexiones();
void* manejar_comunicaciones_master();
void* manejar_comunicaciones_storage();
void manejar_comu_master();
void manejar_comu_storage();
void manejo_respuesta(int);
void* ejecutar_rutina_query(void*);
void destruir_semaforos_y_mutexes();
void limpiar_y_destruir_listas();
void terminar_worker();

#endif //WORKER_H_