#ifndef STORAGE_H_
#define STORAGE_H_

extern t_log* LOGGER_STORAGE;
extern t_config* CONFIG_STORAGE;

extern char* PUERTO_ESCUCHA;
extern bool FRESH_START;
extern char* PUNTO_MONTAJE;
extern int RETARDO_OPERACION;
extern int RETARDO_ACCESO_BLOQUE;
extern char* LOG_LEVEL;
extern char* IP_STORAGE;
extern int TAM_FS;
extern int TAM_BLOQUES;

extern int socket_server_worker;
extern int socket_worker;

extern pthread_t hilo_server_worker;

extern bool storage_terminado;

extern int cant_workers;

extern t_list* lista_workers;
extern t_list* lista_files;

extern pthread_mutex_t mutex_bitmap;
extern pthread_mutex_t mutex_lista_files;
extern pthread_mutex_t mutex_delete;
extern pthread_mutex_t mutex_flush;

typedef struct {
    uint32_t id;
    int socket;
} t_worker;

typedef struct {
    char* file;
    t_list* tags;
} t_file;

typedef struct {
    char* tag;
    char* path_tag;
    char* path_logical;
    t_config* config;
} t_tag;

typedef struct {
    uint32_t qid;
    char* file;
    char* tag;
} t_file_tag;

typedef struct {
    uint32_t qid;
    char* file;
    char* tag;
    int tamanio;
} t_truncate;

typedef struct {
    uint32_t qid;
    char* file;
    char* tag;
    char* new_tag;
} t_inst_tag;

typedef struct {
    uint32_t qid;
    char* file;
    char* tag;
    int nro_pag;
    int tam_contenido;
    char* contenido;
} t_inst_flush;

typedef struct {
    uint32_t qid;
    char* file;
    char* tag;
    int nro_pag;
} t_solicitud_pagina;

void inicializar_config(char* arg);
void escribir_ips(char*, char*, char*, char*);
void iniciar_storage();
void iniciar_conexiones();
void* escuchar_worker();
int server_escuchar(char *server_name, int server_socket);
void* procesar_conexion_worker(void* void_args);
void destruir_semaforos_y_mutexes();
void limpiar_y_destruir_listas();
void terminar_storage();

#endif //STORAGE_H_