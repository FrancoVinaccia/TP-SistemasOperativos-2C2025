#include "include/gestor.h"

t_log* LOGGER_STORAGE;
t_config* CONFIG_STORAGE;

char* PUERTO_ESCUCHA;
bool FRESH_START;
char* PUNTO_MONTAJE;
int RETARDO_OPERACION;
int RETARDO_ACCESO_BLOQUE;
char* LOG_LEVEL;
char* IP_STORAGE;

int TAM_FS;
int TAM_BLOQUES;

int socket_server_worker;
int socket_worker;

pthread_t hilo_server_worker;

bool storage_terminado = false;
int cant_workers = 0;

t_list* lista_workers;
t_list* lista_files;

pthread_mutex_t mutex_bitmap;
pthread_mutex_t mutex_lista_files;
pthread_mutex_t mutex_delete;
pthread_mutex_t mutex_flush;

int main(int argc, char* argv[]) {

    if(strcmp(argv[1], "IPS") == 0) {
        if(argc != 6) {
            printf("Uso: %s IPS [IP_STORAGE] [IP_MASTER] [IP_WORKER] [IP_QUERIES]", argv[0]);
            return -1;
        }

        escribir_ips(argv[2], argv[3], argv[4], argv[5]);

        return 0;
    }

    if(strcmp(argv[1], "SUPER") == 0) {
        if(argc != 4) {
            printf("Uso: %s SUPER [tam_fs] [tam_bloque]", argv[0]);
        }
        iniciar_super(atoi(argv[2]), atoi(argv[3]), "storage");

        return 0;
    }

    if(argc != 2) {
        printf("Uso: %s [config]", argv[0]);
        return -1;
    }

    char* config = argv[1];

    inicializar_config(config);
    iniciar_conexiones();
    iniciar_storage();

    pthread_exit(NULL);

    return 0;
}

void escribir_ips(char* ip_storage, char* ip_master, char* ip_worker, char* ip_queries) {
    FILE* archivo = fopen("../../utils/ips.config", "w");
    if (archivo == NULL) {
        perror("Error al abrir el archivo de configuración");
        exit(EXIT_FAILURE);
    }

    fprintf(archivo, "IP_STORAGE=%s\n", ip_storage);
    fprintf(archivo, "IP_MASTER=%s\n", ip_master);
    fprintf(archivo, "IP_WORKER=%s\n", ip_worker);
    fprintf(archivo, "IP_QUERIES=%s\n", ip_queries);

    fclose(archivo);
}

void inicializar_config(char* arg) {
    char config_path[256];
    strcpy(config_path, "../configs/");
    strcat(config_path, arg);
    strcat(config_path, ".config");

    LOGGER_STORAGE = iniciar_logger("storage.log", "STORAGE");
    CONFIG_STORAGE = iniciar_config(config_path, "STORAGE");

    t_config* CONFIG_PATH = iniciar_config(IPS_PATH, "IPS");

    PUERTO_ESCUCHA = config_get_string_value(CONFIG_STORAGE, "PUERTO_ESCUCHA");
    FRESH_START = strcmp(config_get_string_value(CONFIG_STORAGE, "FRESH_START"), "TRUE") == 0;
    PUNTO_MONTAJE = config_get_string_value(CONFIG_STORAGE, "PUNTO_MONTAJE");
    RETARDO_OPERACION = config_get_int_value(CONFIG_STORAGE, "RETARDO_OPERACION");
    RETARDO_ACCESO_BLOQUE = config_get_int_value(CONFIG_STORAGE, "RETARDO_ACCESO_BLOQUE");
    LOG_LEVEL = config_get_string_value(CONFIG_STORAGE, "LOG_LEVEL");
    
    IP_STORAGE = config_get_string_value(CONFIG_PATH, "IP_STORAGE");

    char super_path[256];
    strcpy(super_path, PUNTO_MONTAJE);
    strcat(super_path, "/superblock.config");
    t_config* CONFIG_SUPER = iniciar_config(super_path, "SUPERBLOCK");

    TAM_FS = config_get_int_value(CONFIG_SUPER, "FS_SIZE");
    TAM_BLOQUES = config_get_int_value(CONFIG_SUPER, "BLOCK_SIZE");
    
    config_destroy(CONFIG_SUPER);
}

