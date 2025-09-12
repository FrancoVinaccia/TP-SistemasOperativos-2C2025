#include "include/gestor.h"

t_log* LOGGER_QUERY;
t_config* CONFIG_QUERY;

char* IP_MASTER;
char* PUERTO_MASTER;
char* LOG_LEVEL;

int socket_master;

pthread_t hilo_com_master;

char* query;
int prioridad;

int main(int argc, char* argv[]) {

    if(argc != 4) {
        printf("Uso: %s [archivo_config] [archivo_query] [prioridad]\n", argv[0]);
        return -1;
    }

    char* config = argv[1];
    query = argv[2];
    prioridad = atoi(argv[3]);

    inicializar_config(config);
    iniciar_conexiones();

    pthread_exit(NULL);

    return 0;
}

void inicializar_config(char* arg) {
    char config_path[256];
    strcpy(config_path, "../configs/");
    strcat(config_path, arg);
    strcat(config_path, ".config");

    LOGGER_QUERY = iniciar_logger("query.log", "QUERY");
    CONFIG_QUERY = iniciar_config(config_path, "QUERY");

    IP_MASTER = config_get_string_value(CONFIG_QUERY, "IP_MASTER");
    PUERTO_MASTER = config_get_string_value(CONFIG_QUERY, "PUERTO_MASTER");
    LOG_LEVEL = config_get_string_value(CONFIG_QUERY, "LOG_LEVEL");
}

void iniciar_conexiones() {
    // Conexion a Master
    socket_master = crear_conexion(IP_MASTER, PUERTO_MASTER);
    if(socket_master < 0) {
        log_error(LOGGER_QUERY, "No se pudo conectar con el módulo Master");
        return;
    }
    enviar_handshake_query(socket_master);

    // Iniciar hilos
    pthread_create(&hilo_com_master, NULL, manejar_comunicaciones_master, NULL);
    pthread_detach(hilo_com_master);
}

void* manejar_comunicaciones_master() {
    manejar_comu_master();
    return NULL; 
}

void manejar_comu_master() {
    op_code cod;
    while (1) {
        ssize_t bytes_recibidos = recv(socket_master, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            log_error(LOGGER_QUERY, "CLIENTE DESCONECTADO");
            break;
        }

        switch (cod) {
            case HANDSHAKE_MASTER:
                log_info(LOGGER_QUERY, "HANDSHAKE_MASTER recibido");
                break;
            default:
                log_warning(LOGGER_QUERY, "Código de operación desconocido: %d", cod);
                break;
        }

    }
}