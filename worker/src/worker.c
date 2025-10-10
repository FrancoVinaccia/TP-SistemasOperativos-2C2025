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

    LOGGER_WORKER = iniciar_logger("query.log", "QUERY");
    CONFIG_WORKER = iniciar_config(config_path, "QUERY");

    IP_MASTER = config_get_string_value(CONFIG_WORKER, "IP_MASTER");
    PUERTO_MASTER = config_get_string_value(CONFIG_WORKER, "PUERTO_MASTER");
    IP_STORAGE = config_get_string_value(CONFIG_WORKER, "IP_STORAGE");
    PUERTO_STORAGE = config_get_string_value(CONFIG_WORKER, "PUERTO_STORAGE");
    TAM_MEMORIA = config_get_int_value(CONFIG_WORKER, "TAM_MEMORIA");
    RETARDO_MEMORIA = config_get_int_value(CONFIG_WORKER, "RETARDO_MEMORIA");
    ALGORITMO_REEMPLAZO = config_get_string_value(CONFIG_WORKER, "ALGORITMO_REEMPLAZO");
    PATH_SCRIPTS = config_get_string_value(CONFIG_WORKER, "PATH_SCRIPTS");
    LOG_LEVEL = config_get_string_value(CONFIG_WORKER, "LOG_LEVEL");
}

void iniciar_worker() {
    pthread_mutex_init(&mutex_interrupcion, NULL);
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
    enviar_handshake(socket_storage, HANDSHAKE_WORKER);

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

void manejar_comu_master() {
    op_code cod;
    while (1) {
        ssize_t bytes_recibidos = recv(socket_master, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            log_error(LOGGER_WORKER, "CLIENTE DESCONECTADO");
            break;
        }

        switch (cod) {
            case HANDSHAKE_MASTER:
                log_info(LOGGER_WORKER, "HANDSHAKE_MASTER recibido");
                break;
            case QUERY:
                t_query* query = recibir_query(socket_master);

                log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se recibe la Query. El path de operaciones es: <%s>", query->id, query->path);

                ejecutar_ciclo_instruccion(query);

                log_info(LOGGER_WORKER, "Se termino el ciclo del query: %d", query->id);
                break;

            case INTERRUPCION:
                pthread_mutex_lock(&mutex_interrupcion);
                hay_interrupcion = true;
                pthread_mutex_unlock(&mutex_interrupcion);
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
                break;
            default:
                log_warning(LOGGER_WORKER, "Código de operación desconocido: %d en server STORAGE", cod);
                break;
        }

    }
}