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
extern  int socket_storage;

extern pthread_t hilo_com_master;
extern pthread_t hilo_com_storage;

extern int id;

void inicializar_config(char* );
void iniciar_worker();
void iniciar_conexiones();
void* manejar_comunicaciones_master();
void* manejar_comunicaciones_storage();
void manejar_comu_master();
void manejar_comu_storage();

#endif //WORKER_H_