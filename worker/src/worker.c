#include "include/gestor.h"

t_log* LOGGER_WORKER;
t_config* CONFIG_WORKER;

char* IP_MASTER;
char* PUERTO_MASTER;
char* IP_STORAGE;
char* PUERTO_STORAGE;
int TAM_MEMORIA;
int RETARDO_MEMORIA;
char* ALGORITMO_REEMPLAZO;
char* PATH_SCRIPTS;
char* LOG_LEVEL;

int socket_master;
int socket_storage;

pthread_t hilo_com_master;
pthread_t hilo_com_storage;

pthread_mutex_t mutex_interrupcion;
pthread_mutex_t mutex_rta;
pthread_mutex_t mutex_persistencia;
pthread_mutex_t mutex_instante;

sem_t sem_respuesta;
sem_t sem_inicio;
bool inicio_worker = false;

int respuesta_memoria;
int paginas_a_persistir;
char* respuesta_contenido;

int id;
bool hay_interrupcion;

int main(int argc, char* argv[]) {

    if(argc != 3) {
        printf("Uso: %s [archivo_config] [ID Worker] \n", argv[0]);
        return -1;
    }

    char* config = argv[1];
    id = atoi(argv[2]);

    inicializar_config(config);
    iniciar_conexiones();
    iniciar_worker();

    pthread_exit(NULL);

    return 0;
}

void inicializar_config(char* arg) {
    char config_path[256];
    strcpy(config_path, "../configs/");
    strcat(config_path, arg);
    strcat(config_path, ".config");

    LOGGER_WORKER = iniciar_logger("worker.log", "WORKER");
    CONFIG_WORKER = iniciar_config(config_path, "WORKER");

    t_config* CONFIG_PATH = iniciar_config(IPS_PATH, "IPS");

    PUERTO_MASTER = config_get_string_value(CONFIG_WORKER, "PUERTO_MASTER");
    PUERTO_STORAGE = config_get_string_value(CONFIG_WORKER, "PUERTO_STORAGE");
    TAM_MEMORIA = config_get_int_value(CONFIG_WORKER, "TAM_MEMORIA");
    RETARDO_MEMORIA = config_get_int_value(CONFIG_WORKER, "RETARDO_MEMORIA");
    ALGORITMO_REEMPLAZO = config_get_string_value(CONFIG_WORKER, "ALGORITMO_REEMPLAZO");
    PATH_SCRIPTS = config_get_string_value(CONFIG_WORKER, "PATH_SCRIPTS");
    LOG_LEVEL = config_get_string_value(CONFIG_WORKER, "LOG_LEVEL");
    
    IP_MASTER = config_get_string_value(CONFIG_PATH, "IP_MASTER");
    IP_STORAGE = config_get_string_value(CONFIG_PATH, "IP_STORAGE");
}

void iniciar_worker() {
    pthread_mutex_init(&mutex_interrupcion, NULL);
    pthread_mutex_init(&mutex_rta, NULL);
    pthread_mutex_init(&mutex_persistencia, NULL);

    sem_init(&sem_respuesta, 0, 0);
    sem_init(&sem_inicio, 0, 0);
}

void iniciar_conexiones() {
    // Conexion a Master
    socket_master = crear_conexion(IP_MASTER, PUERTO_MASTER);
    if(socket_master < 0) {
        log_error(LOGGER_WORKER, "No se pudo conectar con el módulo Master");
        return;
    }
    enviar_handshake_master(socket_master);

    // Conexion a Storage
    socket_storage = crear_conexion(IP_STORAGE, PUERTO_STORAGE);
    if(socket_storage < 0) {
        log_error(LOGGER_WORKER, "No se pudo conectar con el módulo Storage");
        return;
    }
    enviar_handshake_master(socket_storage);

    // Iniciar hilos
    pthread_create(&hilo_com_master, NULL, manejar_comunicaciones_master, NULL);
    pthread_detach(hilo_com_master);

    pthread_create(&hilo_com_storage, NULL, manejar_comunicaciones_storage, NULL);
    pthread_detach(hilo_com_storage);
}

void* manejar_comunicaciones_master() {
    manejar_comu_master();
    return NULL; 
}

void* manejar_comunicaciones_storage() {
    manejar_comu_storage();
    return NULL; 
}