void iniciar_storage() {
    // Inicializamos los semáforos
    pthread_mutex_init(&mutex_bitmap, NULL);
    pthread_mutex_init(&mutex_lista_files, NULL);
    pthread_mutex_init(&mutex_delete, NULL);
    pthread_mutex_init(&mutex_flush, NULL);

    lista_workers = list_create();
    lista_files = list_create();

    if(FRESH_START) {
        log_info(LOGGER_STORAGE, "Iniciando Storage en Fresh Start...");
        iniciar_fresh_start();
    } else {
        log_info(LOGGER_STORAGE, "Iniciando Storage en modo normal...");
        iniciar_modo_normal(string_from_format("%s/files", PUNTO_MONTAJE));
        //logear_metadatos_archivos();
    }
}

void iniciar_conexiones() {
    // Servidor Query
    socket_server_worker = iniciar_servidor(PUERTO_ESCUCHA, LOGGER_STORAGE, IP_STORAGE, "STORAGE_WORKER");
    if (socket_server_worker == -1) {
        log_error(LOGGER_STORAGE, "No se pudo iniciar el servidor de Master-Query.");
        return;
    }
    log_info(LOGGER_STORAGE, "Servidor Master-Query iniciado y escuchando en el puerto %s \n", PUERTO_ESCUCHA);

    // Iniciar hilos
    pthread_create(&hilo_server_worker, NULL, escuchar_worker, NULL);
    pthread_detach(hilo_server_worker);
}

void* escuchar_worker() {
    log_info(LOGGER_STORAGE, "El hilo de escuchar_worker ha iniciado");
    server_escuchar("STORAGE-WORKER", socket_server_worker);
    if(!storage_terminado) log_warning(LOGGER_STORAGE, "El servidor de storage_worker termino inesperadamente.");
    return NULL;
}

/*----------------------------------------------------------------------------------------------------------------------------*/

int server_escuchar(char *server_name, int server_socket) {
    while (!storage_terminado) {
        int cliente_socket = esperar_cliente(server_socket, LOGGER_STORAGE);

        if (cliente_socket == -1) {
            log_warning(LOGGER_STORAGE, "[%s] Error al aceptar conexión. Reintentando...", server_name);
            continue;
        }

        void* funcion;
        if(server_socket == socket_server_worker) {
            socket_worker = cliente_socket;
            funcion = procesar_conexion_worker;
        } else{
            log_error(LOGGER_STORAGE, "SOCKET DESCONOCIDO");
        }

        pthread_t hilo_cliente;
        t_procesar_conexion_args *args = malloc(sizeof(t_procesar_conexion_args));
        if (!args) {
            log_error(LOGGER_STORAGE, "[%s] Error al asignar memoria para las conexiones.", server_name);
            close(cliente_socket);
            continue;
        }

        args->log = LOGGER_STORAGE;
        args->fd = cliente_socket;
        args->server_name = strdup(server_name);

        if (pthread_create(&hilo_cliente, NULL, funcion, (void*)args) != 0) {
            log_error(LOGGER_STORAGE, "[%s] Error al crear hilo para cliente.", server_name);
            free(args->server_name);
            free(args);
            close(cliente_socket);
            continue;
        }

        pthread_detach(hilo_cliente);
        log_info(LOGGER_STORAGE, "[%s] Hilo creado para procesar la conexión.", server_name);
    }
    return 0; // Este punto no se alcanza debido al ciclo infinito.
}

