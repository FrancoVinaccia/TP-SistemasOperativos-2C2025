#ifndef QUETRY_H_
#define QUETRY_H_

extern t_log* LOGGER_QUERY;
extern t_config* CONFIG_QUERY;

extern char* IP_MASTER;
extern char* PUERTO_MASTER;
extern char* LOG_LEVEL;

extern int socket_master;

extern pthread_t hilo_com_master;

extern char* query;
extern int prioridad;

void inicializar_config(char* arg);
void iniciar_conexiones();
void* manejar_comunicaciones_master();
void manejar_comu_master();

#endif /* QUETRY_H_ */