void* ejecutar_rutina_query(void* arg) {
    t_query* query = (t_query*) arg;

    query_ejecutandose = query->id;

    ejecutar_ciclo_instruccion(query);

    query_ejecutandose = -1;
    
    if(query->path) free(query->path);
    free(query);

    return NULL;
}

void manejar_comu_master() {
    op_code cod;
    while (1) {
        ssize_t bytes_recibidos = recv(socket_master, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            terminar_worker();
            break;
        }

        switch (cod) {
            case HANDSHAKE_MASTER:
                log_info(LOGGER_WORKER, "HANDSHAKE_MASTER recibido");
                break;
            case QUERY:
                t_query* query = recibir_query(socket_master);
                if(!inicio_worker) sem_wait(&sem_inicio);

                log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se recibe la Query. El path de operaciones es: <%s>", query->id, query->path);

                pthread_t hilo_ejecucion;
                if (pthread_create(&hilo_ejecucion, NULL, ejecutar_rutina_query, (void*)query) != 0) {
                    log_error(LOGGER_WORKER, "Error al crear el hilo de ejecución para la query");
                    free(query->path);
                    free(query);
                } else {
                    pthread_detach(hilo_ejecucion); // Para que libere recursos al terminar solo
                }
                break;

            case INTERRUPCION:
                uint32_t qid = recibir_id(socket_master);
                log_info(LOGGER_WORKER, CYAN "INTERRUPCION recibida para la query <%d>", qid);
                if(qid == query_ejecutandose) {
                    pthread_mutex_lock(&mutex_interrupcion);
                    hay_interrupcion = true;
                    pthread_mutex_unlock(&mutex_interrupcion);
                }
                break;

            default:
                log_warning(LOGGER_WORKER, "Código de operación desconocido: %d en server MASTER", cod);
                break;
        }

    }
}

void manejar_comu_storage() {
    op_code cod;
    while (1) {
        ssize_t bytes_recibidos = recv(socket_storage, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            log_error(LOGGER_WORKER, "CLIENTE DESCONECTADO");
            break;
        }

        switch (cod) {
            case HANDSHAKE_STORAGE:
                TAM_BLOQUE = recibir_entero(socket_storage);
                iniciar_memoria();
                
                inicio_worker = true;
                sem_post(&sem_inicio);
                break;

            case INST_CREATE:
                manejo_respuesta(socket_storage);
                break;

            case INST_TRUNCATE:
                manejo_respuesta(socket_storage);
                break;

            case INST_TAG:
                manejo_respuesta(socket_storage);
                break;

            case INST_COMMIT:
                manejo_respuesta(socket_storage);
                break;

            case INST_DELETE:
                manejo_respuesta(socket_storage);
                break;

            case SOLICITUD_PAGINA:
                char* contenido = recibir_string(socket_storage);
                pthread_mutex_lock(&mutex_rta);
                respuesta_contenido = contenido;
                pthread_mutex_unlock(&mutex_rta);
                sem_post(&sem_respuesta);
                break;

            case INST_FLUSH:
                pthread_mutex_lock(&mutex_persistencia);
                int rta_flush = recibir_entero(socket_storage);
                if(paginas_a_persistir == 1 || rta_flush == 0) {
                    pthread_mutex_lock(&mutex_rta);
                    respuesta_memoria = rta_flush;
                    pthread_mutex_unlock(&mutex_rta);
                    sem_post(&sem_respuesta);
                } else {
                    paginas_a_persistir -= 1;
                }
                pthread_mutex_unlock(&mutex_persistencia);

                break;

            default:
                log_warning(LOGGER_WORKER, "Código de operación desconocido: %d en server STORAGE", cod);
                break;
        }

    }
}

void manejo_respuesta(int socket) {
    int rta = recibir_entero(socket);
    pthread_mutex_lock(&mutex_rta);
    respuesta_memoria = rta;
    pthread_mutex_unlock(&mutex_rta);
    sem_post(&sem_respuesta);
}

void destruir_semaforos_y_mutexes() {
    pthread_mutex_destroy(&mutex_interrupcion);
    pthread_mutex_destroy(&mutex_rta);
    pthread_mutex_destroy(&mutex_persistencia);
    pthread_mutex_destroy(&mutex_instante);


    sem_destroy(&sem_respuesta);
    sem_destroy(&sem_inicio);

    log_info(LOGGER_WORKER, "Se destruyeron semáforos y mutexes.");
}