void* procesar_conexion_worker(void* void_args) {
    t_procesar_conexion_args *args = (t_procesar_conexion_args *)void_args;
    int socket_cliente = args->fd;
    free(args->server_name);
    free(args);

    op_code cod;
    while(1) {
        ssize_t bytes_recibidos = recv(socket_cliente, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            cant_workers--;
            for(int i = 0; i < list_size(lista_workers); i++) {
                t_worker* w = list_get(lista_workers, i);
                if(w->socket == socket_cliente) {
                    log_info(LOGGER_STORAGE, GREEN "## Se desconecta el Worker <%d> - Cantidad de Workers: <%d>", w->id, cant_workers);
                    list_remove_and_destroy_element(lista_workers, i, free);
                    break;
                }
            }

            if(cant_workers == 0 || storage_terminado) terminar_storage();
            break;
        }

        usleep(RETARDO_OPERACION * 1000);

        switch(cod) {
            case HANDSHAKE_WORKER:
                uint32_t id_worker = recibir_entero(socket_cliente);
                cant_workers++;
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, HANDSHAKE_STORAGE, TAM_BLOQUES);

                t_worker* nuevo_worker = malloc(sizeof(t_worker));
                nuevo_worker->id = id_worker;
                nuevo_worker->socket = socket_cliente;
                list_add(lista_workers, nuevo_worker);

                log_info(LOGGER_STORAGE, GREEN "## Se conecta el Worker <%d> - Cantidad de Workers: <%d>", id_worker, cant_workers);
                break;
                
            case INST_CREATE:
                t_file_tag* inst_create = recibir_file_tag(socket_cliente);
                int resultado_create = create_file_tag(inst_create->file, inst_create->tag);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_CREATE, resultado_create);

                if(resultado_create == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - File Creado <%s>:<%s>", inst_create->qid, inst_create->file, inst_create->tag);
                }

                free(inst_create->file);
                free(inst_create->tag);
                free(inst_create);
                break;

            case INST_TRUNCATE:
                t_truncate* inst_truncate = recibir_truncate(socket_cliente);
                int resultado_truncate = truncate_op(inst_truncate->file, inst_truncate->tag, inst_truncate->tamanio, inst_truncate->qid);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_TRUNCATE, resultado_truncate);

                if(resultado_truncate == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - File Truncado <%s>:<%s> - Tamaño: <%d>", inst_truncate->qid, inst_truncate->file, inst_truncate->tag, inst_truncate->tamanio);
                }

                free(inst_truncate->file);
                free(inst_truncate->tag);
                free(inst_truncate);
                break;

            case SOLICITUD_PAGINA:
                t_solicitud_pagina* solicitud_pagina = recibir_solicitud_pagina(socket_cliente);
                char* contenido = obtener_contenido_pag(solicitud_pagina->file, solicitud_pagina->tag, solicitud_pagina->nro_pag);
                enviar_string(socket_cliente, contenido, SOLICITUD_PAGINA);

                if(strcmp(contenido, "FUERA_DEL_LIMITE") != 0) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - Bloque Lógico Leído <%s>:<%s> - Número de Bloque: <%d>", solicitud_pagina->qid, solicitud_pagina->file, solicitud_pagina->tag, solicitud_pagina->nro_pag);
                }

                free(contenido);

                free(solicitud_pagina->file);
                free(solicitud_pagina->tag);
                free(solicitud_pagina);
                break;

            case INST_TAG:
                t_inst_tag* inst_tag = recibir_tag(socket_cliente);
                int resultado_tag = tag(inst_tag->file, inst_tag->tag, inst_tag->new_tag);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_TAG, resultado_tag);

                if(resultado_tag == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - Tag creado <%s>:<%s>", inst_tag->qid, inst_tag->file, inst_tag->new_tag);
                }

                free(inst_tag->file);
                free(inst_tag->tag);
                free(inst_tag->new_tag);
                free(inst_tag);
                break;

            case INST_COMMIT:
                t_file_tag* inst_commit = recibir_file_tag(socket_cliente);
                int commit_result = commit(inst_commit->file, inst_commit->tag, inst_commit->qid);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_COMMIT, commit_result);

                if(commit_result == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - Commit de File:Tag <%s>:<%s>", inst_commit->qid, inst_commit->file, inst_commit->tag);
                }

                free(inst_commit->file);
                free(inst_commit->tag);
                free(inst_commit);
                break;

            case INST_FLUSH:
                t_inst_flush* inst_flush = recibir_flush(socket_cliente);
                int flush_result = flush_page(inst_flush->file, inst_flush->tag, inst_flush->nro_pag, inst_flush->contenido, inst_flush->tam_contenido, inst_flush->qid);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_FLUSH, flush_result);

                free(inst_flush->file);
                free(inst_flush->tag);
                free(inst_flush->contenido);
                free(inst_flush);
                break;

            case INST_DELETE:
                t_file_tag* inst_delete = recibir_file_tag(socket_cliente);
                int delete_result = delete(inst_delete->file, inst_delete->tag, inst_delete->qid);
                enviar_respuesta(socket_cliente, LOGGER_STORAGE, INST_DELETE, delete_result);

                if(delete_result == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - Tag Eliminado <%s>:<%s>", inst_delete->qid, inst_delete->file, inst_delete->tag);
                }

                free(inst_delete->file);
                free(inst_delete->tag);
                free(inst_delete);
                break;
            
            default:
                log_warning(LOGGER_STORAGE, "Código de operación desconocido: %d", cod);
                break;
        }
    }
    return NULL;
}

