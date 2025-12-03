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

    if(argc != 3) {
        printf("Uso: %s [archivo_query] [prioridad]\n", argv[0]);
        return -1;
    }

    query = argv[1];
    prioridad = atoi(argv[2]);

    inicializar_config("query");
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

    t_config* CONFIG_PATH = iniciar_config(IPS_PATH, "IPS");

    PUERTO_MASTER = config_get_string_value(CONFIG_QUERY, "PUERTO_MASTER");
    LOG_LEVEL = config_get_string_value(CONFIG_QUERY, "LOG_LEVEL");
    
    IP_MASTER = config_get_string_value(CONFIG_PATH, "IP_MASTER");
}

void iniciar_conexiones() {
    // Conexion a Master
    socket_master = crear_conexion(IP_MASTER, PUERTO_MASTER);
    log_info(LOGGER_QUERY, GREEN "## Conexión al Master exitosa. IP: <%s>, Puerto: <%s>", IP_MASTER, PUERTO_MASTER);
    if(socket_master < 0) {
        log_error(LOGGER_QUERY, "No se pudo conectar con el módulo Master");
        return;
    }
    enviar_handshake_query(socket_master);
    log_info(LOGGER_QUERY, GREEN "## Solicitud de ejecución de Query: <%s>, prioridad: <%d>", query, prioridad);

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
                log_info(LOGGER_QUERY, "Handshake Master recibido");
                break;
            
            case LECTURA:
                t_lectura* lectura = recibir_lectura(socket_master);

                log_info(LOGGER_QUERY, GREEN "## Lectura realizada: File <%s:%s>, contenido: <%s>", lectura->file, lectura->tag, lectura->contenido);

                free(lectura->file);
                free(lectura->tag);
                free(lectura->contenido);
                free(lectura);
                break;

            case FIN_QUERY:
                int estado = recibir_entero(socket_master);
                if(estado == 1) {
                    log_info(LOGGER_QUERY, GREEN "## Query Finalizada - <EXITO>");
                } else {
                    manejar_errores();
                }

                terminar_query();
                break;

            default:
                log_warning(LOGGER_QUERY, "Código de operación desconocido: %d", cod);
                break;
        }

    }
}

void manejar_errores() {
    if(strcmp(query, "ESCRITURA_ARCHIVO_COMMITED") == 0) log_error(LOGGER_QUERY, "## Query Finalizada - <ESCRITURA_ARCHIVO_COMMITED>");
    else if(strcmp(query, "FILE_EXISTENTE") == 0) log_error(LOGGER_QUERY, "## Query Finalizada - <FILE_EXISTENTE>");
    else if(strcmp(query, "LECTURA_FUERA_DEL_LIMITE") == 0) log_error(LOGGER_QUERY, "## Query Finalizada - <LECTURA_FUERA_DEL_LIMITE>");
    else if(strcmp(query, "TAG_EXISTENTE") == 0) log_error(LOGGER_QUERY, "## Query Finalizada - <TAG_EXISTENTE>");
    else log_error(LOGGER_QUERY, "## Query Finalizada - <ERROR>");
}

void terminar_query() {
    close(socket_master);

    config_destroy(CONFIG_QUERY);
    log_destroy(LOGGER_QUERY);

    exit(EXIT_SUCCESS);
}

// ⠄⠄⠄⠄⠄⠄⠄⠄⠄⣾⣿⣿⣿⣿⡄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄⠄
// ⠄⠄⠄⠄⠄⠄⠄⠄⣼⣿⣿⣿⣿⣿⣿⣧⠄⠄⠄⠄⠄⣀⣀⠄⠄⠄⠄⠄⠄⠄
// ⠄⠄⠄⠄⠄⠄⢀⣾⣿⣿⣿⣿⣿⣿⣿⣿⣧⠄⠄⠄⣾⠛⠛⣷⢀⣾⠟⠻⣦⠄
// ⠄⠄⠄⠄⠄⠄⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⡀⠄⠄⢰⡿⠋⠄⠄⣠⡾⠋⠄
// ⠄⠄⠄⠄⠄⣰⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⡄⠄⣬⡄⠄⠄⠄⣭⡅⠄⠄
// ⠄⠄⠄⠄⢰⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡆⠄⠄⠄⠄⠄⠄⠄⠄⠄
// ⠄⠄⠄⠄⢛⣛⣛⣛⣛⣛⣛⣛⣛⡛⢋⣉⣭⣭⣥⣬⣤⣤⣀⠄⠄⠄⠄⠄⠄⠄
// ⠄⠄⣴⣵⣿⣟⡉⣥⣶⣶⠶⠶⠬⣉⡂⠹⣟⡫⠽⠟⢒⣒⠒⠆⠄⠄⠄⠄⠄⠄
// ⠄⣼⣿⣿⣿⣿⣿⣶⣭⣃⡈⠄⠄⠘⠃⡰⢶⣶⣿⠏⠄⠄⠙⡛⠄⠄⠄⠄⠄⠄
// ⢰⣿⣿⣿⣿⣿⣿⣿⣯⣉⣉⣩⣭⣶⣿⡿⠶⠶⠶⠶⠶⠾⣋⠄⠄⠄⠄⠄⠄⠄
// ⢾⣿⣿⣿⣿⣿⣿⣿⢩⣶⣒⠒⠶⢖⣒⣚⡛⠭⠭⠭⠍⠉⠁⠄⠄⠄⣀⣀⡀⠄
// ⠘⢿⣿⣿⣿⣿⣿⣿⣧⣬⣭⣭⣭⣤⡤⠤⠶⠟⣋⣀⣀⡀⢀⣤⣾⠟⠋⠈⢳⠄
// ⣴⣦⡒⠬⠭⣭⣭⣭⣙⣛⠋⠭⡍⠁⠈⠙⠛⠛⠛⠛⢻⠛⠉⢻⠁⠄⠄⠄⢸⡀
// ⣿⣿⣿⣿⣷⣦⣤⠤⢬⢍⣼⣦⡾⠛⠄⠄⠄⠄⠄⠄⠈⡇⠄⢸⠄⠄⠄⢦⣄⣇
// ⣿⣿⡿⣋⣭⣭⣶⣿⣶⣿⣿⣿⠟⠛⠃⠄⠄⠄⠄⠄⢠⠃⠄⡜⠄⠄⠄⠔⣿⣿