void limpiar_y_destruir_listas() {
    if(list_size(lista_frames) > 0) {
        for(int i = 0; i < list_size(lista_frames); i++) {
            t_frame* frame = list_get(lista_frames, i);
            free(frame->file);
            free(frame->tag);
            free(frame);
        }
        list_destroy(lista_frames);
    }

    if(list_size(lista_tablas_paginas) > 0) {
        for(int j = 0; j < list_size(lista_tablas_paginas); j++) {
            t_tabla_pagina* tabla = list_get(lista_tablas_paginas, j);
            for(int k = 0; k < list_size(tabla->paginas); k++) {
                t_entrada_tabla_pag* entrada = list_get(tabla->paginas, k);
                free(entrada);
            }
            list_destroy(tabla->paginas);
            free(tabla->file);
            free(tabla->tag);
            free(tabla);
        }
        list_destroy(lista_tablas_paginas);
    }

    log_info(LOGGER_WORKER, "Se limpiaron y destruyeron las listas.");
}

void terminar_worker() {
    log_info(LOGGER_WORKER, "Terminando el Worker...");

    // Cerrar los sockets
    close(socket_master);
    close(socket_storage);

    // Liberar Memoria principal
    if(memoria_interna) {
        free(memoria_interna);
    }
    log_info(LOGGER_WORKER, "Memoria liberada correctamente.");

    // Destruir estructuras de datos
    destruir_semaforos_y_mutexes();
    limpiar_y_destruir_listas();

    // Liberar recursos finales
    config_destroy(CONFIG_WORKER);
    log_destroy(LOGGER_WORKER);

    exit(EXIT_SUCCESS);
}

// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⡀⠴⠤⠤⠴⠄⡄⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⣠⠄⠒⠉⠀⠀⠀⠀⠀⠀⠀⠀⠁⠃⠆⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⢀⡜⠁⠀⠀⠀⢠⡄⠀⣀⠀⠀⠀⠀⠀⠀⠀⠀⠑⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⢈⠁⠀⠀⠠⣿⠿⡟⣀⡹⠆⡿⣃⣰⣆⣤⣀⠀⠀⠹⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⣼⠀⠀⢀⣀⣀⣀⣀⡈⠁⠙⠁⠘⠃⠡⠽⡵⢚⠱⠂⠛⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠈⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⡆⠀⠀⠀⠀⢐⣢⣤⣵⡄⢀⠀⢀⢈⣉⠉⠉⠒⠤⠀⠿⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠘⡇⠀⠀⠀⠀⠀⠉⠉⠁⠁⠈⠀⠸⢖⣿⣿⣷⠀⠀⢰⡆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⡇⠀⠀⠀⠀⠀⠀⠀⠀⢀⠃⠀⡄⠀⠈⠉⠀⠀⠀⢴⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⢈⣇⠀⠀⠀⠀⠀⠀⠀⢰⠉⠀⠀⠱⠀⠀⠀⠀⠀⢠⡄⠀⠀⠀⠀⠀⣀⠔⠒⢒⡩⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⣴⣿⣤⢀⠀⠀⠀⠀⠀⠈⠓⠒⠢⠔⠀⠀⠀⠀⠀⣶⠤⠄⠒⠒⠉⠁⠀⠀⠀⢸⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⡄⠤⠒⠈⠈⣿⣿⣽⣦⠀⢀⢀⠰⢰⣀⣲⣿⡐⣤⠀⠀⢠⡾⠃⠀⠀⠀⠀⠀⠀⠀⣀⡄⣠⣵⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠘⠏⢿⣿⡁⢐⠶⠈⣰⣿⣿⣿⣿⣷⢈⣣⢰⡞⠀⠀⠀⠀⠀⠀⢀⡴⠋⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠈⢿⣿⣍⠀⠀⠸⣿⣿⣿⣿⠃⢈⣿⡎⠁⠀⠀⠀⠀⣠⠞⠉⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠈⢙⣿⣆⠀⠀⠈⠛⠛⢋⢰⡼⠁⠁⠀⠀⠀⢀⠔⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠚⣷⣧⣷⣤⡶⠎⠛⠁⠀⠀⠀⢀⡤⠊⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠁⠈⠁⠀⠀⠀⠀⠀⠠⠊⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠸⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢠⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠘⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠸⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠘⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