void destruir_semaforos_y_mutexes() {
    pthread_mutex_destroy(&mutex_bitmap);
    pthread_mutex_destroy(&mutex_lista_files);
    pthread_mutex_destroy(&mutex_delete);
    pthread_mutex_destroy(&mutex_flush);

    log_info(LOGGER_STORAGE, "Se destruyeron semáforos y mutexes.");
}

void limpiar_y_destruir_listas() {
    for(int i = 0; i < list_size(lista_workers); i++) {
        t_worker* w = list_get(lista_workers, i);
        free(w);
    }
    list_destroy(lista_workers);

    for(int i = 0; i < list_size(lista_files); i++) {
        t_file* f = list_get(lista_files, i);
        free(f->file);
        for(int j = 0; j < list_size(f->tags); j++) {
            t_tag* t = list_get(f->tags, j);
            free(t->tag);
            free(t->path_tag);
            free(t->path_logical);
            config_destroy(t->config);
            free(t);
        }
        list_destroy(f->tags);
        free(f);
    }
    list_destroy(lista_files);

    log_info(LOGGER_STORAGE, "Se limpiaron y destruyeron las listas.");
}

void terminar_storage() {
    log_info(LOGGER_STORAGE, "Terminando el Storage...");

    // Cerrar los sockets de servidores
    close(socket_server_worker);
    close(socket_worker);

    // Destruir estructuras de datos
    destruir_semaforos_y_mutexes();
    limpiar_y_destruir_listas();

    // Liberar recursos finales
    config_destroy(CONFIG_STORAGE);
    log_destroy(LOGGER_STORAGE); 

    exit(EXIT_SUCCESS);
}

// ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣠⣤⣤⣤⣤⣤⣶⣦⣤⣄⡀⠀⠀⠀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⢀⣴⣿⡿⠛⠉⠙⠛⠛⠛⠛⠻⢿⣿⣷⣤⡀⠀⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠀⣼⣿⠋⠀⠀⠀⠀⠀⠀⠀⢀⣀⣀⠈⢻⣿⣿⡄⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⣸⣿⡏⠀⠀⠀⣠⣶⣾⣿⣿⣿⠿⠿⠿⢿⣿⣿⣿⣄⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⣿⣿⠁⠀⠀⢰⣿⣿⣯⠁⠀⠀⠀⠀⠀⠀⠀⠈⠙⢿⣷⡄⠀
// ⠀⠀⣀⣤⣴⣶⣶⣿⡟⠀⠀⠀⢸⣿⣿⣿⣆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣿⣷⠀
// ⠀⢰⣿⡟⠋⠉⣹⣿⡇⠀⠀⠀⠘⣿⣿⣿⣿⣷⣦⣤⣤⣤⣶⣶⣶⣶⣿⣿⣿⠀
// ⠀⢸⣿⡇⠀⠀⣿⣿⡇⠀⠀⠀⠀⠹⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠃⠀
// ⠀⣸⣿⡇⠀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠉⠻⠿⣿⣿⣿⣿⡿⠿⠿⠛⢻⣿⡇⠀⠀
// ⠀⣿⣿⠁⠀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣿⣧⠀⠀
// ⠀⣿⣿⠀⠀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣿⣿⠀⠀
// ⠀⣿⣿⠀⠀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣿⣿⠀⠀
// ⠀⢿⣿⡆⠀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣿⡇⠀⠀
// ⠀⠸⣿⣧⡀⠀⣿⣿⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣿⣿⠃⠀⠀
// ⠀⠀⠛⢿⣿⣿⣿⣿⣇⠀⠀⠀⠀⠀⣰⣿⣿⣷⣶⣶⣶⣶⠶⠀⢠⣿⣿⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⣿⣿⠀⠀⠀⠀⠀⣿⣿⡇⠀⣽⣿⡏⠁⠀⠀⢸⣿⡇⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⣿⣿⠀⠀⠀⠀⠀⣿⣿⡇⠀⢹⣿⡆⠀⠀⠀⣸⣿⠇⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⢿⣿⣦⣄⣀⣠⣴⣿⣿⠁⠀⠈⠻⣿⣿⣿⣿⡿⠏⠀⠀⠀⠀
// ⠀⠀⠀⠀⠀⠀⠀⠈⠛⠻⠿⠿⠿⠿⠋⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