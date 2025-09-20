#include "include/gestor.h"

t_log* LOGGER_MASTER;
t_config* CONFIG_MASTER;

char* PUERTO_ESCUCHA_QUERY;
char* PUERTO_ESCUCHA_WORKER;
char* ALGORITMO_PLANIFICACION;
int TIEMPO_AGING;
char* LOG_LEVEL;
char* IP_MASTER;

int socket_server_query;
int socket_server_worker;
int socket_query;
int socket_worker;

pthread_t hilo_server_query;
pthread_t hilo_server_worker;

bool master_terminado = false;

int main(int argc, char* argv[]) {

    if(argc != 2) {
        printf("Uso: %s [config]", argv[0]);
        return -1;
    }

    char* config = argv[1];

    inicializar_config(config);
    iniciar_conexiones();
    iniciar_master();

    pthread_exit(NULL);

    return 0;
}

void inicializar_config(char* arg) {
    char config_path[256];
    strcpy(config_path, "../configs/");
    strcat(config_path, arg);
    strcat(config_path, ".config");

    LOGGER_MASTER = iniciar_logger("master.log", "MASTER");
    CONFIG_MASTER = iniciar_config(config_path, "MASTER");

    PUERTO_ESCUCHA_WORKER = config_get_string_value(CONFIG_MASTER, "PUERTO_ESCUCHA_WORKER");
    PUERTO_ESCUCHA_QUERY = config_get_string_value(CONFIG_MASTER, "PUERTO_ESCUCHA_QUERY");
    ALGORITMO_PLANIFICACION= config_get_string_value(CONFIG_MASTER, "ALGORITMO_PLANIFICACION");
    TIEMPO_AGING = config_get_int_value(CONFIG_MASTER, "TIEMPO_AGING");
    LOG_LEVEL = config_get_string_value(CONFIG_MASTER, "LOG_LEVEL");
    IP_MASTER = config_get_string_value(CONFIG_MASTER, "IP_MASTER");
}

void iniciar_master() {
    
}

void iniciar_conexiones() {
    // Servidor Query
    socket_server_query = iniciar_servidor(PUERTO_ESCUCHA_QUERY, LOGGER_MASTER, IP_MASTER, "MASTER_QUERY");
    if (socket_server_query == -1) {
        log_error(LOGGER_MASTER, "No se pudo iniciar el servidor de Master-Query.");
        return;
    }
    log_info(LOGGER_MASTER, "Servidor Master-Query iniciado y escuchando en el puerto %s \n", PUERTO_ESCUCHA_QUERY);

    // Servidor Worker
    socket_server_worker = iniciar_servidor(PUERTO_ESCUCHA_WORKER, LOGGER_MASTER, IP_MASTER, "MASTER_WORKER");
    if (socket_server_worker == -1) {
        log_error(LOGGER_MASTER, "No se pudo iniciar el servidor de Master-Worker.");
        return;
    }
    log_info(LOGGER_MASTER, "Servidor Master-Worker iniciado y escuchando en el puerto %s \n", PUERTO_ESCUCHA_WORKER);

    // Iniciar hilos
    pthread_create(&hilo_server_query, NULL, escuchar_query, NULL);
    pthread_detach(hilo_server_query);

    pthread_create(&hilo_server_worker, NULL, escuchar_worker, NULL);
    pthread_detach(hilo_server_worker);
}

void* escuchar_query() {
    log_info(LOGGER_MASTER, "El hilo de escuchar_query ha iniciado");
    server_escuchar("MASTER-QUERY", socket_server_query);
    if(!master_terminado) log_warning(LOGGER_MASTER, "El servidor de master_query termino inesperadamente.");
    return NULL;
}

void* escuchar_worker() {
    log_info(LOGGER_MASTER, "El hilo de escuchar_worker ha iniciado");
    server_escuchar("MASTER-WORKER", socket_server_worker);
    if(!master_terminado) log_warning(LOGGER_MASTER, "El servidor de master_worker termino inesperadamente.");
    return NULL;
}

/*----------------------------------------------------------------------------------------------------------------------------*/

int server_escuchar(char *server_name, int server_socket) {
    while (!master_terminado) {
        int cliente_socket = esperar_cliente(server_socket, LOGGER_MASTER);

        if (cliente_socket == -1) {
            log_warning(LOGGER_MASTER, "[%s] Error al aceptar conexión. Reintentando...", server_name);
            continue;
        }

        void* funcion;
        if(server_socket == socket_server_query) {
            socket_query = cliente_socket;
            funcion = procesar_conexion_query;
        } else if(server_socket == socket_server_worker) {
            socket_worker = cliente_socket;
            funcion = procesar_conexion_worker;
        } else{
            log_error(LOGGER_MASTER, "SOCKET DESCONOCIDO");
        }

        pthread_t hilo_cliente;
        t_procesar_conexion_args *args = malloc(sizeof(t_procesar_conexion_args));
        if (!args) {
            log_error(LOGGER_MASTER, "[%s] Error al asignar memoria para las conexiones.", server_name);
            close(cliente_socket);
            continue;
        }

        args->log = LOGGER_MASTER;
        args->fd = cliente_socket;
        args->server_name = strdup(server_name);

        if (pthread_create(&hilo_cliente, NULL, funcion, (void*)args) != 0) {
            log_error(LOGGER_MASTER, "[%s] Error al crear hilo para cliente.", server_name);
            free(args->server_name);
            free(args);
            close(cliente_socket);
            continue;
        }

        pthread_detach(hilo_cliente);
        log_info(LOGGER_MASTER, "[%s] Hilo creado para procesar la conexión.", server_name);
    }
    return 0; // Este punto no se alcanza debido al ciclo infinito.
}

void* procesar_conexion_query(void* void_args) {
    t_procesar_conexion_args *args = (t_procesar_conexion_args *)void_args;
    int socket_cliente = args->fd;
    free(args->server_name);
    free(args);

    op_code cod;
    while(1) {
        ssize_t bytes_recibidos = recv(socket_cliente, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            if(master_terminado) break;
            log_warning(LOGGER_MASTER, "CLIENTE DESCONECTADO");
            break;
        }

        switch(cod) {
            case HANDSHAKE_QUERY:
                t_handshake_query* handshake = recibir_handshake_query(socket_cliente);
                log_info(LOGGER_MASTER, "HANDSHAKE_QUERY recibido: query='%s', prioridad=%d", handshake->query, handshake->prioridad);

                enviar_handshake(socket_cliente, HANDSHAKE_MASTER);
                socket_query = socket_cliente;

                // FIXME: Tendria que enviar no solo la query si no que tambien el id de esta
                // enviar_string(socket_worker, handshake->query, QUERY);

                free(handshake->query);
                free(handshake);
                break;
            default:
                log_warning(LOGGER_MASTER, "Código de operación desconocido: %d", cod);
                break;
        }

    }
    return NULL;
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
            if(master_terminado) break;
            log_warning(LOGGER_MASTER, "CLIENTE DESCONECTADO");
            break;
        }

        switch(cod) {
            case HANDSHAKE_WORKER:
                log_info(LOGGER_MASTER, "HANDSHAKE_WORKER recibido");
                enviar_handshake(socket_cliente, HANDSHAKE_MASTER);

                socket_worker = socket_cliente;
                break;
            default:
                log_warning(LOGGER_MASTER, "Código de operación desconocido: %d", cod);
                break;
        }

    }
    return NULL;
}